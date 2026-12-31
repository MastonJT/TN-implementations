// perCivEffects: onlyciv="<civ>" on any tech <Effect> makes that effect work only for a receiving player whose
// civilization is that one. For shared cards, shared techs and team techs: in a team tech each ally is checked on
// its own.
//
// - The effect parse FUN_00620572 is the only maker of tech effects (from the <Effect> handler 0x620472, which
//   appends the effect to the tech's [def+24h]); its success tail 0x6205EF has the effect and its node, for every
//   effect type. The key reads onlyciv there (0x598F37 / 0x402733, as multiarmor reads damagetype) into a table
//   effect -> civ name; an effect parsed again at the same address without it loses its entry.
// - Every tech effect is applied through the dispatcher 0x7F7E97 and removed through 0x7F8168, once per receiving
//   player (applyEffects 0x94DBE6, also for a team; the pass after a load 0x94DF10; removeEffects 0x94DDC8). Their
//   heads skip a listed effect when the player's first civ ([player+20h], uhc::FirstCivOfPlayer) is not the named
//   one. The decision is made on the receiving player only, never on the local player, so every machine agrees.
// - A player's civ can change in a game (the player Data subtype SetCivilization, 0x8D88CF -> 0x8D53EE), so the
//   decision taken at an apply is kept per effect and player, and the removal follows it: what was skipped is not
//   removed, what was applied is.
// - A civ name that is not in civs.xml: one log line with the tech, and the effect works for no one.
// - The rollovers' effect lines (the advanced info FUN_0071006D, with the detailed help option on: the card, card
//   tree and home city tech rollovers, and the tech rollover 0x4C737C through its chunk 0x6401B7) are each an
//   effect's virtual +18h, called from one place, 0x7100F6. The hook at 0x7100EC skips a listed effect's line when
//   the rollover's civ is not the named one: the home city's while a home city rollover is built (rolloverciv.h; an
//   enemy's deck shows the enemy's lines), else the local player's first civ in a game. With neither (no game, no
//   home city) the line shows, as in the stock game. UI only.
// - The units a tech gives are counted before it is sent or researched: their population by FUN_0094D6CD (the card's
//   "Pop: N", the shipment panel's grey, the send, the research checks) and their build limits by FUN_0094D50A. Both
//   walk the tech's effects for a player; hooks at 0x94D714 and 0x94D55C leave out a listed effect of another civ
//   than that player's, so a Brazilian sending a card with an Austro-Hungarian Hussar needs no room for it. The
//   player is the one the game asks about (the card's owner, the researcher), never the local player.
#include <windows.h>

#include <cstdint>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../namelists.h"
#include "../patch.h"
#include "../rolloverciv.h"

extern "C" {
void UhcPerCivParseHook();
void UhcPerCivApplyHook();
void UhcPerCivRemoveHook();
void UhcPerCivLineHook();
void UhcPerCivPopHook();
void UhcPerCivLimitHook();
std::uint32_t g_uhcPerCivCount = 0;  // entries in g_effects, read by the hooks without the lock
}

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +140h database
constexpr std::uint32_t kHandlerReturn = 0x006204BB;
constexpr int kMaxLogLines = 300;

using XmlAttribute = bool(__thiscall*)(const void* node, const char* name, const void** out);
using XmlText = const char*(__thiscall*)(const void* text);
using CivIdByName = std::int32_t(__thiscall*)(char* database, const char* name);
using LocalPlayerFn = char*(__fastcall*)(char* game, void* unusedEdx);
const auto kXmlAttribute = reinterpret_cast<XmlAttribute>(0x00598F37);
const auto kXmlText = reinterpret_cast<XmlText>(0x00402733);
const auto kCivIdByName = reinterpret_cast<CivIdByName>(0x0058E71F);
const auto kLocalPlayer = reinterpret_cast<LocalPlayerFn>(0x00407E8A);  // 0 without a world

struct Entry {
  std::string civ;            // as written in the data
  std::int32_t tech = -1;     // the tech's ID, for the log (-1: not known)
  const char* database = nullptr;  // the database civ was resolved against
  std::int32_t civCount = -1;
  std::int32_t civId = -1;    // -1: not a civ
  bool warned = false;
};

std::mutex g_lock;
std::unordered_map<const void*, Entry> g_effects;
std::map<std::pair<const void*, std::int32_t>, bool> g_applied;  // (effect, player ID) -> applied at the last apply
bool g_log = false;
int g_logLines = 0;
bool g_lines = false;  // the rollover line filter is installed
bool g_counts = false;  // the population and build limit counts are filtered

