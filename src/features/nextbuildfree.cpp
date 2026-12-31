// nextBuildFree [noicon] [log]: a tech gives a player free builds, one foundation each, of any building of a unit type.
//
//   <Effect type="Data" amount="1" subtype="NextBuildIsFree" unittype="AbstractX" relativity="Absolute">
//       <Target type="Player"/></Effect>
//
// While the player has a free build, every building of that type costs him nothing: its button, its rollover, the
// build mode, the AI's cost checks and the build command's payment all read the price from the cost getter 0x480B1E,
// and the calls that price a building are redirected to a wrapper that empties the cost. The first foundation of the
// type he places uses the free build, and the others cost their price again. If that foundation is deleted or
// destroyed before it is finished, the free build comes back, and its refund gives nothing back.
//
// - Grant: the Player Data subtype NextBuildIsFree (techsubtypes.h, AddTechPlayerSubtype): amount free builds of
//   unittype (a proto or an abstract type; the last effect's type is the player's). Each effect grants once per
//   player, so a load that applies it again changes nothing.
// - Price: the redirected getter calls (the build command's executor FUN_007D79D6 0x7D7A85, the build mode 0x7E4494,
//   the command panel button 0x695B33, the rollovers 0x4C6FB3, 0x70F36E (a command button's, FUN_0070F25D), 0x70FD98
//   and 0x4C8898, the AI 0x73D085, 0x841548, 0x8479A9, 0x891B80)
//   give a cost of 0 for one unit of the player's free type while he has a free build.
// - Use: the executor creates the foundation at 0x7D80CF; the hook after it (0x7D80D4) takes one free build for a new
//   foundation of the free type, on every machine, and marks the foundation.
// - Return: the refund of a cancelled foundation (slot +28h of vtable 0xB97378, FUN_009D31CE, which prices it again
//   at 0x9D321F) gives nothing for a marked foundation and gives the free build back. A world tick gives it back for a
//   marked foundation that is gone or dead before it was finished, and forgets one that is finished.
// - Highlight: a free building's build button shows ui\uhc\freebuild\free_<food|wood|gold> (its main resource with a
//   green X) in its top-right corner (buttoncorners.h); `noicon` turns it off.
// - Saved games: the free builds left, the type and the effects granted are saved markers (savedmarkers.h, stat 71h)
//   on one living unit of the player; a marked foundation carries its own.
#include <windows.h>

#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "../buttoncorners.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../savedmarkers.h"
#include "../techsubtypes.h"
#include "../unittypes.h"
#include "../worldref.h"
#include "../worldtick.h"

extern "C" void UhcNbfCreatedHook();

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +140h database, +3C0h the local player
constexpr std::uint32_t kResourceCount = 0x00C6DF38;
constexpr std::uint32_t kStockRefund = 0x009D31CE;
constexpr std::uint32_t kSingleUseBuilders = 0x00DCB13C;  // the count of the build executor's list at 0xDCB138
constexpr std::size_t kTypeNames = 0x190;
constexpr std::size_t kProtoCost = 0x70;
constexpr int kPlayers = 16;
constexpr int kMaxLines = 300;
constexpr std::int32_t kStat = 0x71;           // savedmarkers.h
constexpr std::uint32_t kMagic = 0x4E420000;   // 'NB' << 16 | player << 8 | kind
constexpr std::uint32_t kMask = 0xFFFF0000;
constexpr std::uint32_t kKindPlayer = 1;       // word 1 the free builds left, word 2 the type
constexpr std::uint32_t kKindFoundation = 2;   // on a foundation a free build paid for
constexpr std::uint32_t kKindEffects = 3;      // words 1..3 effects granted (−1: none)

