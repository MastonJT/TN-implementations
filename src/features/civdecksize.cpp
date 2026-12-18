// civDeckSize: a maximum home city deck size per civ.
//
// The max deck size 0x7EEFF7, int thiscall(database, level), ret 4, is the only place the game
// asks how many cards a deck may hold: 20 for a negative level, 25 past the end of the level table,
// otherwise the level's maxdecksize (homecitylevels.xml) clamped to 20..25 (deckCardCount raises
// the 25). It is given the level alone, [hc+54h], so no data file can make the limit depend on the
// civ: every civ at a level gets the same limit.
//
// civDeckSize <N> <Civ> ... gives the listed civs at most N cards. The hook on the head runs the
// stock body first (so deckCardCount, from this DLL or another, still applies), then lowers the
// result to N when the home city's civ is listed. The home city is not an argument: each of the
// eight callers keeps it in a callee-saved register across the call, which the function never
// touches, so the hook reads that register by the call's return address (see g_callers). The
// home city's civ is [hc+30h], the civ ID the home city loader stores from the file's <Civ> tag
// (0x62F02C, through the civ name lookup 0x58E71F), so the limit also holds in the menus' deck
// builder, where the home city has no player. A call from anywhere else keeps the stock result.
//
// Several lines give several limits. The value only lowers the stock one: a civ cannot get more
// cards than its level allows (raise the global one with deckCardCount).
//
// trimDecks: a limit only stops the deck builder from adding a card (0x857CD8 compares the deck's
// count with [hc+51Ch]); a deck saved with more cards before the limit was lowered keeps them all, in
// the deck builder and in the game. trimDecks <end|start> cuts such a deck to the limit. A deck is a
// card list: its tech IDs [list+10h], count [list+14h], in the order of the home city file's <card>
// lines (the order the cards were added); its cards [list+1Ch], rebuilt from those IDs by
// FUN_006301DE (thiscall(list, hcCards = hc+204h, hc), ret 8), the one builder of a deck's cards
// (load, add, remove, select; the game list hc+228h is a copy of a built deck). The hook on its head
// lowers the count of a deck of hc ([hc+210h], count [hc+214h]) to the home city's limit, the stock
// limit of its level [hc+54h] lowered by civDeckSize, before the stock body builds the cards: `end`
// drops the last IDs, `start` the first. The deck stays cut, so the next save of the profile writes it
// with the limit's count. Another list built there ([hc+26Ch]) is not a deck and is left alone.
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "../config.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"

extern "C" void UhcCivDeckSizeHook();  // hooks/civdeck_hooks.asm
extern "C" void UhcTrimDecksHook();    // hooks/civdeck_hooks.asm

namespace {

using CivIdByNameFn = std::int32_t(__thiscall*)(const char* database, const char* name);
const auto kCivIdByName = reinterpret_cast<CivIdByNameFn>(0x0058E71F);
using MaxDeckSizeFn = std::int32_t(__thiscall*)(const char* database, std::int32_t level);
const auto kMaxDeckSize = reinterpret_cast<MaxDeckSizeFn>(0x007EEFF7);
const char* const* const kWorld = reinterpret_cast<const char* const*>(0x00C66234);  // [world+140h] the database

constexpr int kMaxLimit = 10000;
constexpr std::uint32_t kHcCiv = 0x30;   // the home city's civ ID (0x62F02C)
constexpr std::uint32_t kDbCivs = 0x24;  // the database's civs: Civ*[], count at +28h; [civ+4] the name
constexpr std::uint32_t kHcLevel = 0x54;   // the home city's level, the max deck size's argument
constexpr std::uint32_t kHcDecks = 0x210;  // the home city's decks: list*[], count at +214h
constexpr std::uint32_t kListIds = 0x10;   // a card list's tech IDs: int[], count at +14h

bool g_civOn = false;   // civDeckSize applied
int g_trimMode = 0;     // trimDecks: 0 off, 1 end, 2 start

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

// Which callee-saved register holds the home city after each call (its return address).
enum Reg { kEbx, kEsi, kEdi, kEbp };
struct Caller {
  std::uint32_t ret;
  Reg reg;
  const uhc::Site* site;
  bool on;
};
Caller g_callers[] = {
    {0x00669276, kEsi, &uhc::sites::kCivDeckCall669271, false},  // home city reset (level set at 0x669216)
    {0x00852E4A, kEsi, &uhc::sites::kCivDeckCall852E45, false},  // home city update -> [hc+51Ch]
    {0x00852F77, kEdi, &uhc::sites::kCivDeckCall852F72, false},
    {0x0085681C, kEsi, &uhc::sites::kCivDeckCall856817, false},  // home city load -> [hc+51Ch]
    {0x0085E5D1, kEbp, &uhc::sites::kCivDeckCall85E5CC, false},
    {0x0085E5F2, kEbp, &uhc::sites::kCivDeckCall85E5ED, false},
    {0x00865D1F, kEbx, &uhc::sites::kCivDeckCall865D1A, false},
    {0x00865E9C, kEbx, &uhc::sites::kCivDeckCall865E97, false},
};

struct Rule {
  int limit;
  std::vector<std::string> civs;
};
std::vector<Rule> g_rules;

// The limits by civ ID (0 = none), for the database they were resolved in: civs.xml is read
// again with each new database.
const char* g_resolvedDb = nullptr;
std::int32_t g_resolvedCount = -1;
std::vector<int> g_limits;
std::vector<std::uint8_t> g_logged;  // per civ ID: the first lowered limit is logged

void Resolve(const char* db, std::int32_t count) {
  g_resolvedDb = db;
  g_resolvedCount = count;
  g_limits.assign(static_cast<std::size_t>(count > 0 ? count : 0), 0);
  g_logged.assign(g_limits.size(), 0);
  for (const Rule& rule : g_rules) {
    for (const std::string& name : rule.civs) {
      const std::int32_t id = kCivIdByName(db, name.c_str());
      if (id < 0 || id >= count) {
        uhc::Log(L"civDeckSize: %hs is not a civ in civs.xml; ignored", name.c_str());
        continue;
      }
      g_limits[static_cast<std::size_t>(id)] = rule.limit;
      uhc::Log(L"civDeckSize: %hs (civ %d) at most %d cards", name.c_str(), id, rule.limit);
    }
  }
}

}  // namespace