template <typename T>
T Field(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

char* Database() {
  char* game = *reinterpret_cast<char**>(kGameGlobal);
  return game == nullptr ? nullptr : Field<char*>(game, 0x140);
}

const wchar_t* TechName(std::int32_t id) {
  const char* database = Database();
  if (database == nullptr || id < 0) {
    return L"?";
  }
  const wchar_t* const* names = Field<const wchar_t* const*>(database, 0x3824);
  if (names == nullptr || id >= Field<std::int32_t>(database, 0x3828) || names[id] == nullptr) {
    return L"?";
  }
  return names[id];
}

// The civ ID the entry names, resolved against the current civs.xml (again when it is read again). -1 before
// civs.xml is read, or for a name that is not a civ (logged once, with the tech).
std::int32_t CivId(Entry& entry) {
  char* database = Database();
  const std::int32_t count = database == nullptr ? 0 : Field<std::int32_t>(database, 0x28);
  if (count <= 0) {
    return -1;
  }
  if (database != entry.database || count != entry.civCount) {
    entry.database = database;
    entry.civCount = count;
    const std::int32_t id = kCivIdByName(database, entry.civ.c_str());
    entry.civId = id >= 0 && id < count ? id : -1;
    if (entry.civId < 0 && !entry.warned) {
      entry.warned = true;
      uhc::Log(L"perCivEffects: tech %d (%ls): onlyciv \"%hs\" is not a civ in civs.xml; the effect works for no one",
               entry.tech, TechName(entry.tech), entry.civ.c_str());
    }
  }
  return entry.civId;
}

void Note(const wchar_t* what, const Entry& entry, std::int32_t player, std::int32_t civ) {
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    uhc::Log(L"perCivEffects: %ls tech %d (%ls), onlyciv %hs, player %d (civ %d)", what, entry.tech,
             TechName(entry.tech), entry.civ.c_str(), player, civ);
  }
}

// The civ whose effect lines a rollover shows: the home city's in a home city rollover, else the local player's
// first civ in a game; -1 when there is neither.
std::int32_t RolloverCiv() {
  const std::int32_t homeCityCiv = uhc::RolloverHomeCityCiv();
  if (homeCityCiv >= 0) {
    return homeCityCiv;
  }
  char* game = *reinterpret_cast<char**>(kGameGlobal);
  if (game == nullptr || Field<const void*>(game, 0x13C) == nullptr) {
    return -1;
  }
  const char* player = kLocalPlayer(game, nullptr);
  return player == nullptr ? -1 : uhc::FirstCivOfPlayer(player);
}

}  // namespace

extern "C" {

// From the parse hook: the effect, its node, the return address of the parse and the slot that holds the tech's
// definition when that return address is the <Effect> handler's.
void __cdecl UhcPerCivParsed(const void* effect, const void* node, std::uint32_t ret, const void* def) {
  const void* text = nullptr;
  const char* name = nullptr;
  if (node != nullptr && kXmlAttribute(node, "onlyciv", &text) && text != nullptr) {
    name = kXmlText(text);
  }
  std::lock_guard<std::mutex> guard(g_lock);
  if (name == nullptr || *name == 0) {
    if (g_effects.erase(effect) != 0) {
      g_uhcPerCivCount = static_cast<std::uint32_t>(g_effects.size());
    }
    return;
  }
  Entry entry;
  entry.civ = name;
  if (ret == kHandlerReturn && def != nullptr) {
    entry.tech = Field<std::int32_t>(def, 0);
  }
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    uhc::Log(L"perCivEffects: tech %d: an effect for %hs only", entry.tech, name);
  }
  g_effects[effect] = std::move(entry);
  g_uhcPerCivCount = static_cast<std::uint32_t>(g_effects.size());
}

// From the apply head: false skips the effect for this player.
bool __cdecl UhcPerCivAllowApply(const void* effect, const char* player, std::int32_t techId) {
  std::lock_guard<std::mutex> guard(g_lock);
  const auto found = g_effects.find(effect);
  if (found == g_effects.end() || player == nullptr) {
    return true;
  }
  Entry& entry = found->second;
  if (entry.tech < 0) {
    entry.tech = techId;
  }
  const std::int32_t want = CivId(entry);
  const std::int32_t civ = uhc::FirstCivOfPlayer(player);
  const bool apply = want >= 0 && civ == want;
  const std::int32_t playerId = Field<std::int32_t>(player, 0);
  g_applied[{effect, playerId}] = apply;
  Note(apply ? L"apply" : L"skip", entry, playerId, civ);
  return apply;
}