using CostGetterFn = bool(__thiscall*)(char* player, std::int32_t protoId, char* cost, std::int32_t count);
using CostListFn = void(__thiscall*)(char* list);
using ResListSetFn = void(__thiscall*)(char* list, std::int32_t resource, float value);
using ResListGetFn = float(__thiscall*)(const char* list, std::int32_t resource);
using PlayerByIdFn = char*(__thiscall*)(const char* world, std::int32_t id);
using PlayerProtoFn = char*(__thiscall*)(char* player, std::int32_t protoId);
using ProtoIsTypeFn = bool(__thiscall*)(const char* proto, std::int32_t type);
using IsBuiltFn = bool(__thiscall*)(const char* unit);
using UnitTestFn = bool(__thiscall*)(const char* unit);
using RefundFn = void(__thiscall*)(char* action, std::int32_t a1, char* cost);
using XmlAttributeFn = bool(__thiscall*)(const void* node, const char* name, const void** out);
using XmlTextFn = const char*(__thiscall*)(const void* text);
using NameBucketFn = std::int32_t(__thiscall*)(const void* table, const char* name);
using NameFindFn = bool(__thiscall*)(const void* table, const char* name, std::int32_t bucket, std::int32_t* id);

const auto kCostGetter = reinterpret_cast<CostGetterFn>(0x00480B1E);
const auto kCostCtor = reinterpret_cast<CostListFn>(0x0044717F);
const auto kCostDtor = reinterpret_cast<CostListFn>(0x0044C817);
const auto kResListSet = reinterpret_cast<ResListSetFn>(0x0058EF83);
const auto kResListGet = reinterpret_cast<ResListGetFn>(0x0044EFFF);
const auto kPlayerById = reinterpret_cast<PlayerByIdFn>(0x0044CB21);
const auto kPlayerProto = reinterpret_cast<PlayerProtoFn>(0x0045311B);
const auto kProtoIsType = reinterpret_cast<ProtoIsTypeFn>(0x0044D7FA);
const auto kIsBuilt = reinterpret_cast<IsBuiltFn>(0x0044DDB4);
const auto kStockRefundFn = reinterpret_cast<RefundFn>(kStockRefund);
const auto kXmlAttribute = reinterpret_cast<XmlAttributeFn>(0x00598F37);
const auto kXmlText = reinterpret_cast<XmlTextFn>(0x00402733);
const auto kNameBucket = reinterpret_cast<NameBucketFn>(0x0058E685);
const auto kNameFind = reinterpret_cast<NameFindFn>(0x0040295B);

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

bool g_log = false;
bool g_icon = true;
int g_lines = 0;

void Line(const wchar_t* format, ...) {
  if (!g_log || g_lines >= kMaxLines) {
    return;
  }
  wchar_t text[512];
  va_list args;
  va_start(args, format);
  _vsnwprintf_s(text, _TRUNCATE, format, args);
  va_end(args);
  ++g_lines;
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  const char* world = game == nullptr ? nullptr : *reinterpret_cast<const char* const*>(game + 0x13C);
  const std::uint32_t now = world == nullptr ? 0 : *reinterpret_cast<const std::uint32_t*>(world + 0x108);
  uhc::Log(L"nextBuildFree: [%u ms] %ls%ls", now, text, g_lines == kMaxLines ? L" (no more lines are logged)" : L"");
}

// A foundation's build fraction ([unit+68h] the build data, [bd+8] the fraction), or -1 with no build data.
float Fraction(const char* unit) {
  const char* data = unit == nullptr ? nullptr : *reinterpret_cast<const char* const*>(unit + 0x68);
  return data == nullptr ? -1.0f : *reinterpret_cast<const float*>(data + 8);
}

const char* Game() { return *reinterpret_cast<const char* const*>(kGameGlobal); }
const char* World() {
  const char* game = Game();
  return game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
}

std::int32_t UnitId(const char* unit) { return Field<std::int32_t>(unit, 0x10); }
std::int32_t OwnerId(const char* unit) {
  const char* owner = Field<const char*>(unit, 0x44);
  return owner == nullptr ? -1 : Field<std::int32_t>(owner, 0);
}
const char* ProtoName(const char* proto) {
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name == nullptr ? "?" : name;
}
bool IsAlive(const char* unit) { return (*reinterpret_cast<UnitTestFn const* const*>(unit))[0xA4 / 4](unit); }
bool IsDead(const char* unit) {  // state bit 11: the kill handler returns at once
  const auto* bits = Field<const std::uint8_t*>(unit, 4);
  return bits != nullptr && Field<std::uint32_t>(unit, 8) > 11 && (bits[1] & 0x08) != 0;
}
bool Living(const char* unit) { return unit != nullptr && IsAlive(unit) && !IsDead(unit); }

