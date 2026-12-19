// researchInAllSelected [log]: a click on a tech with <Flag>ResearchInAllSelected</Flag>, or on a command whose
// associated tech has it, starts it in every selected building that can, as a click on a unit trains one in each.
//
// Stock: the button of a tech runs researchByID(tech, unit, player) (0x7DF3F9) and the button of a command with an
// associated tech runs commandResearch(command, unit) (0x7DB932), both with the one building the panel shows, from
// the command panel, the native panel and the trade route panel alike. Each sends one order (kinds 1 and 3Eh). The
// hotkey command researchTechInSelected("X") (0x7DF54D) already walks the selection and calls 0x7DF3F9 for each.
//
// The key hooks the heads of the two handlers. The stock order goes first, for the building clicked; then, when that
// building is in the local player's selection and the tech is marked, the same stock order is sent for each other
// selected building of the player that is finished, lists the tech or the command and passes the tests stock makes
// for its button. Nothing is paid or started here: each order is checked and paid when it runs, on every PC, so a
// building that cannot be paid for is refused as in stock. The call from researchTechInSelected is left alone.
//
// Stock, a tech is researched in one building at a time, also with YPInfiniteTech: the start sets bit 0Eh of its
// status (0x94C4A5) and each update its progress (0x94C285, the byte +20h), and the can-research test refuses a tech
// with either, with "is not ready to research". Both functions leave a tech with UniqueProtoUnitInstance (bit 0Dh)
// alone, which is what lets it run in several buildings. The key hooks their heads and gives a marked tech with
// YPInfiniteTech (bit 1Dh) the same treatment: neither is set, so each selected building takes it and a further click
// queues it again, up to the queue's length. Clearing the bit is stock's (the research's first update does it). The
// progress is written as 0 at each update, because a game saved without the key holds the one its research had, and
// nothing else would clear it: the tech would stay "not ready" for the rest of the match.
// This is a rule of the match: every player needs the key and the same data.
//
// A marked tech that can be researched once keeps its one building. A command is kept per building by stock.
//
// With the option shift, the other buildings get the order only while Shift is held, asked of the game's own input
// object (the query the HP bars make for Alt, with 0 for Shift); a plain click starts it in the one building, as stock.
// The test is made on the PC that clicked, before any order is sent, so it changes nothing in the match's rules.
#include <cstdint>
#include <string>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../techflags.h"

extern "C" {
void UhcResearchByIdHook();
void UhcCommandResearchHook();
void UhcResearchingMarkHook();
void UhcResearchProgressHook();
// The stock handler 0x7DF3F9 past the hook: cdecl(tech, unit, player, click sound).
void __cdecl UhcResearchByIdStock(std::int32_t tech, std::int32_t unit, std::int32_t player, std::int32_t sound);
}

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +140h database, +3C0h local player ID
constexpr std::uint32_t kInputGlobal = 0x00C66244;  // [[[it]+74h]+2Ch] the input object, vtable +34h: modifier held
constexpr std::uint32_t kResearchById = 0x007DF3F9;
constexpr std::uint32_t kCommandResearch = 0x007DB932;
constexpr std::uint32_t kResearchingMark = 0x0094C4A5;
constexpr std::uint32_t kResearchProgress = 0x0094C285;
constexpr std::uint32_t kSelectedLoopReturn = 0x007DF685;  // researchTechInSelected's own call
constexpr std::int32_t kMaxTech = 1 << 20;
constexpr int kMaxLogLines = 200;

constexpr std::uint32_t kUniqueInstance = 0x0D;
constexpr std::uint32_t kInfinite = 0x1D;

// The command records [db+2968h], count [db+296Ch], 4Ch bytes each.
constexpr std::uint32_t kCommands = 0x2968;
constexpr std::uint32_t kCommandSize = 0x4C;
constexpr std::uint32_t kCommandTech = 0x20;
constexpr std::uint32_t kCommandPrereq = 0x24;

constexpr std::uint8_t kTechRow = 1;
constexpr std::uint8_t kCommandRow = 2;

struct Selected {
  std::int32_t order;
  std::int32_t kind;  // 0 a unit
  std::int32_t unit;
};

