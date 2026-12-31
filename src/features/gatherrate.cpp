// showGatherRate: the gather rate per second of the selected unit, ("Food 0.84/s"),
// as a stat panel row and as the formatText data ref {currentUnitGatherRateString}. UI only.
//
// Stock: the stat panel (uiunitstatpanel3, rows StackLabel/StackValue 0..8, filled by
// FUN_004D70ED) has a per-second row only for AutoGather units (a Bank, ...): after the HP
// row it asks the unit's AutoGather action for its rate and writes "Food (icon): 0.67/s" with
// a row writer and formatter in the fill's cold part (0x69AF7C..0x69B182). A villager's rate
// exists only inside its gather tick FUN_004ECD87 (BUnitGatherAction::collectStuff_2, once per
// gather animation loop): R = ((cur - base) + k * base) * [world+318h] * the Gathering dance is
// the rate per second, multiplied by the elapsed time, then by [player+37Ch], and added to the
// stockpile. No getter returns it. The data refs currentUnitGatherRate / ...Float / ...String are
// registered (FUN_005CFA7C) with a stub provider that always fails (0x5FDE49).
//
// The record hook (0x4ED044, where ST0 still holds R) copies R * [player+37Ch], the resource,
// the target, the elapsed time and the game time into a DLL table indexed by the gatherer's ID.
// It writes nothing in the game and leaves the x87 stack as it found it, so the simulation is
// unchanged. The panel hook (0x4D7834, after the stock AutoGather row) has the stock row writer
// and formatter write one more row when the single selected unit's record is valid: the unit's
// current action is still the recorded Gather action, in its gathering state, and the record is
// fresh. The data ref currentUnitGatherRateString (id 68h) gets a provider that returns
// "Food 0.67/s", or an empty string when the current unit is not gathering. The int and float
// refs (ids 19h and 1Ah) keep the stub: mod UIs already use {currentUnitGatherRate(gold)}.
// With the minimized interface (optionminimizedui) the stat panel fill returns at its start, and the
// unit panel writes an AutoGather rate itself, in the gadgets unitResourceRateLabel / Value
// (0x69922D..0x699456, gadgets at [panel+33Ch] / [panel+340h]). A hook after that block
// (0x699456) writes the gatherer's rate there. The normal interface has no such gadgets.
// With several units selected, the minimized interface's row sums their rates per resource.
// The hooks are in hooks/gatherrate_hooks.asm.
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <string>
#include <unordered_set>

#include "../features.h"
#include "../unitinfo.h"
#include "../generated/sites.h"
#include "../unitpanel.h"
#include "../log.h"
#include "../patch.h"
#include "../unittypes.h"
#include "../worldref.h"

extern "C" {
// One record per gatherer, written by the tick hook (REC_* in hooks/gatherrate_hooks.asm).
struct UhcGatherRecord {
  std::int32_t unit;      // +00 the gatherer's unit ID; written last
  const char* action;     // +04 the Gather action, the tick's this
  std::int32_t resource;  // +08 [action+70h]
  std::int32_t target;    // +0C [action+14h], the target's unit ID
  float rate;             // +10 per second, with the player's gather multiplier
  float elapsed;          // +14 the tick's elapsed seconds (one gather animation loop)
  std::uint32_t time;     // +18 game time in ms
  std::uint32_t unused;   // +1C
};
}

namespace {

// The hook indexes the table with ID & 3FFFh and ID << 5. The engine's unit IDs go up to 3FFFFh;
// two gatherers that share an index are told apart by the stored ID (the later one wins).
constexpr std::size_t kRecordCount = 0x4000;
static_assert(kRecordCount == 0x4000 && sizeof(UhcGatherRecord) == 0x20,
              "the hook addresses a record as (ID & 3FFFh) << 5");

}  // namespace

