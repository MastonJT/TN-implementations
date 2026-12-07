// civSpecificTechText: the culture blocks {K^...^} of a string (the civ's <key> in civs.xml, default E) work in a
// tech's name, rollover and long rollover, as they do in the texts of a proto with the flag CivSpecificText.
//
// The game resolves those blocks in 0x470446 (cdecl(BString* text, Proto* proto, int civ)), which each of its 12
// callers runs on a proto's text after loading it, and only for a proto with flag A2h. No tech text ever reaches
// it. Every reader of a text by ID goes through the string table getter 0x44767F, called at 0x447727 (inside
// 0x447719, the BString load by ID, 752 call sites) and at 0xA3F479 (inside the cdecl getter 0xA3F46F). Both calls
// come here: when the ID is one a tech uses and its text holds a block, the text is resolved by the game's own
// 0x470446 for the current civ, with a stand-in proto that has the flag, and the result is kept per (ID, civ). The
// caller then reads that copy instead of the table's entry.
//
// The civ: in a card's rollover, the civ of the home city it is built for; elsewhere in a game, the local player's
// (what the game uses for a unit's text); elsewhere outside a game the first civ whose key is E, so the E block shows.
// UI text only.
//
// The card rollovers and the home city tech rollover take the home city they are built for; rolloverciv.h keeps its
// civ while they run, so the menus' deck screens, where there is no player, show the home city's block too.
#include <windows.h>

#include <cstdint>
#include <cwchar>
#include <unordered_map>
#include <vector>

#include "../civtechtext.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../rolloverciv.h"

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game: +13Ch world, +140h database
constexpr std::uint32_t kStringTable = 0x00C66060;

using TableGetFn = void*(__fastcall*)(void* table, void* unusedEdx, std::int32_t id);  // BString* (thiscall)
using ResolveFn = void(__cdecl*)(void* text, const void* proto, std::int32_t civ);
using StringNewFn = void*(__fastcall*)(void* text, void* unusedEdx, const wchar_t* wide);
using LocalPlayerFn = char*(__fastcall*)(char* game, void* unusedEdx);
using CivOfPlayerFn = std::int32_t(__fastcall*)(char* player, void* unusedEdx);
using CivByIdFn = char*(__fastcall*)(char* database, void* unusedEdx, std::int32_t civ);

const auto kTableGet = reinterpret_cast<TableGetFn>(0x0044767F);
const auto kResolve = reinterpret_cast<ResolveFn>(0x00470446);
const auto kStringNew = reinterpret_cast<StringNewFn>(0x00401A12);
const auto kLocalPlayer = reinterpret_cast<LocalPlayerFn>(0x00407E8A);  // 0 without a world
const auto kCivOfPlayer = reinterpret_cast<CivOfPlayerFn>(0x004539D3);
const auto kCivById = reinterpret_cast<CivByIdFn>(0x00405C2E);          // 0 out of range

// The database's tech tree TT0 [db+5D9Ch]: [TT0+0] the NodeData array (34h each: +8 DisplayNameID, +0Ch
// RolloverTextID, +10h LongRolloverTextID), [TT0+4] their count.
constexpr std::uint32_t kTechTree = 0x5D9C;
constexpr std::uint32_t kNodeSize = 0x34;
constexpr std::uint32_t kTextFields[] = {0x08, 0x0C, 0x10};
constexpr std::int32_t kMaxId = 1 << 24;  // string IDs above this are not tracked