using SelectionFn = const char*(__thiscall*)(const char* game);
using SelectedAtFn = const Selected*(__thiscall*)(const char* list, std::int32_t index);
using UnitByIdFn = const char*(__thiscall*)(const char* world, std::int32_t id);
using TechStatusFn = const char*(__thiscall*)(const char* techs, std::int32_t player, std::int32_t tech);
using PlayerTechFn = bool(__thiscall*)(const char* player, std::int32_t tech);
using CanResearchFn = bool(__thiscall*)(const char* status, const char* unit);
using ActiveFn = bool(__thiscall*)(const char* status, std::int32_t unused);
using UnitTestFn = bool(__thiscall*)(const char* unit);
using CallingFn = bool(__thiscall*)(const char* actions, std::int32_t command);
using InListFn = bool(__thiscall*)(const char* list, const std::int32_t* value);
using KeyQueryFn = bool(__thiscall*)(void* input, std::int32_t key);
using SendCommandFn = bool(__thiscall*)(const char* game, std::int32_t player, std::int32_t command,
                                        std::int32_t unit);

const auto kSelection = reinterpret_cast<SelectionFn>(0x004051B6);
const auto kSelectedAt = reinterpret_cast<SelectedAtFn>(0x004BA9AE);
const auto kUnitById = reinterpret_cast<UnitByIdFn>(0x0044CC6D);
const auto kTechStatus = reinterpret_cast<TechStatusFn>(0x0094ADAA);
const auto kPlayerHasTech = reinterpret_cast<PlayerTechFn>(0x004C5725);
const auto kCanResearch = reinterpret_cast<CanResearchFn>(0x004C6968);
const auto kTechActive = reinterpret_cast<ActiveFn>(0x00480476);
const auto kIsBuilt = reinterpret_cast<UnitTestFn>(0x0044DDB4);
const auto kCalling = reinterpret_cast<CallingFn>(0x004C60AA);
const auto kInList = reinterpret_cast<InListFn>(0x00447F3C);
const auto kSendCommand = reinterpret_cast<SendCommandFn>(0x0083049F);

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

std::vector<bool> g_flagged;  // by tech ID; filled while the techtree loads
bool g_log = false;
bool g_needShift = false;
int g_logLines = 0;
std::vector<std::int32_t> g_toldOnce;  // techs whose "researched once" line is in the log

bool LogLine() { return g_log && g_logLines < kMaxLogLines && ++g_logLines != 0; }

bool ReadFlag(char* record, const char* name) {
  if (_stricmp(name, "ResearchInAllSelected") != 0) {
    return false;
  }
  const char* def = Field<const char*>(record, 0);
  const std::int32_t tech = def == nullptr ? -1 : Field<std::int32_t>(def, 0);
  if (tech < 0 || tech >= kMaxTech) {
    return true;
  }
  if (static_cast<std::size_t>(tech) >= g_flagged.size()) {
    g_flagged.resize(static_cast<std::size_t>(tech) + 1, false);
  }
  g_flagged[static_cast<std::size_t>(tech)] = true;
  if (LogLine()) {
    uhc::Log(L"researchInAllSelected: tech %d has the ResearchInAllSelected flag", tech);
  }
  return true;
}

bool Flagged(std::int32_t tech) {
  return tech >= 0 && static_cast<std::size_t>(tech) < g_flagged.size() && g_flagged[static_cast<std::size_t>(tech)];
}

bool HasBit(const char* status, std::uint32_t bit) {
  return bit < Field<std::uint32_t>(status, 8) &&
         (Field<const std::uint8_t*>(status, 4)[bit / 8] >> (bit % 8) & 1) != 0;
}

const char* Game() { return *reinterpret_cast<const char* const*>(kGameGlobal); }

// Shift, as the game's input object has it (0 Shift, 1 Ctrl, 2 Alt). A posted WM_KEYDOWN of VK_SHIFT sets it.
bool ShiftHeld() {
  const char* root = *reinterpret_cast<const char* const*>(kInputGlobal);
  const char* inner = root == nullptr ? nullptr : Field<const char*>(root, 0x74);
  char* input = inner == nullptr ? nullptr : Field<char*>(inner, 0x2C);
  if (input == nullptr || Field<const void*>(input, 0) == nullptr) {
    return false;
  }
  return Field<KeyQueryFn>(Field<const char*>(input, 0), 0x34)(input, 0);
}