// From the removal head: removes what the last apply to this player applied; with no apply seen (none in this
// session), decides by the player's civ now.
bool __cdecl UhcPerCivAllowRemove(const void* effect, const char* player) {
  std::lock_guard<std::mutex> guard(g_lock);
  const auto found = g_effects.find(effect);
  if (found == g_effects.end() || player == nullptr) {
    return true;
  }
  Entry& entry = found->second;
  const std::int32_t playerId = Field<std::int32_t>(player, 0);
  const std::int32_t civ = uhc::FirstCivOfPlayer(player);
  bool remove;
  const auto seen = g_applied.find({effect, playerId});
  if (seen != g_applied.end()) {
    remove = seen->second;
    g_applied.erase(seen);
  } else {
    const std::int32_t want = CivId(entry);
    remove = want >= 0 && civ == want;
  }
  Note(remove ? L"remove" : L"keep skipped", entry, playerId, civ);
  return remove;
}

// From the rollover line hook: false leaves out this effect's line (the effect is listed and the rollover is for
// another civ, or it names no civ).
bool __cdecl UhcPerCivShowLine(const void* effect) {
  std::lock_guard<std::mutex> guard(g_lock);
  const auto found = g_effects.find(effect);
  if (found == g_effects.end()) {
    return true;
  }
  Entry& entry = found->second;
  const std::int32_t want = CivId(entry);
  const std::int32_t civ = RolloverCiv();
  const bool show = want >= 0 && (civ < 0 || civ == want);
  Note(show ? L"rollover line shown," : L"rollover line hidden,", entry, -1, civ);
  return show;
}

// From the population and build limit hooks: false when this listed effect gives the player nothing (another civ,
// or a name that is no civ), so its units are not counted. Simulation: reads only that player and the data.
bool __cdecl UhcPerCivUnitsCount(const void* effect, const char* player) {
  std::lock_guard<std::mutex> guard(g_lock);
  const auto found = g_effects.find(effect);
  if (found == g_effects.end() || player == nullptr) {
    return true;
  }
  Entry& entry = found->second;
  const std::int32_t want = CivId(entry);
  return want >= 0 && uhc::FirstCivOfPlayer(player) == want;
}

}  // extern "C"

namespace uhc {

Outcome ApplyPerCivEffects(const Config& config) {
  const Config::Args* args = config.First("perCivEffects");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") != 0) {
      Log(L"perCivEffects: unknown option %hs; feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
    g_log = true;
  }
  if (!VerifyAll("perCivEffects", {&sites::kPerCivEffectParsed, &sites::kPerCivEffectCaller,
                                   &sites::kPerCivApplyHead, &sites::kPerCivRemoveHead}) ||
      !WriteJmp(sites::kPerCivEffectParsed.va, reinterpret_cast<const void*>(&UhcPerCivParseHook), 5) ||
      !WriteJmp(sites::kPerCivApplyHead.va, reinterpret_cast<const void*>(&UhcPerCivApplyHook), 6) ||
      !WriteJmp(sites::kPerCivRemoveHead.va, reinterpret_cast<const void*>(&UhcPerCivRemoveHook), 6)) {
    return Outcome::kFailed;
  }
  // The rollover lines: optional. Without the line site the effects still apply by civ and every line shows; without
  // the rollover civ sites the lines follow the local player's civ.
  g_lines = VerifyAll("perCivEffects (rollover lines)", {&sites::kPerCivEffectLine, &sites::kLocalPlayerObject}) &&
            WriteJmp(sites::kPerCivEffectLine.va, reinterpret_cast<const void*>(&UhcPerCivLineHook), 0x0D);
  const bool homeCity = g_lines && InstallRolloverCiv("perCivEffects", g_log);
  // The counts of the units a tech gives (population, build limits): optional too. Without them a player still needs
  // room for another civ's units before sending such a card, as before.
  g_counts = VerifyAll("perCivEffects (unit counts)", {&sites::kPerCivPopSum, &sites::kPerCivBuildLimit}) &&
             WriteJmp(sites::kPerCivPopSum.va, reinterpret_cast<const void*>(&UhcPerCivPopHook), 7) &&
             WriteJmp(sites::kPerCivBuildLimit.va, reinterpret_cast<const void*>(&UhcPerCivLimitHook), 7);
  Log(L"perCivEffects: the Effect attribute onlyciv is on (every player needs the same line); rollover lines %ls; unit counts "
      L"%ls",
      !g_lines ? L"NOT filtered (every civ's lines show)"
               : homeCity ? L"by the rollover's civ (a home city's, else the local player's)"
                          : L"by the local player's civ (home city rollovers NOT hooked)",
      g_counts ? L"by the player's civ (population, build limits)" : L"NOT filtered (another civ's units count)");
  return Outcome::kApplied;
}

}  // namespace uhc