template <typename T>
T Field(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

bool g_on = false;
bool g_log = false;
SRWLOCK g_lock = SRWLOCK_INIT;

std::vector<std::uint8_t> g_ids;  // bit set of the tech string IDs
const void* g_builtFrom = nullptr;  // the NodeData array the set was built from
std::int32_t g_builtCount = 0;
std::vector<std::int32_t> g_noted;  // IDs added by other keys (techRenameEffect), kept across rebuilds

// The stand-in proto: [+50h] the flag bytes, [+54h] their count; flag A2h (byte 14h, bit 2) set.
std::uint8_t g_flagBytes[0x20] = {};
alignas(4) std::uint8_t g_standIn[0x60] = {};

// Resolved texts by (ID, civ): each a game BString (a pointer to the text), never freed while the data lasts.
std::unordered_map<std::uint64_t, void**> g_cache;
std::int32_t g_eCiv = -2;  // the first civ whose key is E (-1 none), found once per database
const void* g_eCivDatabase = nullptr;
bool g_loggedFirst = false;

void SetBit(std::int32_t id) {
  if (id < 0 || id >= kMaxId) {
    return;
  }
  const std::size_t byte = static_cast<std::size_t>(id) >> 3;
  if (byte >= g_ids.size()) {
    g_ids.resize(byte + 1024, 0);
  }
  g_ids[byte] |= static_cast<std::uint8_t>(1u << (id & 7));
}

bool HasBit(std::int32_t id) {
  if (id < 0) {
    return false;
  }
  const std::size_t byte = static_cast<std::size_t>(id) >> 3;
  return byte < g_ids.size() && (g_ids[byte] & (1u << (id & 7))) != 0;
}

char* Database() {
  char* game = *reinterpret_cast<char**>(kGameGlobal);
  return game == nullptr ? nullptr : Field<char*>(game, 0x140);
}

const wchar_t* Text(void* entry) {
  return entry == nullptr ? nullptr : *static_cast<const wchar_t* const*>(entry);
}

bool HasBlock(const wchar_t* text) { return text != nullptr && std::wcsstr(text, L"^}") != nullptr; }

// Rebuilds the set when the tech tree is not the one it was built from (a new database, or one still loading).
void Refresh(void* table) {
  char* database = Database();
  const char* tree = database == nullptr ? nullptr : Field<const char*>(database, kTechTree);
  const void* nodes = tree == nullptr ? nullptr : Field<const void*>(tree, 0);
  const std::int32_t count = tree == nullptr ? 0 : Field<std::int32_t>(tree, 4);
  if (nodes == g_builtFrom && count == g_builtCount) {
    return;
  }
  g_builtFrom = nodes;
  g_builtCount = count;
  g_ids.assign(g_ids.size(), 0);
  for (auto& entry : g_cache) {
    delete entry.second;  // the BString's text is leaked: freeing it needs the game's allocator, and this is rare
  }
  g_cache.clear();
  if (nodes == nullptr || count <= 0 || count > 100000) {
    return;
  }
  std::int32_t blocks = 0;
  for (std::int32_t i = 0; i < count; ++i) {
    const char* node = static_cast<const char*>(nodes) + static_cast<std::size_t>(i) * kNodeSize;
    for (const std::uint32_t field : kTextFields) {
      const std::int32_t id = Field<std::int32_t>(node, field);
      if (id >= 0 && !HasBit(id)) {
        SetBit(id);
        if (g_log && HasBlock(Text(kTableGet(table, nullptr, id)))) {
          ++blocks;
        }
      }
    }
  }
  for (const std::int32_t id : g_noted) {
    SetBit(id);
  }
  if (g_log) {
    uhc::Log(L"civSpecificTechText: %d techs; %d of their string IDs hold culture blocks", count, blocks);
  }
}

std::int32_t FirstECiv(char* database) {
  if (database == g_eCivDatabase) {
    return g_eCiv;
  }
  g_eCivDatabase = database;
  g_eCiv = -1;
  const std::int32_t civs = Field<std::int32_t>(database, 0x28);
  for (std::int32_t civ = 0; civ < civs && civ < 1000; ++civ) {
    const char* data = kCivById(database, nullptr, civ);
    const wchar_t* key = data == nullptr ? nullptr : Field<const wchar_t*>(data, 0x214);
    if (key != nullptr && key[0] == L'E' && key[1] == L'\0') {
      g_eCiv = civ;
      break;
    }
  }
  return g_eCiv;
}

// The civ whose block shows: the home city's in a card rollover, else the local player's in a game, else the first
// civ keyed E.
std::int32_t CurrentCiv(char* database) {
  const std::int32_t homeCityCiv = uhc::RolloverHomeCityCiv();
  if (homeCityCiv >= 0 && kCivById(database, nullptr, homeCityCiv) != nullptr) {
    return homeCityCiv;
  }
  char* game = *reinterpret_cast<char**>(kGameGlobal);
  if (game != nullptr && Field<const void*>(game, 0x13C) != nullptr) {
    char* player = kLocalPlayer(game, nullptr);
    if (player != nullptr) {
      const std::int32_t civ = kCivOfPlayer(player, nullptr);
      if (civ >= 0) {
        return civ;
      }
    }
  }
  return FirstECiv(database);
}

}  // namespace