// The option shift and no Shift: the building clicked only.
bool ShiftMissing() {
  if (!g_needShift || ShiftHeld()) {
    return false;
  }
  if (LogLine()) {
    uhc::Log(L"researchInAllSelected: no Shift held; the building clicked only");
  }
  return true;
}

const char* CommandRecord(const char* game, std::int32_t command) {
  const char* db = Field<const char*>(game, 0x140);
  if (db == nullptr || command < 0 || command >= Field<std::int32_t>(db, kCommands + 4)) {
    return nullptr;
  }
  const char* records = Field<const char*>(db, kCommands);
  return records == nullptr ? nullptr : records + static_cast<std::uint32_t>(command) * kCommandSize;
}

// The unit's proto has a row of this kind with this ID (6-byte entries {word ID, byte kind, ...}).
bool Lists(const char* unit, std::uint8_t kind, std::int32_t id) {
  const char* proto = Field<const char*>(unit, 0x5C);
  if (proto == nullptr) {
    return false;
  }
  const auto* entries = Field<const std::uint8_t*>(proto, 0xE8);
  const std::int32_t count = Field<std::int32_t>(proto, 0xEC);
  for (std::int32_t i = 0; entries != nullptr && i < count; ++i) {
    const std::uint8_t* entry = entries + 6 * i;
    if (entry[2] == kind && *reinterpret_cast<const std::uint16_t*>(entry) == static_cast<std::uint16_t>(id)) {
      return true;
    }
  }
  return false;
}

// What stock tests for a command's button beside its tech: not being called in the building, not used up there, and
// the command it needs called before.
bool CommandFree(const char* unit, const char* record, std::int32_t command) {
  const char* actions = Field<const char*>(unit, 0x58);
  if (actions == nullptr || kCalling(actions, command)) {
    return false;
  }
  const char* extra = Field<const char*>(unit, 0xB4);
  const char* used = extra == nullptr ? nullptr : Field<const char*>(extra, 0xC8);
  if (used != nullptr && kInList(used + 0x4C, &command)) {
    return false;
  }
  const std::int32_t prereq = Field<std::int32_t>(record, kCommandPrereq);
  return prereq < 0 || (used != nullptr && kInList(used + 0x4C, &prereq));
}

// The other selected buildings that can take the order. Empty when the clicked one is not in the selection.
// `record` is the command's, null for a tech.
std::vector<std::int32_t> OtherBuildings(const char* game, std::int32_t clicked, std::int32_t tech,
                                         const char* record, std::int32_t command) {
  std::vector<std::int32_t> others;
  const char* world = Field<const char*>(game, 0x13C);
  const char* techs = world == nullptr ? nullptr : Field<const char*>(world, 0x7C);
  const char* list = kSelection(game);
  const std::int32_t local = Field<std::int32_t>(game, 0x3C0);
  if (techs == nullptr || list == nullptr) {
    return others;
  }
  bool clickedSelected = false;
  const std::int32_t count = Field<std::int32_t>(list, 8);
  for (std::int32_t i = 0; i < count; ++i) {
    const Selected* item = kSelectedAt(list, i);
    if (item->kind != 0) {
      continue;
    }
    if (item->unit == clicked) {
      clickedSelected = true;
      continue;
    }
    const char* unit = kUnitById(world, item->unit);
    const char* player = unit == nullptr ? nullptr : Field<const char*>(unit, 0x44);
    if (player == nullptr || Field<std::int32_t>(player, 0) != local || !kIsBuilt(unit)) {
      continue;
    }
    const char* status = kTechStatus(techs, local, tech);
    if (status == nullptr) {
      continue;
    }
    const bool can = record == nullptr
                         ? Lists(unit, kTechRow, tech) && kPlayerHasTech(player, tech) && kCanResearch(status, unit)
                         : Lists(unit, kCommandRow, command) && kTechActive(status, 0) &&
                               CommandFree(unit, record, command);
    if (can) {
      others.push_back(item->unit);
    } else if (LogLine()) {
      uhc::Log(L"researchInAllSelected: selected unit %d cannot take it; skipped", item->unit);
    }
  }
  if (!clickedSelected) {
    others.clear();
  }
  return others;
}