char* UnitById(const char* world, std::int32_t id) {
  if (world == nullptr || id < 0 || (id & 0x3FFFF) >= Field<std::int32_t>(world, 0x10)) {
    return nullptr;
  }
  char* unit = Field<char* const*>(world, 0x0C)[id & 0x3FFFF];
  return unit != nullptr && UnitId(unit) == id ? unit : nullptr;
}

bool Matches(const char* proto, std::int32_t type) {
  return proto != nullptr && type >= 0 &&
         (Field<std::int32_t>(proto, 4) == type || Field<std::int32_t>(proto, 8) == type || kProtoIsType(proto, type));
}

std::int32_t TypeId(const char* db, const std::string& name) {
  const char* table = db + kTypeNames;
  std::int32_t id = -1;
  if (name.empty() || !kNameFind(table, name.c_str(), kNameBucket(table, name.c_str()), &id)) {
    return -1;
  }
  return id;
}

void ZeroCost(char* cost) {
  const std::int32_t count = *reinterpret_cast<const std::int32_t*>(kResourceCount);
  for (std::int32_t r = 0; r < count; ++r) {
    kResListSet(cost, r, 0.0f);
  }
}

// --- The effects, read with the techs --------------------------------------------------------------------------------

std::vector<std::int32_t> g_effectTypes;  // by the effect's field +10h
std::vector<std::string> g_effectNames;

// --- Per player, in this game ----------------------------------------------------------------------------------------

std::int32_t g_left[kPlayers] = {};
std::int32_t g_type[kPlayers];
std::set<std::int32_t> g_granted[kPlayers];  // the effects (field +10h) that gave this player free builds
std::map<std::int32_t, std::int32_t> g_free;  // a foundation a free build paid for -> its player
bool g_dirty[kPlayers] = {};
std::int32_t g_carrier[kPlayers];
uhc::WorldRef g_world;
std::uint32_t g_lastTime = 0;
std::uint32_t g_lastStep = 0;
bool g_refundingFree = false;  // the refund that runs now is a free foundation's

std::uint32_t Word0(std::int32_t player, std::uint32_t kind) {
  return kMagic | (static_cast<std::uint32_t>(player) << 8) | kind;
}

void FreePlayerMarkers(char* unit, std::int32_t player) {
  uhc::markers::ForEach(unit, kStat, [player](char* marker) {
    const std::uint32_t w0 = uhc::markers::Word(marker, 0);
    if ((w0 & kMask) == kMagic && static_cast<std::int32_t>((w0 >> 8) & 0xFF) == player &&
        (w0 & 0xFF) != kKindFoundation) {
      uhc::markers::Free(marker);
    }
    return true;
  });
}