// Called instead of 0x44767F at 0x447727 and 0xA3F479: thiscall(table, id), ret 4.
extern "C" void* __fastcall UhcCivTechText(void* table, void* unusedEdx, std::int32_t id) {
  void* entry = kTableGet(table, unusedEdx, id);
  if (!g_on || table != reinterpret_cast<void*>(kStringTable)) {
    return entry;
  }
  if (!TryAcquireSRWLockExclusive(&g_lock)) {
    return entry;  // another thread, or a load from inside this one: the stock text
  }
  Refresh(table);
  void* result = entry;
  if (HasBit(id) && HasBlock(Text(entry))) {
    char* database = Database();
    const std::int32_t civ = database == nullptr ? -1 : CurrentCiv(database);
    if (civ >= 0) {
      const std::uint64_t key = (static_cast<std::uint64_t>(static_cast<std::uint32_t>(id)) << 32) |
                                static_cast<std::uint32_t>(civ);
      const auto found = g_cache.find(key);
      if (found != g_cache.end()) {
        result = found->second;
      } else {
        void** copy = new void*(nullptr);
        kStringNew(copy, nullptr, Text(entry));
        kResolve(copy, g_standIn, civ);
        g_cache.emplace(key, copy);
        result = copy;
        if (g_log || !g_loggedFirst) {
          g_loggedFirst = true;
          uhc::Log(L"civSpecificTechText: string %d for civ %d: \"%.80ls\"", id, civ,
                   Text(copy) == nullptr ? L"" : Text(copy));
        }
      }
    }
  }
  ReleaseSRWLockExclusive(&g_lock);
  return result;
}

namespace uhc {

void NoteTechTextId(std::int32_t id) {
  if (!g_on || id < 0) {
    return;
  }
  AcquireSRWLockExclusive(&g_lock);
  g_noted.push_back(id);
  SetBit(id);
  ReleaseSRWLockExclusive(&g_lock);
}

Outcome ApplyCivSpecificTechText(const Config& config) {
  const Config::Args* args = config.First("civSpecificTechText");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  bool log = false;
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      log = true;
    } else if (arg != "1") {
      Log(L"civSpecificTechText: unexpected argument %hs (expected: [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll("civSpecificTechText", {&sites::kCivTextTableCall, &sites::kCivTextTableCall2,
                                         &sites::kCivTextResolver, &sites::kBStringFromWide,
                                         &sites::kLocalPlayerObject, &sites::kCivOfPlayer, &sites::kCivById})) {
    return Outcome::kFailed;
  }
  g_flagBytes[0x14] = 4;
  *reinterpret_cast<std::uint8_t**>(g_standIn + 0x50) = g_flagBytes;
  *reinterpret_cast<std::uint32_t*>(g_standIn + 0x54) = 0xA3;
  g_log = log;
  g_on = true;
  if (!WriteCall(sites::kCivTextTableCall.va, reinterpret_cast<const void*>(&UhcCivTechText)) ||
      !WriteCall(sites::kCivTextTableCall2.va, reinterpret_cast<const void*>(&UhcCivTechText))) {
    g_on = false;
    return Outcome::kFailed;
  }
  // The card rollovers follow their home city's civ. Without those sites (another DLL wrote one) the key still works,
  // with the local player's civ in a game and the E block in the menus.
  const bool cards = InstallRolloverCiv("civSpecificTechText", log);
  Log(L"civSpecificTechText: culture blocks {K^...^} resolved in tech names and rollovers%ls%ls",
      cards ? L"; card rollovers by their home city's civ" : L"; card rollovers NOT hooked (the E block in the menus)",
      log ? L", every text logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