extern "C" {
UhcGatherRecord g_uhcGatherRecords[kRecordCount];
std::int32_t g_uhcGatherRowPending = 0;  // 1 between the panel hook's divert and its return
std::int32_t g_uhcGatherRowRes = 0;
float g_uhcGatherRowRate = 0.0f;

void UhcGatherRecordHook();
void UhcGatherPanelHook();
void UhcGatherRowValueHook();
void UhcGatherRateRefHook();
}

namespace {

// Engine layout (docs/engine-symbols.md, "Gathering and the stat panel").
constexpr std::uint32_t kGameGlobal = 0x00C66234;        // game; +13Ch world, +140h database
constexpr std::uint32_t kUiGlobal = 0x00C67310;          // [[+920h]+13Ch]: the data refs' current unit ID

constexpr std::uint8_t kGatheringState = 5;          // [action+61h] while the tick runs (0x4ECC8E)
constexpr std::uint32_t kTreeGatherVtable = 0x00B979D8;  // the current action of a villager on a tree
constexpr std::int32_t kMaxResources = 16;
constexpr std::int32_t kShowAutoGatherRate = 0x9B;   // proto flag; <Flag>DoNotShowAutoGatherRate clears it
constexpr std::int32_t kAbstractShrine = 0x58;       // abstract index: the tick adds nothing (0x4ED14B)
constexpr std::int32_t kStatPanelRows = 9;           // StackLabel/StackValue 0..8 (0x9BBAD1)
constexpr std::int32_t kStringValue = 3;             // data ref value type 3: a BString at +4
constexpr float kWholeEpsilon = 1e-6f;               // 0xBA20B4, the formatter's "%d/s" test

// A record stays valid for two gather animation loops, and at least this long.
constexpr float kMinFreshMs = 2500.0f;
constexpr float kMaxFreshMs = 60000.0f;

using ProtoIsTypeFn = bool(__thiscall*)(const char* proto, std::int32_t typeId);
using ProtoFlagFn = bool(__thiscall*)(const char* proto, std::int32_t bit);
using IsAbstractIndexFn = bool(__thiscall*)(const char* proto, std::int32_t index);
using IsBuiltFn = bool(__thiscall*)(const char* unit);
using ResourceNameIdFn = std::int32_t(__thiscall*)(const char* database, std::int32_t resource);
const auto kProtoIsType = reinterpret_cast<ProtoIsTypeFn>(0x0044D7FA);
const auto kProtoFlag = reinterpret_cast<ProtoFlagFn>(0x0045EE02);
const auto kIsAbstractIndex = reinterpret_cast<IsAbstractIndexFn>(0x0044CAC4);
const auto kIsBuilt = reinterpret_cast<IsBuiltFn>(0x0044DDB4);
const auto kResourceNameId = reinterpret_cast<ResourceNameIdFn>(0x0060782A);

// The engine's string: one pointer to a wide, reference-counted buffer; null is empty.
struct BString {
  wchar_t* text;
};

const wchar_t* const kRateLabelFormat = reinterpret_cast<const wchar_t*>(0x00C36580);  // "%s (<icon=...>):"
using BStringFormatFn = void(__cdecl*)(BString* out, const wchar_t* format, ...);
using ResourceIconFn = const wchar_t*(__thiscall*)(const char* database, std::int32_t resource);
const auto kBStringFormat = reinterpret_cast<BStringFormatFn>(0x00444EFB);
const auto kResourceIcon = reinterpret_cast<ResourceIconFn>(0x00706EFB);
using BStringFromIdFn = BString*(__thiscall*)(BString* self, std::int32_t stringId);
using BStringAssignFn = void(__thiscall*)(BString* self, const BString* source, std::int32_t, std::int32_t);
using BStringFreeFn = void(__thiscall*)(BString* self);
const auto kBStringFromId = reinterpret_cast<BStringFromIdFn>(0x0058EA52);
const auto kBStringAssign = reinterpret_cast<BStringAssignFn>(0x00443BB8);
const auto kBStringFree = reinterpret_cast<BStringFreeFn>(0x004010CA);

// What a data ref provider fills: the evaluator sets type to the ref's registered type.
struct DataRefValue {
  std::int32_t type;
  BString text;  // type 3
};

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

const char* Game() { return *reinterpret_cast<const char* const*>(kGameGlobal); }

const char* World() {
  const char* game = Game();
  return game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
}

const char* Database() {
  const char* game = Game();
  return game == nullptr ? nullptr : Field<const char*>(game, 0x140);
}

// The unit with this ID in the world's table ([world+0Ch], count [world+10h]), as the engine
// looks it up (ID & 3FFFFh, then the stored ID must match); null if it is gone.
const char* UnitById(const char* world, std::int32_t id) {
  if (world == nullptr || id < 0) {
    return nullptr;
  }
  const std::int32_t index = id & 0x3FFFF;
  if (index >= Field<std::int32_t>(world, 0x10)) {
    return nullptr;
  }
  const char* unit = Field<const char* const*>(world, 0x0C)[index];
  return unit != nullptr && Field<std::int32_t>(unit, 0x10) == id ? unit : nullptr;
}

const char* ProtoName(const char* unit) {
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name == nullptr ? "?" : name;
}

bool g_log = false;          // "showGatherRate ... log"
bool g_useMarker = false;    // a unit type was given: only its units get the panel row
std::string g_markerName;
std::int32_t g_markerType = -1;  // set on each database load

struct Rate {
  std::int32_t resource;
  float perSecond;
  std::int32_t target;
};

constexpr std::int32_t kMaxActiveRates = 8;

// All live rates of `unit`: from gatherBoth when gathering a marked target, else the single
// stock rate from CurrentRate. Returns the number of entries written (0 if not gathering).
std::int32_t CurrentRates(const char* world, const char* database, const char* unit, Rate* out, std::int32_t maxOut);

// The unit's current gather rate from its record, or false. Valid while the unit's current
// action ([[unit+58h]+24h]) is the recorded Gather action (or, on a tree, the action over it),
// that action is in its gathering state and still belongs to the unit (actions come from a pool),
// and the record is younger than two of its animation loops (2.5 s at least) in game time. Two
// cases where the tick adds nothing although it computed a rate are left out: a target of type
// AbstractShrine (0x4ED14B) and a player with [player+338h] set (0x4ED1AB).
bool CurrentRate(const char* world, const char* database, const char* unit, Rate* rate) {
  if (world == nullptr || database == nullptr || unit == nullptr) {
    return false;
  }
  const std::int32_t id = Field<std::int32_t>(unit, 0x10);
  if (id < 0) {
    return false;
  }
  const UhcGatherRecord& record = g_uhcGatherRecords[static_cast<std::size_t>(id) & (kRecordCount - 1)];
  const char* manager = Field<const char*>(unit, 0x58);
  const char* current = manager == nullptr ? nullptr : Field<const char*>(manager, 0x24);
  if (record.unit != id || record.action == nullptr || current == nullptr ||
      Field<std::uint8_t>(record.action, 0x61) != kGatheringState || Field<const char*>(record.action, 0x10) != unit) {
    return false;
  }
  // A villager on a tree: its current action is not the Gather action that ticks but another one (vtable 0xB979D8,
  // in its state 5 while the wood comes in; seen in game, 2026-11-21: the record written each loop, the current
  // action that one). The record's own action, state and owner, and its age, then decide.
  if (current != record.action &&
      (Field<std::uint32_t>(current, 0) != kTreeGatherVtable ||
       Field<std::uint8_t>(current, 0x61) != kGatheringState)) {
    return false;
  }
  if (record.resource < 0 || record.resource >= Field<std::int32_t>(database, 0x80) || !(record.rate > 0.0f)) {
    return false;
  }
  const std::int32_t age = static_cast<std::int32_t>(Field<std::uint32_t>(world, 0x108) - record.time);
  float window = record.elapsed > 0.0f ? 2000.0f * record.elapsed : 0.0f;
  window = window < kMinFreshMs ? kMinFreshMs : (window > kMaxFreshMs ? kMaxFreshMs : window);
  if (age < 0 || static_cast<float>(age) > window) {
    return false;
  }
  const char* player = Field<const char*>(unit, 0x44);
  if (player != nullptr && Field<std::int32_t>(player, 0x338) != 0) {
    return false;
  }
  const char* target = UnitById(world, record.target);
  const char* targetProto = target == nullptr ? nullptr : Field<const char*>(target, 0x5C);
  if (targetProto != nullptr && kIsAbstractIndex(targetProto, kAbstractShrine)) {
    return false;
  }
  rate->resource = record.resource;
  rate->perSecond = record.rate;
  rate->target = record.target;
  return true;
}

std::int32_t CurrentRates(const char* world, const char* database, const char* unit, Rate* out, std::int32_t maxOut) {
  if (world == nullptr || database == nullptr || unit == nullptr || out == nullptr || maxOut <= 0) {
    return 0;
  }
  std::int32_t res[kMaxActiveRates];
  float rts[kMaxActiveRates];
  std::int32_t n = 0;
  std::int32_t target = -1;
  const std::int32_t cap = maxOut < kMaxActiveRates ? maxOut : kMaxActiveRates;
  if (uhc::GatherBothRates(world, unit, res, rts, cap, &n, &target) && n > 0) {
    const std::int32_t maxRes = Field<std::int32_t>(database, 0x80);
    std::int32_t written = 0;
    for (std::int32_t i = 0; i < n; ++i) {
      if (res[i] >= 0 && res[i] < maxRes && rts[i] > 0.0f) {
        out[written++] = Rate{res[i], rts[i], target};
      }
    }
    if (written > 0) {
      return written;
    }
  }
  Rate single{};
  if (CurrentRate(world, database, unit, &single)) {
    out[0] = single;
    return 1;
  }
  return 0;
}

// What a unit counts for in a row: built, the proto flag, and the marker when one was given.
bool ShowsRow(const char* unit) {
  const char* proto = Field<const char*>(unit, 0x5C);
  return proto != nullptr && kIsBuilt(unit) && kProtoFlag(proto, kShowAutoGatherRate) &&
         (!g_useMarker || (g_markerType >= 0 && kProtoIsType(proto, g_markerType)));
}

// The sum of the selected units' rates per resource; false if none of them is gathering.
bool GroupRates(const char* world, const char* database, const char* selection, float* rates) {
  const std::int32_t count = Field<std::int32_t>(selection, 0x14);
  const auto* ids = Field<const std::int32_t*>(selection, 0x10);
  const std::int32_t resources = Field<std::int32_t>(database, 0x80);
  bool any = false;
  for (std::int32_t i = 0; ids != nullptr && i < count; ++i) {
    const char* unit = UnitById(world, ids[i]);
    if (unit == nullptr || !ShowsRow(unit)) {
      continue;
    }
    Rate list[kMaxActiveRates];
    const std::int32_t n = CurrentRates(world, database, unit, list, kMaxActiveRates);
    for (std::int32_t k = 0; k < n; ++k) {
      if (list[k].resource < resources && list[k].resource < kMaxResources) {
        rates[list[k].resource] += list[k].perSecond;
        any = true;
      }
    }
  }
  return any;
}

// The resource's display name (string table), copied; "?" if it has none.
std::wstring ResourceName(const char* database, std::int32_t resource) {
  const std::int32_t stringId = kResourceNameId(database, resource);
  if (stringId < 0) {
    return L"?";
  }
  BString name;
  kBStringFromId(&name, stringId);
  std::wstring copy = name.text == nullptr ? L"?" : name.text;
  kBStringFree(&name);
  return copy;
}

// Logged (unit ID, resource, where) triples, for the world and game time they were logged in.
enum Where : std::uint64_t { kStatPanel = 0, kDataRef = 1 };
std::unordered_set<std::uint64_t> g_logged;
uhc::WorldRef g_logWorld;
std::uint32_t g_logTime = 0;

// With "log": one line the first time a unit's rate for a resource is shown in the stat panel,
// and the first time the data ref returns it. A new world, or the game time going back (another
// game in the same world object), starts again.
void LogShown(const char* world, const char* database, const char* unit, const Rate& rate, Where where) {
  const std::uint32_t now = Field<std::uint32_t>(world, 0x108);
  if (world != g_logWorld || static_cast<std::int32_t>(now - g_logTime) < 0) {
    g_logged.clear();
    g_logWorld = world;
  }
  g_logTime = now;
  const std::int32_t id = Field<std::int32_t>(unit, 0x10);
  const std::uint64_t key = (static_cast<std::uint64_t>(static_cast<std::uint32_t>(id)) << 32) |
                            (static_cast<std::uint64_t>(static_cast<std::uint32_t>(rate.resource)) << 1) | where;
  if (!g_logged.insert(key).second) {
    return;
  }
  const char* player = Field<const char*>(unit, 0x44);
  const char* target = UnitById(world, rate.target);
  uhc::Log(L"showGatherRate: unit %d (%hs) of player %d gathers %ls (resource %d) at %.3f/s from unit %d "
           L"(%hs), shown in the %ls",
           id, ProtoName(unit), player == nullptr ? -1 : Field<std::int32_t>(player, 0x00),
           ResourceName(database, rate.resource).c_str(), rate.resource, static_cast<double>(rate.perSecond),
           rate.target, target == nullptr ? "gone" : ProtoName(target),
           where == kStatPanel ? L"stat panel" : L"data ref currentUnitGatherRateString");
}

// Pending multi-resource stat panel rows for the current fill pass.
Rate g_panelRates[kMaxActiveRates] = {};
std::int32_t g_panelCount = 0;
std::int32_t g_panelNext = 0;
std::int32_t g_panelLastRow = -1;

// Several rates in the minimized panel's one rate row. In a mod's layout (1024 x 768) its value gadget is narrow and cut
// "(icon) 0.15/s" after the icon, while a label with an empty value ran on to the panel's edge: so every rate goes in
// the label, "(icon)0.35 (icon)0.15" with 24-pixel icons, without "/s", and the value stays empty; the row's help text
// gives them in full (FormatRateString).
void SplitRateRow(const char* database, const Rate* list, std::int32_t count, std::wstring* label, std::wstring* value) {
  label->clear();
  value->clear();
  for (std::int32_t i = 0; i < count; ++i) {
    // 0x706EFB returns the narrow text 0x402733 makes of the icon's BString (the stock format prints it with %S).
    const char* icon = reinterpret_cast<const char*>(kResourceIcon(database, list[i].resource));
    const wchar_t* unit = count == 1 ? L"/s" : L"";
    wchar_t text[160];
    const float whole = std::floor(list[i].perSecond);
    if (list[i].perSecond - whole <= kWholeEpsilon) {
      swprintf_s(text, L"<icon=\"(24)(%hs)\">%d%ls", icon, static_cast<int>(whole), unit);
    } else {
      swprintf_s(text, L"<icon=\"(24)(%hs)\">%.2f%ls", icon, static_cast<double>(list[i].perSecond), unit);
    }
    if (!label->empty()) {
      *label += L" ";
    }
    *label += text;
  }
}

std::wstring FormatRateString(const char* database, const Rate* list, std::int32_t count) {
  std::wstring result;
  for (std::int32_t i = 0; i < count; ++i) {
    const std::wstring name = ResourceName(database, list[i].resource);
    wchar_t text[128];
    const float whole = std::floor(list[i].perSecond);
    if (list[i].perSecond - whole <= kWholeEpsilon) {
      swprintf_s(text, L"%ls%ls %d/s", i == 0 ? L"" : L" + ", name.c_str(), static_cast<int>(whole));
    } else {
      swprintf_s(text, L"%ls%ls %.2f/s", i == 0 ? L"" : L" + ", name.c_str(), static_cast<double>(list[i].perSecond));
    }
    result += text;
  }
  return result;
}

}  // namespace