// Writes the player's state on his carrier, a new one if it is gone. False: no unit took it (again at the next tick).
bool WriteCarrier(const char* world, std::int32_t player) {
  char* unit = UnitById(world, g_carrier[player]);
  if (unit != nullptr) {
    FreePlayerMarkers(unit, player);
  }
  if (!Living(unit)) {
    unit = nullptr;
    g_carrier[player] = -1;
    const std::int32_t count = Field<std::int32_t>(world, 0x10);
    char* const* table = Field<char* const*>(world, 0x0C);
    for (std::int32_t i = 0; table != nullptr && i < count && unit == nullptr; ++i) {
      char* candidate = table[i];
      if (candidate != nullptr && OwnerId(candidate) == player && Living(candidate) && kIsBuilt(candidate) &&
          uhc::markers::Take(candidate, kStat) != nullptr) {
        unit = candidate;
      }
    }
    if (unit == nullptr) {
      return false;
    }
  }
  char* marker = uhc::markers::Take(unit, kStat);
  if (marker == nullptr) {
    return false;
  }
  uhc::markers::Word(marker, 0) = Word0(player, kKindPlayer);
  uhc::markers::Word(marker, 1) = static_cast<std::uint32_t>(g_left[player]);
  uhc::markers::Word(marker, 2) = static_cast<std::uint32_t>(g_type[player]);
  uhc::markers::Word(marker, 3) = 0;
  std::vector<std::int32_t> granted(g_granted[player].begin(), g_granted[player].end());
  for (std::size_t i = 0; i < granted.size(); i += 3) {
    char* more = uhc::markers::Take(unit, kStat);
    if (more == nullptr) {
      return false;
    }
    uhc::markers::Word(more, 0) = Word0(player, kKindEffects);
    for (std::size_t j = 0; j < 3; ++j) {
      uhc::markers::Word(more, static_cast<int>(1 + j)) =
          static_cast<std::uint32_t>(i + j < granted.size() ? granted[i + j] : -1);
    }
  }
  if (UnitId(unit) != g_carrier[player]) {
    Line(L"player %d's free builds are kept on unit %d", player, UnitId(unit));
  }
  g_carrier[player] = UnitId(unit);
  return true;
}

void Rebuild(const char* world) {
  for (int p = 0; p < kPlayers; ++p) {
    g_left[p] = 0;
    g_type[p] = -1;
    g_granted[p].clear();
    g_dirty[p] = false;
    g_carrier[p] = -1;
  }
  g_free.clear();
  const std::int32_t count = Field<std::int32_t>(world, 0x10);
  char* const* table = Field<char* const*>(world, 0x0C);
  for (std::int32_t i = 0; table != nullptr && i < count; ++i) {
    char* unit = table[i];
    if (unit == nullptr) {
      continue;
    }
    uhc::markers::ForEach(unit, kStat, [unit](char* marker) {
      const std::uint32_t w0 = uhc::markers::Word(marker, 0);
      if ((w0 & kMask) != kMagic) {
        return true;
      }
      const std::int32_t p = static_cast<std::int32_t>((w0 >> 8) & 0xFF);
      if (p >= kPlayers) {
        return true;
      }
      switch (w0 & 0xFF) {
        case kKindPlayer:
          g_left[p] = static_cast<std::int32_t>(uhc::markers::Word(marker, 1));
          g_type[p] = static_cast<std::int32_t>(uhc::markers::Word(marker, 2));
          g_carrier[p] = UnitId(unit);
          break;
        case kKindEffects:
          for (int j = 1; j <= 3; ++j) {
            const auto effect = static_cast<std::int32_t>(uhc::markers::Word(marker, j));
            if (effect >= 0) {
              g_granted[p].insert(effect);
            }
          }
          break;
        case kKindFoundation:
          if (Living(unit) && !kIsBuilt(unit)) {
            g_free[UnitId(unit)] = p;
          } else {
            uhc::markers::Free(marker);
          }
          break;
        default:
          break;
      }
      return true;
    });
  }
  for (int p = 0; p < kPlayers; ++p) {
    if (g_left[p] > 0 || !g_granted[p].empty()) {
      Line(L"game start or load: player %d has %d free build(s) left", p, g_left[p]);
    }
  }
}

void Sync() {
  const char* world = World();
  if (world == nullptr) {
    return;
  }
  const std::uint32_t now = Field<std::uint32_t>(world, 0x108);
  const std::uint32_t step = Field<std::uint32_t>(world, 0xF8);
  // Tick runs this at every step, so a jump is another game: a loaded one may reuse the old world's address.
  if (world != g_world || now < g_lastTime || step - g_lastStep > 1) {
    g_world = world;
    Rebuild(world);
  }
  g_lastTime = now;
  g_lastStep = step;
}

// A free foundation's free build comes back (it was deleted or destroyed before it was finished).
void GiveBack(std::int32_t id, const wchar_t* why) {
  const auto found = g_free.find(id);
  if (found == g_free.end()) {
    return;
  }
  const std::int32_t p = found->second;
  g_free.erase(found);
  ++g_left[p];
  g_dirty[p] = true;
  Line(L"player %d's free foundation %d %ls: the free build comes back (%d left)", p, id, why, g_left[p]);
}