bool ResearchedOnce(const char* game, std::int32_t player, std::int32_t tech) {
  const char* world = Field<const char*>(game, 0x13C);
  const char* techs = world == nullptr ? nullptr : Field<const char*>(world, 0x7C);
  const char* status = techs == nullptr ? nullptr : kTechStatus(techs, player, tech);
  return status == nullptr || (!HasBit(status, kInfinite) && !HasBit(status, kUniqueInstance));
}

}  // namespace

// From the hooks of the mark and of the progress: true keeps the tech free for other buildings.
extern "C" bool __stdcall UhcResearchInParallel(const char* status) {
  const char* def = status == nullptr ? nullptr : Field<const char*>(status, 0);
  return def != nullptr && Flagged(Field<std::int32_t>(def, 0)) && HasBit(status, kInfinite);
}

// From the hook, after the stock order of the building clicked.
extern "C" void __stdcall UhcResearchInAll(std::int32_t tech, std::int32_t unit, std::int32_t player,
                                           std::uint32_t caller) {
  const char* game = Game();
  if (caller == kSelectedLoopReturn || game == nullptr || !Flagged(tech)) {
    return;
  }
  const std::int32_t local = Field<std::int32_t>(game, 0x3C0);
  if (player != -1 && player != local) {
    return;
  }
  if (ResearchedOnce(game, local, tech)) {
    for (const std::int32_t told : g_toldOnce) {
      if (told == tech) {
        return;
      }
    }
    g_toldOnce.push_back(tech);
    uhc::Log(L"researchInAllSelected: tech %d is researched once (no YPInfiniteTech): one building only, as in stock",
             tech);
    return;
  }
  if (ShiftMissing()) {
    return;
  }
  const std::vector<std::int32_t> others = OtherBuildings(game, unit, tech, nullptr, -1);
  for (const std::int32_t other : others) {
    UhcResearchByIdStock(tech, other, local, 0);
  }
  if (!others.empty() && LogLine()) {
    uhc::Log(L"researchInAllSelected: tech %d ordered in unit %d and %d more", tech, unit,
             static_cast<std::int32_t>(others.size()));
  }
}

extern "C" void __stdcall UhcCommandInAll(std::int32_t command, std::int32_t unit) {
  const char* game = Game();
  const char* record = game == nullptr ? nullptr : CommandRecord(game, command);
  if (record == nullptr) {
    return;
  }
  const std::int32_t tech = Field<std::int32_t>(record, kCommandTech);
  if (!Flagged(tech) || ShiftMissing()) {
    return;
  }
  const std::vector<std::int32_t> others = OtherBuildings(game, unit, tech, record, command);
  for (const std::int32_t other : others) {
    kSendCommand(game, Field<std::int32_t>(game, 0x3C0), command, other);
  }
  if (!others.empty() && LogLine()) {
    uhc::Log(L"researchInAllSelected: command %d ordered in unit %d and %d more", command, unit,
             static_cast<std::int32_t>(others.size()));
  }
}

namespace uhc {

Outcome ApplyResearchInAllSelected(const Config& config) {
  const Config::Args* args = config.First("researchInAllSelected");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else if (_stricmp(arg.c_str(), "shift") == 0) {
      g_needShift = true;
    } else {
      Log(L"researchInAllSelected: unknown option %hs (expected: [log] [shift]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (g_needShift) {
    Log(L"researchInAllSelected: shift: the other selected buildings only with Shift held");
  }
  if (!VerifyAll("researchInAllSelected",
                 {&sites::kResearchByIdHead, &sites::kCommandResearchHead, &sites::kResearchSelectedLoop,
                  &sites::kCommandOrderCall, &sites::kSelectedItem, &sites::kCommandRunning, &sites::kCommandUsed,
                  &sites::kResearchingMark, &sites::kResearchProgress}) ||
      !AddTechFlagHandler("researchInAllSelected", ReadFlag) ||
      !WriteJmp(kResearchById, reinterpret_cast<const void*>(&UhcResearchByIdHook), 5) ||
      !WriteJmp(kCommandResearch, reinterpret_cast<const void*>(&UhcCommandResearchHook), 6) ||
      !WriteJmp(kResearchingMark, reinterpret_cast<const void*>(&UhcResearchingMarkHook), 5) ||
      !WriteJmp(kResearchProgress, reinterpret_cast<const void*>(&UhcResearchProgressHook), 8)) {
    return Outcome::kFailed;
  }
  return Outcome::kApplied;
}

}  // namespace uhc