namespace {

// The civDeckSize limit of hc's civ lowered onto size (size when none).
std::int32_t CapForCiv(const char* db, const char* hc, std::int32_t size, std::uint32_t ret) {
  const std::int32_t count = Field<std::int32_t>(db, kDbCivs + 4);
  if (db != g_resolvedDb || count != g_resolvedCount) {
    Resolve(db, count);
  }
  const std::int32_t civ = Field<std::int32_t>(hc, kHcCiv);
  if (civ < 0 || civ >= count) {
    return size;
  }
  const int limit = g_limits[static_cast<std::size_t>(civ)];
  if (limit == 0 || size <= limit) {
    return size;
  }
  if (ret != 0 && !g_logged[static_cast<std::size_t>(civ)]) {
    g_logged[static_cast<std::size_t>(civ)] = 1;
    const char* civObj = Field<const char**>(db, kDbCivs)[civ];
    const char* name = civObj == nullptr ? nullptr : Field<const char*>(civObj, 4);
    uhc::Log(L"civDeckSize: %hs home city (call 0x%X): deck limit %d -> %d", name ? name : "?", ret - 5, size,
             limit);
  }
  return limit;
}

const char* CivName(const char* db, const char* hc) {
  const std::int32_t civ = Field<std::int32_t>(hc, kHcCiv);
  if (civ < 0 || civ >= Field<std::int32_t>(db, kDbCivs + 4)) {
    return "?";
  }
  const char* civObj = Field<const char**>(db, kDbCivs)[civ];
  const char* name = civObj == nullptr ? nullptr : Field<const char*>(civObj, 4);
  return name ? name : "?";
}

}  // namespace

// From the hook, after the stock body: the result for this call.
extern "C" std::int32_t __stdcall UhcCivDeckSizeCap(const char* db, std::uint32_t ret, std::int32_t size,
                                                    const char* ebx, const char* esi, const char* edi,
                                                    const char* ebp) {
  const char* hc = nullptr;
  for (const Caller& caller : g_callers) {
    if (caller.ret == ret) {
      if (caller.on) {
        hc = caller.reg == kEbx ? ebx : caller.reg == kEsi ? esi : caller.reg == kEdi ? edi : ebp;
      }
      break;
    }
  }
  if (hc == nullptr || db == nullptr) {
    return size;
  }
  return CapForCiv(db, hc, size, ret);
}

