// levyMessages [log]: the text of a levy shows when the levy is called, not when it becomes available.
//
// A levy is a command of protounitcommands.xml that runs spawnUnits and has an <associatedtech>. Calling it is the
// action CommandResearch (start 0x9D543F): it takes the cost and the research points of that tech, and when it ends it
// runs the command's text (0x9D5743, the call of 0x8D281F). It never activates the tech, so the tech's <Effect
// type="TextOutput"> does not run then. It runs when the tech becomes active (0x94CF27), which is what makes the
// command available: for a levy of a civ's starting techs that is while the match loads, where nobody sees it; for one
// that an age or another tech turns on, it is in the middle of the match, as a false alarm ("... has been called").
//
// The key changes both ends, for the techs linked to a spawnUnits command and no other:
//
//   - their TextOutput effects print nothing when the tech becomes active (the effect's apply, 0x7FBC8D), and the line
//     "<tech> has been researched" of the activation is left out too (its test of the flag YPNoTextMessage, 0x94D120);
//   - when a called levy ends, those TextOutput effects run, with the game's own function: all="true" tells every
//     player but the one who called it, without it only that player reads it. %s is the caller's name, as in the game.
//
// A tech may have both lines. UI text only: nothing of the simulation changes, and nothing is saved.
#include <windows.h>

#include <cstdint>
#include <cwchar>
#include <string>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"

extern "C" {
void UhcLevyTextHook();
void UhcLevyResearchedHook();
void UhcLevyDoneHook();
}

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +140h database
constexpr std::uint32_t kTextApply = 0x007FBC8D;
constexpr std::uint32_t kResearchedTest = 0x0094D120;
constexpr std::uint32_t kDoneCall = 0x009D5743;
constexpr std::uint32_t kTextOutputVtable = 0x00B96A40;
constexpr std::int32_t kNoTextMessage = 0x37;  // YPNoTextMessage

// The command records [db+2968h], count [db+296Ch], 4Ch bytes each.
constexpr std::uint32_t kCommands = 0x2968;
constexpr std::uint32_t kCommandSize = 0x4C;
constexpr std::uint32_t kCommandTech = 0x20;

// A tech's definition: +0 its ID, its effects [+24h], their count [+28h].
constexpr std::uint32_t kEffects = 0x24;
constexpr std::uint32_t kEffectCount = 0x28;

using PlayerByIdFn = char*(__thiscall*)(const char* world, std::int32_t id);
using TechStatusFn = const char*(__thiscall*)(const char* techs, std::int32_t player, std::int32_t tech);
using FlagTestFn = bool(__thiscall*)(const void* bits, std::int32_t flag);
using RunCommandFn = bool(__thiscall*)(char* player, std::int32_t command, const char* unit);
using EffectApplyFn = void(__thiscall*)(const char* effect, char* player, std::int32_t tech, std::int32_t a,
                                        std::int32_t b);

const auto kTechStatus = reinterpret_cast<TechStatusFn>(0x0094ADAA);
const auto kFlagTest = reinterpret_cast<FlagTestFn>(0x0044D863);
const auto kRunCommand = reinterpret_cast<RunCommandFn>(0x008D281F);
const auto kApplyText = reinterpret_cast<EffectApplyFn>(kTextApply);

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

bool g_log = false;
bool g_calling = false;  // a called levy's text is being printed

const char* GameField(std::uint32_t offset) {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  return game == nullptr ? nullptr : Field<const char*>(game, offset);
}

// The record of command `index`, or null.
const char* Command(std::int32_t index) {
  const char* db = GameField(0x140);
  if (db == nullptr || index < 0 || index >= Field<std::int32_t>(db, kCommands + 4)) {
    return nullptr;
  }
  const char* records = Field<const char*>(db, kCommands);
  return records == nullptr ? nullptr : records + static_cast<std::uint32_t>(index) * kCommandSize;
}

bool SpawnsUnits(const char* record) {
  const auto* text = Field<const wchar_t*>(record, 0);
  return text != nullptr && _wcsnicmp(text, L"spawnUnits", 10) == 0;
}