void Tick(char* world, std::int32_t) {
  if (world != World()) {
    return;
  }
  Sync();
  for (auto it = g_free.begin(); it != g_free.end();) {
    const std::int32_t id = it->first;
    char* unit = UnitById(world, id);
    if (!Living(unit)) {
      ++it;
      GiveBack(id, L"is gone");
      continue;
    }
    if (kIsBuilt(unit)) {
      if (char* marker = uhc::markers::Find(unit, kStat, Word0(it->second, kKindFoundation))) {
        uhc::markers::Free(marker);
      }
      Line(L"player %d's free foundation %d is finished (fraction %.2f)", it->second, id,
           static_cast<double>(Fraction(unit)));
      it = g_free.erase(it);
      continue;
    }
    ++it;
  }
  for (int p = 0; p < kPlayers; ++p) {
    if (g_dirty[p] || (g_carrier[p] >= 0 && !Living(UnitById(world, g_carrier[p])))) {
      g_dirty[p] = !WriteCarrier(world, p);
    }
  }
}

// True when one unit of this proto is free for the player now.
bool FreeFor(char* player, std::int32_t protoId) {
  if (player == nullptr) {
    return false;
  }
  const std::int32_t p = Field<std::int32_t>(player, 0);
  if (p < 0 || p >= kPlayers) {
    return false;
  }
  Sync();
  if (g_left[p] <= 0 || g_type[p] < 0) {
    return false;
  }
  return Matches(kPlayerProto(player, protoId), g_type[p]);
}

// --- The tech effect -----------------------------------------------------------------------------------------------

// Before the techs are read again. A saved match keeps the numbers of the effects granted, so they must count from 0 in
// every load: they grew with each match of the process, and a player who had played more than another read others.
void ForgetEffects(char*) {
  g_effectTypes.clear();
  g_effectNames.clear();
}

bool ParseEffect(void* db, char* effect, const char* node) {
  const void* value = nullptr;
  std::string name;
  if (node != nullptr && kXmlAttribute(node, "unittype", &value) && value != nullptr) {
    const char* text = kXmlText(value);
    name = text == nullptr ? std::string() : std::string(text);
  }
  const std::int32_t type = TypeId(static_cast<const char*>(db), name);
  if (type < 0) {
    uhc::Log(L"nextBuildFree: a NextBuildIsFree effect has unittype \"%hs\", no unit or unit type; effect dropped",
             name.c_str());
    return false;
  }
  *reinterpret_cast<std::int32_t*>(effect + 0x10) = static_cast<std::int32_t>(g_effectTypes.size());
  g_effectTypes.push_back(type);
  g_effectNames.push_back(name);
  return true;
}

std::int32_t RunEffect(char* player, std::int32_t* field, float* amount) {
  if (*field < 0 || static_cast<std::size_t>(*field) >= g_effectTypes.size()) {
    return uhc::kPlayerSubtypeFail;
  }
  const std::int32_t p = Field<std::int32_t>(player, 0);
  if (p < 0 || p >= kPlayers) {
    return uhc::kPlayerSubtypeFail;
  }
  Sync();
  if (!g_granted[p].insert(*field).second) {
    Line(L"player %d: effect %d already granted; ignored", p, *field);
    return uhc::kPlayerSubtypeDone;
  }
  const std::int32_t delta = static_cast<std::int32_t>(std::lround(*amount));
  g_left[p] = g_left[p] + delta < 0 ? 0 : g_left[p] + delta;
  g_type[p] = g_effectTypes[static_cast<std::size_t>(*field)];
  g_dirty[p] = true;
  Line(L"player %d: %d free build(s) of %hs (%d left)", p, delta, g_effectNames[static_cast<std::size_t>(*field)].c_str(),
       g_left[p]);
  return uhc::kPlayerSubtypeDone;
}

// --- The button --------------------------------------------------------------------------------------------------