// From the hook on the head of the deck card builder 0x6301DE, before its body: cuts a deck of hc to
// the home city's limit.
extern "C" void __stdcall UhcTrimDeck(char* list, const char* hc) {
  if (g_trimMode == 0 || list == nullptr || hc == nullptr) {
    return;
  }
  // Only the home city's decks: the builder also fills [hc+26Ch], which is not one.
  const std::int32_t decks = Field<std::int32_t>(hc, kHcDecks + 4);
  char* const* deckArray = Field<char* const*>(hc, kHcDecks);
  std::int32_t index = -1;
  for (std::int32_t i = 0; deckArray != nullptr && i < decks; ++i) {
    if (deckArray[i] == list) {
      index = i;
      break;
    }
  }
  if (index < 0) {
    return;
  }
  // A home city whose file has not given its civ yet is still loading: leave its decks alone.
  if (Field<std::int32_t>(hc, kHcCiv) < 0) {
    return;
  }
  const char* db = *kWorld == nullptr ? nullptr : Field<const char*>(*kWorld, 0x140);
  if (db == nullptr) {
    return;
  }
  // The stock limit (deckCardCount applies inside it; called from here, civDeckSize's hook keeps it),
  // then civDeckSize's for the civ.
  std::int32_t limit = kMaxDeckSize(db, Field<std::int32_t>(hc, kHcLevel));
  if (g_civOn) {
    limit = CapForCiv(db, hc, limit, 0);
  }
  std::int32_t* ids = *reinterpret_cast<std::int32_t**>(list + kListIds);
  std::int32_t& count = *reinterpret_cast<std::int32_t*>(list + kListIds + 4);
  if (limit < 1 || count <= limit || ids == nullptr) {
    return;
  }
  const std::int32_t before = count;
  if (g_trimMode == 2) {
    std::memmove(ids, ids + (before - limit), static_cast<std::size_t>(limit) * sizeof(std::int32_t));
  }
  count = limit;
  uhc::Log(L"trimDecks: %hs home city (level %d), deck %d: %d cards -> %d, the %hs ones cut", CivName(db, hc),
           Field<std::int32_t>(hc, kHcLevel), index, before, limit, g_trimMode == 2 ? "first" : "last");
}

namespace uhc {

// civDeckSize <N> <Civ> [<Civ> ...], one line per limit.
Outcome ApplyCivDeckSize(const Config& config) {
  const auto* lines = config.All("civDeckSize");
  if (lines == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const Config::Args& args : *lines) {
    char* end = nullptr;
    const long n = args.empty() ? 0 : std::strtol(args[0].c_str(), &end, 10);
    if (args.size() < 2 || end == nullptr || *end != '\0' || n < 1 || n > kMaxLimit) {
      Log(L"civDeckSize: expected civDeckSize <N from 1 to %d> <Civ> ...", kMaxLimit);
      return Outcome::kFailed;
    }
    g_rules.push_back({static_cast<int>(n), Config::Args(args.begin() + 1, args.end())});
  }
  if (!VerifyAll("civDeckSize", {&sites::kCivDeckHead})) {
    return Outcome::kFailed;
  }
  int on = 0;
  for (Caller& caller : g_callers) {
    caller.on = Matches(*caller.site);
    if (caller.on) {
      ++on;
    } else {
      Log(L"civDeckSize: the call 0x%X is not the stock code; its home city keeps the stock limit",
          caller.ret - 5);
    }
  }
  if (!WriteJmp(sites::kCivDeckHead.va, reinterpret_cast<const void*>(&UhcCivDeckSizeHook), 6)) {
    return Outcome::kFailed;
  }
  Log(L"civDeckSize: %d limit line(s), %d of 8 calls", static_cast<int>(g_rules.size()), on);
  g_civOn = true;
  return Outcome::kApplied;
}

// trimDecks <end|start>: a deck over its home city's limit loses the cards past it.
Outcome ApplyTrimDecks(const Config& config) {
  const Config::Args* args = config.First("trimDecks");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  const std::string mode = args->empty() ? "end" : (*args)[0];
  if (_stricmp(mode.c_str(), "end") == 0) {
    g_trimMode = 1;
  } else if (_stricmp(mode.c_str(), "start") == 0) {
    g_trimMode = 2;
  } else {
    Log(L"trimDecks: expected trimDecks [end|start]");
    return Outcome::kFailed;
  }
  if (!VerifyAll("trimDecks", {&sites::kDeckCardBuildHead})) {
    g_trimMode = 0;
    return Outcome::kFailed;
  }
  if (!WriteJmp(sites::kDeckCardBuildHead.va, reinterpret_cast<const void*>(&UhcTrimDecksHook), 5)) {
    g_trimMode = 0;
    return Outcome::kFailed;
  }
  Log(L"trimDecks: a deck over its limit loses its %hs cards", g_trimMode == 2 ? "first" : "last");
  return Outcome::kApplied;
}

}  // namespace uhc