// Runs at every tech activation with a text: a few hundred records, read as they are, so a data reload needs nothing.
bool IsLevyTech(std::int32_t tech) {
  if (tech < 0) {
    return false;
  }
  for (std::int32_t i = 0;; ++i) {
    const char* record = Command(i);
    if (record == nullptr) {
      return false;
    }
    if (Field<std::int32_t>(record, kCommandTech) == tech && SpawnsUnits(record)) {
      return true;
    }
  }
}

void PrintLevyText(char* player, std::int32_t command) {
  const char* record = Command(command);
  const char* world = GameField(0x13C);
  if (record == nullptr || world == nullptr || !SpawnsUnits(record)) {
    return;
  }
  const std::int32_t tech = Field<std::int32_t>(record, kCommandTech);
  const char* techs = Field<const char*>(world, 0x7C);
  if (tech < 0 || techs == nullptr) {
    return;
  }
  const std::int32_t id = Field<std::int32_t>(player, 0);
  const char* status = kTechStatus(techs, id, tech);
  const char* definition = status == nullptr ? nullptr : Field<const char*>(status, 0);
  if (definition == nullptr) {
    return;
  }
  const auto* effects = Field<const char* const*>(definition, kEffects);
  const std::int32_t count = Field<std::int32_t>(definition, kEffectCount);
  int printed = 0;
  g_calling = true;
  for (std::int32_t i = 0; effects != nullptr && i < count; ++i) {
    if (effects[i] != nullptr && Field<std::uint32_t>(effects[i], 0) == kTextOutputVtable) {
      kApplyText(effects[i], player, tech, 0, 0);
      ++printed;
    }
  }
  g_calling = false;
  if (g_log) {
    uhc::Log(L"levyMessages: player %d called a levy (command %d, tech %d): %d text(s) printed", id, command, tech,
             printed);
  }
}

}  // namespace

// The TextOutput effect of `tech` is about to run: true to print nothing.
extern "C" bool __stdcall UhcLevyTextMuted(const char* player, std::int32_t tech) {
  if (g_calling || !IsLevyTech(tech)) {
    return false;
  }
  if (g_log) {
    uhc::Log(L"levyMessages: player %d: the levy tech %d became active; its text waits for the call",
             player == nullptr ? -1 : Field<std::int32_t>(player, 0), tech);
  }
  return true;
}

// The activation's test of the flag YPNoTextMessage on the tech status: true leaves out "... has been researched".
extern "C" bool __stdcall UhcLevyResearchedMuted(const char* status) {
  const char* definition = Field<const char*>(status, 0);
  return kFlagTest(status, kNoTextMessage) ||
         (definition != nullptr && IsLevyTech(Field<std::int32_t>(definition, 0)));
}

// A called levy ended: run its command as the game does, then print its text.
extern "C" bool __stdcall UhcLevyDone(char* player, std::int32_t command, const char* unit) {
  const bool done = kRunCommand(player, command, unit);
  if (player != nullptr) {
    PrintLevyText(player, command);
  }
  return done;
}

namespace uhc {

Outcome ApplyLevyMessages(const Config& config) {
  const Config::Args* args = config.First("levyMessages");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  g_log = false;
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else {
      Log(L"levyMessages: unexpected argument %hs (expected: [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll("levyMessages", {&sites::kLevyTextApply, &sites::kLevyTextVtable, &sites::kLevyResearchedTest,
                                  &sites::kLevyDoneCall, &sites::kLevyRunCommand, &sites::kLevyTechStatus})) {
    return Outcome::kFailed;
  }
  if (!WriteJmp(kTextApply, reinterpret_cast<const void*>(&UhcLevyTextHook), 5) ||
      !WriteCall(kResearchedTest, reinterpret_cast<const void*>(&UhcLevyResearchedHook)) ||
      !WriteCall(kDoneCall, reinterpret_cast<const void*>(&UhcLevyDoneHook))) {
    return Outcome::kFailed;
  }
  Log(L"levyMessages: applied%ls", g_log ? L" (log)" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