bool CornerIcon(const char* click, unsigned, bool, std::wstring* text, float*) {
  static const char kCommand[] = "uiBuildMode(";
  if (std::strncmp(click, kCommand, sizeof(kCommand) - 1) != 0) {
    return false;
  }
  char* end = nullptr;
  const long protoId = std::strtol(click + sizeof(kCommand) - 1, &end, 10);
  const char* game = Game();
  const char* world = World();
  if (end == click + sizeof(kCommand) - 1 || game == nullptr || world == nullptr) {
    return false;
  }
  char* player = kPlayerById(world, Field<std::int32_t>(game, 0x3C0));
  if (!FreeFor(player, static_cast<std::int32_t>(protoId))) {
    return false;
  }
  // The icon of the resource the building costs most of (food, wood or gold), wood when it costs none of those.
  const char* proto = kPlayerProto(player, static_cast<std::int32_t>(protoId));
  static const wchar_t* const kIcons[] = {L"ui\\uhc\\freebuild\\free_food", L"ui\\uhc\\freebuild\\free_wood",
                                          L"ui\\uhc\\freebuild\\free_gold"};
  int best = 1;
  float most = 0.0f;
  for (int r = 0; proto != nullptr && r < 3; ++r) {
    const float value = kResListGet(proto + kProtoCost, r);
    if (value > most) {
      most = value;
      best = r;
    }
  }
  *text = kIcons[best];
  return true;
}

}  // namespace

// --- The hooks --------------------------------------------------------------------------------------------------------

// The cost getter's calls that price a building: 0 for one unit of the player's free type while he has a free build.
extern "C" bool __fastcall UhcNbfGetter(char* player, void*, std::int32_t protoId, char* cost, std::int32_t count) {
  const bool stock = kCostGetter(player, protoId, cost, count);
  if (stock && count == 1 && FreeFor(player, protoId)) {
    ZeroCost(cost);
  }
  return stock;
}

// The foundation refund's own call (0x9D321F): 0 for a free foundation.
extern "C" bool __fastcall UhcNbfRefundGetter(char* player, void*, std::int32_t protoId, char* cost,
                                              std::int32_t count) {
  const bool stock = kCostGetter(player, protoId, cost, count);
  if (stock && g_refundingFree) {
    ZeroCost(cost);
  }
  return stock;
}

// Slot +28h of vtable 0xB97378 (FUN_009D31CE, thiscall(action, a1, cost), ret 8): the refund of a cancelled
// foundation, [action+10h] the unit, [action+14h] the proto; `cost` 0 asks the getter.
extern "C" void __fastcall UhcNbfRefund(char* action, void*, std::int32_t a1, char* cost) {
  Sync();
  const char* unit = action != nullptr ? Field<const char*>(action, 0x10) : nullptr;
  const std::int32_t id = unit != nullptr ? UnitId(unit) : -1;
  const bool free = id >= 0 && g_free.count(id) != 0;
  Line(L"refund: action %p, unit %d (%hs), proto %d, given cost %p%ls", action, id,
       unit != nullptr ? ProtoName(Field<const char*>(unit, 0x5C)) : "-", action != nullptr ? Field<std::int32_t>(action, 0x14) : -1,
       cost, free ? L": a free foundation, nothing back" : L"");
  if (!free) {
    kStockRefundFn(action, a1, cost);
    return;
  }
  char zero[16] = {};
  if (cost != nullptr) {
    kCostCtor(zero);
    ZeroCost(zero);
  }
  g_refundingFree = true;
  kStockRefundFn(action, a1, cost != nullptr ? zero : nullptr);
  g_refundingFree = false;
  if (cost != nullptr) {
    kCostDtor(zero);
  }
  GiveBack(id, L"was cancelled");
}