extern "C" {

// From the panel hook at 0x4D7834. True if the stat panel gets a gather row in `row` for `unit`,
// with g_uhcGatherRowRes / g_uhcGatherRowRate set for the row hook. Mirrors the stock AutoGather
// row's gate (0x4D7702..0x4D7809): a free row, one selected unit, byte [selection+21h] clear, a
// built unit and proto flag 9Bh (so <Flag>DoNotShowAutoGatherRate</Flag> hides this row too).
// Called again when the row writer returns to 0x4D7834 so multi-resource gatherers get one row
// per resource (guarded by row > g_panelLastRow).
bool __stdcall UhcGatherPanelRow(const char* unit, const char* selection, std::int32_t row) {
  if (g_uhcGatherRowPending != 0) {
    if (g_panelNext < g_panelCount && row > g_panelLastRow && row < kStatPanelRows) {
      const Rate& next = g_panelRates[g_panelNext++];
      g_panelLastRow = row;
      g_uhcGatherRowRes = next.resource;
      g_uhcGatherRowRate = next.perSecond;
      if (g_log) {
        LogShown(World(), Database(), unit, next, kStatPanel);
      }
      return true;
    }
    g_panelCount = 0;
    g_panelNext = 0;
    g_panelLastRow = -1;
    return false;
  }
  if (unit == nullptr || selection == nullptr || row < 0 || row >= kStatPanelRows ||
      Field<std::int32_t>(selection, 0x14) != 1 || Field<std::uint8_t>(selection, 0x21) != 0 || !ShowsRow(unit)) {
    return false;
  }
  const char* world = World();
  const char* database = Database();
  g_panelCount = CurrentRates(world, database, unit, g_panelRates, kMaxActiveRates);
  if (g_panelCount <= 0) {
    return false;
  }
  g_panelNext = 1;
  g_panelLastRow = row;
  g_uhcGatherRowRes = g_panelRates[0].resource;
  g_uhcGatherRowRate = g_panelRates[0].perSecond;
  if (g_log) {
    LogShown(world, database, unit, g_panelRates[0], kStatPanel);
  }
  return true;
}

// The minimized interface's row for a group: one resource as the single unit's row, several as icon
// and number each, as they would not fit with their names.
bool __stdcall UhcGatherGroupPanel(const char* panel, const char* selection) {
  const char* world = World();
  const char* database = Database();
  float rates[kMaxResources] = {};
  if (world == nullptr || database == nullptr || !GroupRates(world, database, selection, rates)) {
    return false;
  }
  std::int32_t shown = 0;
  std::int32_t last = -1;
  for (std::int32_t r = 0; r < kMaxResources; ++r) {
    if (rates[r] > 0.0f) {
      ++shown;
      last = r;
    }
  }
  wchar_t number[32];
  if (shown == 1) {
    BString name{nullptr};
    const std::int32_t stringId = kResourceNameId(database, last);
    if (stringId >= 0) {
      kBStringFromId(&name, stringId);
    }
    BString label{nullptr};
    kBStringFormat(&label, kRateLabelFormat, name.text == nullptr ? L"?" : name.text, kResourceIcon(database, last));
    swprintf_s(number, L"%.2f/s", static_cast<double>(rates[last]));
    const bool written = uhc::SetUnitPanelRow(panel, label.text == nullptr ? L"" : label.text, number);
    kBStringFree(&label);
    kBStringFree(&name);
    return written;
  }
  Rate list[kMaxResources];
  std::int32_t count = 0;
  for (std::int32_t r = 0; r < kMaxResources; ++r) {
    if (rates[r] > 0.0f) {
      list[count++] = Rate{r, rates[r], -1};
    }
  }
  std::wstring label;
  std::wstring value;
  SplitRateRow(database, list, count, &label, &value);
  if (!uhc::SetUnitPanelRow(panel, label.c_str(), value.c_str())) {
    return false;
  }
  uhc::SetUnitPanelRowTip(panel, FormatRateString(database, list, count).c_str());
  return true;
}

// The minimized interface's row (unitpanel.cpp). Same gate as the stat panel row.
bool __stdcall UhcGatherUnitPanel(const char* panel, const char* unit) {
  if (!ShowsRow(unit)) {
    return false;
  }
  const char* world = World();
  const char* database = Database();
  Rate list[kMaxActiveRates];
  const std::int32_t count = CurrentRates(world, database, unit, list, kMaxActiveRates);
  if (count <= 0) {
    return false;
  }
  if (count == 1) {
    const Rate& rate = list[0];
    BString name{nullptr};
    const std::int32_t stringId = kResourceNameId(database, rate.resource);
    if (stringId >= 0) {
      kBStringFromId(&name, stringId);
    }
    BString labelText{nullptr};
    kBStringFormat(&labelText, kRateLabelFormat, name.text == nullptr ? L"?" : name.text,
                   kResourceIcon(database, rate.resource));
    wchar_t text[32];
    const float whole = std::floor(rate.perSecond);
    if (rate.perSecond - whole <= kWholeEpsilon) {
      swprintf_s(text, L"%d/s", static_cast<int>(whole));
    } else {
      swprintf_s(text, L"%.2f/s", static_cast<double>(rate.perSecond));
    }
    const bool written = uhc::SetUnitPanelRow(panel, labelText.text == nullptr ? L"" : labelText.text, text);
    kBStringFree(&labelText);
    kBStringFree(&name);
    if (written && g_log) {
      LogShown(world, database, unit, rate, kStatPanel);
    }
    return written;
  }
  std::wstring label;
  std::wstring value;
  SplitRateRow(database, list, count, &label, &value);
  const bool written = uhc::SetUnitPanelRow(panel, label.c_str(), value.c_str());
  if (written) {
    uhc::SetUnitPanelRowTip(panel, FormatRateString(database, list, count).c_str());
  }
  if (written && g_log) {
    for (std::int32_t i = 0; i < count; ++i) {
      LogShown(world, database, unit, list[i], kStatPanel);
    }
  }
  return written;
}

// The provider of currentUnitGatherRateString (id 68h, registered as a string), bool(Value*),
// ret 4. Reads the current unit as the stock providers do (FUN_006F49B1). Gathering:
// "<resource> 0.67/s" ("8/s" for a whole number, as the panel row). Not gathering: an empty
// string. Fails, as the stub did, for any other value type (the evaluators pass the ref's
// registered type, so none reaches it). An argument ({...(x)}, in [0C6DF7Ch]) is ignored: it is
// not known whether that global is 0 for a ref written without one.
bool __stdcall UhcGatherRateRef(DataRefValue* value) {
  if (value == nullptr || value->type != kStringValue) {
    return false;
  }
  const char* world = World();
  const char* database = Database();
  const char* ui = *reinterpret_cast<const char* const*>(kUiGlobal);
  const char* view = ui == nullptr ? nullptr : Field<const char*>(ui, 0x920);
  if (world == nullptr || database == nullptr || view == nullptr) {
    return false;
  }
  const char* unit = UnitById(world, Field<std::int32_t>(view, 0x13C));
  Rate list[kMaxActiveRates];
  const std::int32_t count = CurrentRates(world, database, unit, list, kMaxActiveRates);
  if (count <= 0) {
    return true;  // the value stays the empty string the evaluator made
  }
  std::wstring formatted = FormatRateString(database, list, count);
  const BString source{const_cast<wchar_t*>(formatted.c_str())};
  kBStringAssign(&value->text, &source, -1, -1);
  if (g_log) {
    for (std::int32_t i = 0; i < count; ++i) {
      LogShown(world, database, unit, list[i], kDataRef);
    }
  }
  return true;
}

}  // extern "C"