// After the build command made a foundation (0x7D80D4): one free build pays for it when the player has one and it is
// of his free type (the executor priced it at 0 then, at 0x7D7A85).
extern "C" void __stdcall UhcNbfCreated(char* unit) {
  // A wagon (a single-use builder) pays nothing: the executor zeroes the cost at 0x7D7FF4 while its list of them has
  // any. The free build stays for a building that costs something.
  if (unit == nullptr || *reinterpret_cast<const std::int32_t*>(kSingleUseBuilders) > 0) {
    return;
  }
  Sync();
  const std::int32_t p = OwnerId(unit);
  if (p < 0 || p >= kPlayers || g_left[p] <= 0 || kIsBuilt(unit)) {
    return;
  }
  const char* proto = Field<const char*>(unit, 0x5C);
  if (!Matches(proto, g_type[p])) {
    return;
  }
  --g_left[p];
  g_dirty[p] = true;
  g_free[UnitId(unit)] = p;
  if (char* marker = uhc::markers::Take(unit, kStat)) {
    uhc::markers::Word(marker, 0) = Word0(p, kKindFoundation);
    uhc::markers::Word(marker, 1) = 0;
    uhc::markers::Word(marker, 2) = 0;
    uhc::markers::Word(marker, 3) = 0;
  }
  Line(L"player %d placed %hs %d with a free build (%d left; fraction %.2f)", p, ProtoName(proto), UnitId(unit),
       g_left[p], static_cast<double>(Fraction(unit)));
}

namespace uhc {

Outcome ApplyNextBuildFree(const Config& config) {
  const Config::Args* args = config.First("nextBuildFree");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else if (_stricmp(arg.c_str(), "noicon") == 0) {
      g_icon = false;
    } else {
      Log(L"nextBuildFree: unknown option %hs (expected: [noicon] [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  for (int p = 0; p < kPlayers; ++p) {
    g_type[p] = -1;
    g_carrier[p] = -1;
  }
  const Site* const getters[] = {&sites::kNbfGetterExec, &sites::kNbfGetterBuildMode, &sites::kNbfGetterButton,
                                 &sites::kNbfGetterRollover, &sites::kNbfGetterAiPlan, &sites::kNbfGetterAi2,
                                 &sites::kNbfGetterAi3, &sites::kNbfGetterAi4, &sites::kNbfGetterTrainRollover,
                                 &sites::kNbfGetterRollover2, &sites::kNbfGetterPanel};
  if (!VerifyAll("nextBuildFree",
                 {&sites::kNbfGetterExec, &sites::kNbfGetterBuildMode, &sites::kNbfGetterButton,
                  &sites::kNbfGetterRollover, &sites::kNbfGetterAiPlan, &sites::kNbfGetterAi2, &sites::kNbfGetterAi3,
                  &sites::kNbfGetterAi4, &sites::kNbfGetterTrainRollover, &sites::kNbfGetterRollover2,
                  &sites::kNbfGetterPanel, &sites::kNbfGetterRefund, &sites::kNbfCreated, &sites::kNbfRefundSlot,
                  &sites::kPlayerById, &sites::kIsA, &sites::kIsBuilt, &sites::kUnitAliveSlot})) {
    return Outcome::kFailed;
  }
  if (!AddTechPlayerSubtype("NextBuildIsFree", &ParseEffect, &RunEffect) || !OnDatabaseLoad(&ForgetEffects) ||
      !AddWorldTick(&Tick) ||
      (g_icon && !AddButtonCornerText("nextBuildFree", &CornerIcon, true, ButtonCorner::kTopRight))) {
    return Outcome::kFailed;
  }
  for (const Site* site : getters) {
    if (!WriteCall(site->va, reinterpret_cast<const void*>(&UhcNbfGetter))) {
      return Outcome::kFailed;
    }
  }
  if (!WriteCall(sites::kNbfGetterRefund.va, reinterpret_cast<const void*>(&UhcNbfRefundGetter)) ||
      !WriteDword(sites::kNbfRefundSlot.va, static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&UhcNbfRefund))) ||
      !WriteJmp(sites::kNbfCreated.va, reinterpret_cast<const void*>(&UhcNbfCreatedHook), 10)) {
    return Outcome::kFailed;
  }
  Log(L"nextBuildFree: the Player Data subtype NextBuildIsFree is on%ls%ls (every player needs the same line)",
      g_icon ? L"; build buttons show the free icon" : L"", g_log ? L"; logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