namespace {
bool g_unitInfoOn = false;  // the key applied: unitinfo.h answers
}  // namespace

namespace uhc {

Outcome ApplyShowGatherRate(const Config& config) {
  const Config::Args* args = config.First("showGatherRate");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  bool log = false;
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      log = true;
    } else if (!g_useMarker) {
      g_markerName = arg;
      g_useMarker = true;
    } else {
      Log(L"showGatherRate: unexpected argument %hs (expected: [UnitType] [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  g_log = log;

  if (!VerifyAll("showGatherRate",
                 {&sites::kGatherTickHead, &sites::kGatherTickPushEbp, &sites::kGatherTickPushEbx,
                  &sites::kGatherTickGatherer, &sites::kGatherTickRate, &sites::kGatherTickPlayerRate,
                  &sites::kGatherTickPlayerBlock, &sites::kGatherTickAddResource, &sites::kStatPanelAutoGatherGate,
                  &sites::kStatPanelAfterAutoGather, &sites::kStatPanelRowWriter, &sites::kStatPanelAgLoop,
                  &sites::kStatPanelRowFormat, &sites::kGatherRateStringRef, &sites::kDataRefStub,
                  &sites::kDataRefStringEval, &sites::kCurrentUnitRef, &sites::kProtoFlag, &sites::kIsAbstractIndex,
                  &sites::kResourceNameId, &sites::kBStringFromId, &sites::kBStringAssign, &sites::kBStringFree,
                  &sites::kIsBuilt, &sites::kIsA, &sites::kBStringFormat, &sites::kResourceIconText})) {
    return Outcome::kFailed;
  }
  if (g_useMarker && !RequestAbstractUnitType(g_markerName.c_str(), &g_markerType)) {
    return Outcome::kFailed;
  }
  // The row hook first and the panel hook last: only the panel hook sets g_uhcGatherRowPending,
  // so a failure part-way leaves hooks that all take the stock path.
  const std::uint32_t provider = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&UhcGatherRateRefHook));
  if (!WriteJmp(sites::kStatPanelAgLoop.va, reinterpret_cast<const void*>(&UhcGatherRowValueHook), 6) ||
      !WriteJmp(sites::kGatherTickRate.va + 0x1A, reinterpret_cast<const void*>(&UhcGatherRecordHook), 8) ||
      !WriteDword(sites::kGatherRateStringRef.va + 4, provider) ||
      !WriteJmp(sites::kStatPanelAfterAutoGather.va, reinterpret_cast<const void*>(&UhcGatherPanelHook), 7) ||
      !AddUnitPanelRow(&UhcGatherUnitPanel)) {
    return Outcome::kFailed;
  }
  SetUnitPanelGroupRow(&UhcGatherGroupPanel);
  if (g_useMarker) {
    Log(L"showGatherRate: the stat panel shows the gather rate per second of a selected unit of unittype %hs, "
        L"and {currentUnitGatherRateString} returns it for any unit%ls (UI only)",
        g_markerName.c_str(), log ? L", each unit's first rate per resource logged" : L"");
  } else {
    Log(L"showGatherRate: the stat panel shows the gather rate per second of a selected gathering unit, and "
        L"{currentUnitGatherRateString} returns it%ls (UI only)",
        log ? L", each unit's first rate per resource logged" : L"");
  }
  g_unitInfoOn = true;
  return Outcome::kApplied;
}

}  // namespace uhc

namespace uhc::unitinfo {

bool GatherRate(const char* unit, std::wstring* out) {
  if (!g_unitInfoOn) {
    return false;
  }
  Rate list[kMaxActiveRates];
  const std::int32_t count = CurrentRates(World(), Database(), unit, list, kMaxActiveRates);
  if (count <= 0) {
    return false;
  }
  *out = FormatRateString(Database(), list, count);
  return true;
}

}  // namespace uhc::unitinfo
