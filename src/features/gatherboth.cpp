// gatherBoth [UnitType] [log]: units marked with the unit type (default AbstractGatherBoth) let
// gatherers collect every resource held in their inventory at the same time (finite or
// UnlimitedSupply, stockpile gatherers and own-inventory herdables).
//
// Stock: a unit's inventory already stores one entry per resource (<InitialResource resourcetype="X">),
// but the gather tick FUN_004ECD87 collects only one resource ([action+70h] or the forced type
// [inv+10h]), and both panels show only the largest held resource (0x4DBEC1).
//
// With the key:
// - At 0x4ECE9A in FUN_004ECD87 (hooks/gatherboth_hooks.asm), marked targets are handled here:
//   - The rate is split: each active resource gets its own rate divided by the number of active
//     resources, so the total is their mean and never exceeds the largest single-resource rate.
//   - A resource's own rate is the gatherer's <Rate resource="X" type="T"> line for the target when
//     the action has such lines (each with its own WorkRateSpecific tech modifiers, as on a rice
//     paddy; a resource without a line is not gathered), else its ordinary <Rate type="T"> line.
//     An action with both kinds for the target (the line of its tactics counts) gathers by the
//     resource lines, and each follows the techs of the plain one: a WorkRate effect changes the
//     first line of the type (0x49EBB3, 0x5FA2FC), which is then the plain one.
//     When one runs out, the remaining one gets its whole rate.
//   - Own-inventory gatherers (herdables, proto-action flag 4) gather into their own inventory only
//     the resources they have a rate and remaining CarryCapacity for, and walk away once all of
//     them are full; so food and coin herdables can fatten simultaneously at one pen without a
//     tactic switch.
//   - When one inventory on a finite target runs out, [action+70h] switches to a remaining active
//     resource so gatherers stay instead of walking away.
//   - Stock modifiers (GatherRate modifier record, [world+318h], Gathering dance, player handicap,
//     resourceGatherAuras per resource, linkedResource via 0x49A5E6, incomeRates via CountIncome,
//     herdWalkAwayFix via 0x6A8C9C) all apply per resource.
// - At 0x69AE0F (stat panel) and through AddUnitPanelRow (minimized panel), extra held resources
//   are shown as additional rows; showGatherRate queries GatherBothRates to display every active
//   resource's rate.
// - At 0x4EDF59 (next-target search FUN_004DC1B0), marked candidates that hold the wanted resource
//   are accepted even when another resource in their inventory is larger.
//
// Deterministic simulation code: reads only simulation state (no local player, no real clock).
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <string>

#include "../features.h"
#include "../generated/sites.h"
#include "../income.h"
#include "../log.h"
#include "../patch.h"
#include "../unitinfo.h"
#include "../unitpanel.h"
#include "../unittypes.h"

extern "C" {
void UhcGatherBothTickHook();
void UhcGatherBothStatRowHook();
void UhcGatherBothNextTargetCall();
}

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // +13Ch world, +140h database
constexpr std::int32_t kMaxResources = 16;
constexpr std::int32_t kMaxRecorded = 8;
constexpr std::size_t kRecordCount = 0x4000;
constexpr std::int32_t kStatPanelRows = 9;
constexpr std::uint8_t kGatheringState = 5;
constexpr std::uint32_t kTreeGatherVtable = 0x00B979D8;
constexpr std::int32_t kProtoFlagCap = 0x0F;
constexpr std::int32_t kProtoFlagUnlimited = 0x24;
constexpr std::int32_t kAbstractShrine = 0x58;
constexpr std::int32_t kAbstractHerdMagnet = 0x5B;
constexpr std::int32_t kInfiniteStringId = 0x2DCF;
constexpr float kMinAmount = 1.0e-6f;
constexpr float kMinFreshMs = 2500.0f;
constexpr float kMaxFreshMs = 60000.0f;
constexpr int kMaxLogLines = 200;

constexpr std::uint32_t kLabelStyle = 0x00D6F5D0;
constexpr std::uint32_t kValueStyle = 0x00C6657C;
const wchar_t* const kRateLabelFormat = reinterpret_cast<const wchar_t*>(0x00C36580);

struct BString {
  wchar_t* text;
};

struct RateEntry {
  std::int32_t typeId;
  float rate;
  std::int32_t resourceId;
};

struct GatherBothRecord {
  std::int32_t unit;
  const char* action;
  std::int32_t target;
  std::int32_t count;
  std::int32_t resources[kMaxRecorded];
  float rates[kMaxRecorded];
  float elapsed;
  std::uint32_t time;
};

using ProtoIsTypeFn = bool(__thiscall*)(const char* proto, std::int32_t typeId);
using ProtoFlagFn = bool(__thiscall*)(const char* proto, std::int32_t bit);
using IsAbstractIndexFn = bool(__thiscall*)(const char* proto, std::int32_t index);
using MainResourceFn = std::int32_t(__thiscall*)(const char* unit);
using ListGetFn = float(__thiscall*)(const char* list, std::int32_t resource);
using InventoryAddFn = bool(__thiscall*)(char* inv, std::int32_t resource, float delta);
using InventoryZeroFn = void(__thiscall*)(char* inv, std::int32_t resource, std::int32_t, std::int32_t);
using CheckStateFn = void(__thiscall*)(char* unit);
using RateLookupFn = float(__thiscall*)(const char* protoAction, const char* target);
using RateByResFn = float(__thiscall*)(const char* protoAction, const char* target, std::int32_t resource);
using DanceFactorFn = float(__thiscall*)(const char* player);
using AddPlayerResFn = void(__thiscall*)(char* player, std::int32_t resource, float amount, std::int32_t flag);
using XpNotifyFn = void(__thiscall*)(char* unit, float amount);
using CarryCapFn = float(__thiscall*)(const char* unit, std::int32_t resource);
using HeldAmtFn = float(__thiscall*)(const char* unit, std::int32_t resource);
using HerdRefreshFn = void(__thiscall*)(char* unit, std::int32_t a, std::int32_t b);
using FleeFn = bool(__thiscall*)(char* mgr, std::int32_t target, float distance, std::int32_t flag);
using SetStateFn = void(__thiscall*)(char* action, std::int32_t state);
using UnitByIdFn = const char*(__thiscall*)(const char* world, std::int32_t id);

using GadgetRefFn = std::int32_t*(__thiscall*)(std::int32_t* ref, std::int32_t handle);
using GadgetReleaseFn = std::int32_t(__cdecl*)(std::int32_t handle);
using GadgetStyleFn = void(__thiscall*)(void* gadget, std::uint32_t style);
using GadgetTextFn = void(__thiscall*)(void* gadget, const BString* text);
using GadgetUpdateFn = void(__thiscall*)(void* gadget);
using BStringFromWideFn = BString*(__thiscall*)(BString* self, const wchar_t* text);
using BStringFromIdFn = BString*(__thiscall*)(BString* self, std::int32_t id);
using BStringSetFn = void(__thiscall*)(BString* self, const BString* source);
using BStringFreeFn = void(__thiscall*)(BString* self);
using BStringFormatFn = void(__cdecl*)(BString* out, const wchar_t* format, ...);
using ResourceNameIdFn = std::int32_t(__thiscall*)(const char* database, std::int32_t resource);
using ResourceIconFn = const char*(__thiscall*)(const char* database, std::int32_t resource);

const auto kProtoIsType = reinterpret_cast<ProtoIsTypeFn>(0x0044D7FA);
const auto kProtoFlag = reinterpret_cast<ProtoFlagFn>(0x0045EE02);
const auto kIsAbstractIndex = reinterpret_cast<IsAbstractIndexFn>(0x0044CAC4);
const auto kMainResource = reinterpret_cast<MainResourceFn>(0x004DBEC1);
const auto kListGet = reinterpret_cast<ListGetFn>(0x0044EFFF);
const auto kInventoryAdd = reinterpret_cast<InventoryAddFn>(0x0049A5E6);
const auto kInventoryZero = reinterpret_cast<InventoryZeroFn>(0x00514AA1);
const auto kCheckState = reinterpret_cast<CheckStateFn>(0x00482152);
const auto kRateLookup = reinterpret_cast<RateLookupFn>(0x00487C45);
const auto kRateByRes = reinterpret_cast<RateByResFn>(0x008EF4E9);
const auto kDanceFactor = reinterpret_cast<DanceFactorFn>(0x004ECD39);
const auto kAddPlayerRes = reinterpret_cast<AddPlayerResFn>(0x0049A98A);
const auto kXpNotify = reinterpret_cast<XpNotifyFn>(0x009C02C0);
const auto kCarryCap = reinterpret_cast<CarryCapFn>(0x00494503);
const auto kHeldAmt = reinterpret_cast<HeldAmtFn>(0x004E5979);
const auto kHerdRefresh = reinterpret_cast<HerdRefreshFn>(0x00487A21);
const auto kUnitById = reinterpret_cast<UnitByIdFn>(0x0044CC6D);

const auto kGadgetRef = reinterpret_cast<GadgetRefFn>(0x004C519C);
const auto kGadgetRelease = reinterpret_cast<GadgetReleaseFn>(0x0040431B);
const auto kBStringFromWide = reinterpret_cast<BStringFromWideFn>(0x00401A12);
const auto kBStringFromId = reinterpret_cast<BStringFromIdFn>(0x0058EA52);
const auto kBStringSet = reinterpret_cast<BStringSetFn>(0x0040196F);
const auto kBStringFree = reinterpret_cast<BStringFreeFn>(0x004010CA);
const auto kBStringFormat = reinterpret_cast<BStringFormatFn>(0x00444EFB);
const auto kResourceNameId = reinterpret_cast<ResourceNameIdFn>(0x0060782A);
const auto kResourceIcon = reinterpret_cast<ResourceIconFn>(0x00706EFB);

bool g_applied = false;
bool g_log = false;
int g_logLines = 0;
std::string g_markerName = "AbstractGatherBoth";
std::int32_t g_markerType = -1;
GatherBothRecord g_records[kRecordCount] = {};

template <typename T>
T Field(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

template <typename Fn>
Fn VirtualAt(const void* object, std::uint32_t offset) {
  return *reinterpret_cast<const Fn*>(*reinterpret_cast<const char* const*>(object) + offset);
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

bool IsMarkedProto(const char* proto) {
  return g_markerType >= 0 && proto != nullptr && kProtoIsType(proto, g_markerType);
}

bool IsMarkedUnit(const char* unit) {
  return unit != nullptr && IsMarkedProto(Field<const char*>(unit, 0x5C));
}

bool ProtoActionFlag(const char* protoAction, std::uint32_t bit) {
  if (protoAction == nullptr || bit >= Field<std::uint32_t>(protoAction, 0x68)) {
    return false;
  }
  const auto* bits = Field<const std::uint8_t*>(protoAction, 0x64);
  return bits != nullptr && (bits[bit >> 3] & (1u << (bit & 7))) != 0;
}

const char* FindBaseProtoAction(const char* db, const char* gatherer, const char* protoAction) {
  const char* gathererProto = Field<const char*>(gatherer, 0x5C);
  if (gathererProto == nullptr) {
    return nullptr;
  }
  const std::int32_t baseId = Field<std::int32_t>(gathererProto, 0x08);
  const char* baseProto = nullptr;
  if (db != nullptr && baseId >= 0 && baseId < Field<std::int32_t>(db, 0x58)) {
    baseProto = Field<const char* const*>(db, 0x54)[baseId];
  }
  if (baseProto == nullptr) {
    baseProto = gathererProto;
  }
  const char* actionSet = Field<const char*>(baseProto, 0x44);
  if (actionSet == nullptr) {
    return nullptr;
  }
  const std::int32_t nameId = Field<std::int32_t>(protoAction, 0x04);
  const std::int32_t count = Field<std::int32_t>(actionSet, 0x20);
  const auto* actions = Field<const char* const*>(actionSet, 0x1C);
  for (std::int32_t i = 0; actions != nullptr && i < count; ++i) {
    if (actions[i] != nullptr && Field<std::int32_t>(actions[i], 0x04) == nameId) {
      return actions[i];
    }
  }
  return nullptr;
}

// True when `protoAction` defines any explicit per-resource <Rate resource="X" type="..."> entry
// matching `target` (exact proto ID takes priority over abstract types). When false, the gatherer
// only has an ordinary <Rate type="..."> line (resourceId == -1) and splits its rate evenly across
// active remaining resources.
bool HasExplicitResourceRate(const char* protoAction, const char* target) {
  if (protoAction == nullptr || target == nullptr) {
    return false;
  }
  const char* targetProto = Field<const char*>(target, 0x5C);
  if (targetProto == nullptr) {
    return false;
  }
  const std::int32_t targetBaseId = Field<std::int32_t>(targetProto, 0x08);
  const auto* entries = Field<const RateEntry*>(protoAction, 0x0C);
  const std::int32_t count = Field<std::int32_t>(protoAction, 0x10);
  bool hasExactGeneric = false;
  for (std::int32_t i = 0; entries != nullptr && i < count; ++i) {
    if (entries[i].typeId == targetBaseId) {
      if (entries[i].resourceId >= 0) {
        return true;
      }
      hasExactGeneric = true;
    }
  }
  if (hasExactGeneric) {
    return false;
  }
  for (std::int32_t i = 0; entries != nullptr && i < count; ++i) {
    if (entries[i].resourceId >= 0 && kProtoIsType(targetProto, entries[i].typeId)) {
      return true;
    }
  }
  return false;
}

// The first line of `target`'s own proto ID when it is a plain one (no resource), or null. Only this line can carry a
// WorkRate effect that the resource lines do not have.
const RateEntry* FirstPlainLine(const char* protoAction, const char* target) {
  const char* targetProto = protoAction == nullptr ? nullptr : Field<const char*>(target, 0x5C);
  const auto* entries = targetProto == nullptr ? nullptr : Field<const RateEntry*>(protoAction, 0x0C);
  const std::int32_t count = entries == nullptr ? 0 : Field<std::int32_t>(protoAction, 0x10);
  for (std::int32_t i = 0; i < count; ++i) {
    if (entries[i].typeId == Field<std::int32_t>(targetProto, 0x08)) {
      return entries[i].resourceId < 0 ? &entries[i] : nullptr;
    }
  }
  return nullptr;
}

// What the techs made of the plain line next to the resource lines: its rate now over its rate in the data, else 1.
float PlainTechFactor(const char* protoAction, const char* baseAction, const char* target) {
  const RateEntry* now = FirstPlainLine(protoAction, target);
  const RateEntry* base = FirstPlainLine(baseAction, target);
  return now != nullptr && base != nullptr && base->rate > kMinAmount ? now->rate / base->rate : 1.0f;
}

// Stock efficiency divisor (0x4ED0A6..0x4ED104).
float TakeEfficiency(const char* protoAction, const char* gatherer, const char* invUnit) {
  const float eff = Field<float>(protoAction, 0x50);
  if (!(eff > kMinAmount)) {
    return 0.0f;
  }
  const char* player = Field<const char*>(gatherer, 0x44);
  if (player != nullptr && Field<std::int32_t>(player, 0x24) > 0) {
    const std::int32_t civ = Field<const std::int32_t*>(player, 0x20)[0];
    const std::int32_t civA = *reinterpret_cast<const std::int32_t*>(0x00C6FB48);
    const std::int32_t civB = *reinterpret_cast<const std::int32_t*>(0x00C6FB4C);
    if (civ == civA || civ == civB) {
      const char* invProto = Field<const char*>(invUnit, 0x5C);
      if (invProto == nullptr || !kIsAbstractIndex(invProto, 0x12)) {
        return 1.0f;
      }
    }
  }
  return eff;
}

void HerdFinishFull(char* action, const char* gatherer, const char* target, const char* db) {
  const char* targetProto = Field<const char*>(target, 0x5C);
  const std::int32_t targetBaseId = targetProto != nullptr ? Field<std::int32_t>(targetProto, 0x08) : -1;
  // Mirrors 0x6A8BD0..0x6A8BF0: special proto [db+5FB0h] and AbstractShrine do not end the herdable.
  if (db != nullptr && targetBaseId == Field<std::int32_t>(db, 0x5FB0)) {
    return;
  }
  if (targetProto != nullptr && kIsAbstractIndex(targetProto, kAbstractShrine)) {
    return;
  }
  char* mgr = Field<char*>(gatherer, 0x58);
  const bool walkAway =
      mgr != nullptr && db != nullptr &&
      (targetBaseId == Field<std::int32_t>(db, 0x6030) || targetBaseId == Field<std::int32_t>(db, 0x607C) ||
       (targetProto != nullptr && kIsAbstractIndex(targetProto, kAbstractHerdMagnet)));
  if (walkAway) {
    // Follow whatever call target sits at 0x6A8C9C (stock 0x4E3A37, or herdWalkAwayFix's wrapper).
    const auto rel = *reinterpret_cast<const std::int32_t*>(0x006A8C9C + 1);
    const auto fleeFn = reinterpret_cast<FleeFn>(0x006A8C9C + 5 + rel);
    fleeFn(mgr, Field<std::int32_t>(target, 0x10), 6.0f, 0);
  } else {
    VirtualAt<SetStateFn>(action, 0x34)(action, 0x0A);
  }
}

// [world+6923h]: 1 from the world's constructor (0xA0704E), kept in saved games (0xA0C00D). While it is 1, the inventory
// add 0x49A5E6 asks 0x49A577 for the sum of the unit's other resources and changes nothing when it is above 0: a unit
// holds one kind at a time (the rice paddy's ModifyGather moves its amount between Food and Gold for that reason). The
// gather tick of a gatherBoth target clears it around its own adds and puts it back at once: same thread, simulation
// code only, so every machine does the same.
class OneKindRuleOff {
 public:
  OneKindRuleOff() {
    const char* world = World();
    flag_ = world == nullptr ? nullptr : const_cast<std::uint8_t*>(reinterpret_cast<const std::uint8_t*>(world + 0x6923));
    if (flag_ != nullptr) {
      old_ = *flag_;
      *flag_ = 0;
    }
  }
  ~OneKindRuleOff() {
    if (flag_ != nullptr) {
      *flag_ = old_;
    }
  }
  OneKindRuleOff(const OneKindRuleOff&) = delete;
  OneKindRuleOff& operator=(const OneKindRuleOff&) = delete;

 private:
  std::uint8_t* flag_ = nullptr;
  std::uint8_t old_ = 0;
};

// A unit whose inventory holds more than one resource above 0. Stock cannot take from it while [world+6923h] is set
// (the add above refuses), so the key gathers it as a marked unit: a herdable that fattened on two resources, or data
// that starts a unit with two.
bool HoldsSeveral(const char* inv, const char* db) {
  if (inv == nullptr || db == nullptr) {
    return false;
  }
  const std::int32_t numRes = Field<std::int32_t>(db, 0x80);
  int count = 0;
  for (std::int32_t r = 0; r < numRes && r < kMaxResources; ++r) {
    if (kListGet(inv + 4, r) > kMinAmount && ++count > 1) {
      return true;
    }
  }
  return false;
}

void NewDatabase(char*) {
  std::memset(g_records, 0, sizeof(g_records));
  for (auto& rec : g_records) {
    rec.unit = -1;
  }
  g_logLines = 0;
}

// ---- UI helpers (stat panel and minimized panel) ----

void* ResolveGadget(std::int32_t handle) {
  std::int32_t ref[2] = {0, 0};
  std::int32_t* result = kGadgetRef(ref, handle);
  void* gadget = reinterpret_cast<void*>(static_cast<std::intptr_t>(result[1]));
  if (gadget != nullptr) {
    kGadgetRelease(result[0]);
  }
  return gadget;
}

void WriteGadget(void* gadget, std::uint32_t style, const wchar_t* text) {
  BString value{nullptr};
  kBStringFromWide(&value, text);
  VirtualAt<GadgetStyleFn>(gadget, 0x84)(gadget, style);
  VirtualAt<GadgetTextFn>(gadget, 0x80)(gadget, &value);
  VirtualAt<GadgetUpdateFn>(gadget, 0x54)(gadget);
  kBStringFree(&value);
  BString empty{nullptr};
  kBStringFromWide(&empty, L"");
  kBStringSet(reinterpret_cast<BString*>(static_cast<char*>(gadget) + 0x68), &empty);
  kBStringFree(&empty);
}

std::wstring FormatResourceLabel(const char* db, std::int32_t resource) {
  BString name{nullptr};
  const std::int32_t stringId = kResourceNameId(db, resource);
  if (stringId >= 0) {
    kBStringFromId(&name, stringId);
  }
  BString label{nullptr};
  kBStringFormat(&label, kRateLabelFormat, name.text != nullptr ? name.text : L"?", kResourceIcon(db, resource));
  std::wstring out = label.text != nullptr ? label.text : L"";
  kBStringFree(&label);
  kBStringFree(&name);
  return out;
}

std::wstring FormatResourceValue(const char* unit, std::int32_t resource) {
  const char* proto = Field<const char*>(unit, 0x5C);
  if (proto != nullptr && kProtoFlag(proto, kProtoFlagUnlimited)) {
    BString inf{nullptr};
    kBStringFromId(&inf, kInfiniteStringId);
    std::wstring out = inf.text != nullptr ? inf.text : L"Infinite";
    kBStringFree(&inf);
    return out;
  }
  const int held = static_cast<int>(std::ceil(kHeldAmt(unit, resource)));
  const int cap = static_cast<int>(std::ceil(kCarryCap(unit, resource)));
  const char* player = Field<const char*>(unit, 0x44);
  const bool showCap = player != nullptr && Field<std::int32_t>(player, 0x00) != 0 && cap > 0;
  wchar_t text[48];
  if (showCap) {
    swprintf_s(text, L"%d/%d", held, cap);
  } else {
    swprintf_s(text, L"%d", held);
  }
  return text;
}

int CountHeldResources(const char* unit, const char* db) {
  if (unit == nullptr || db == nullptr) {
    return 0;
  }
  const char* sub = Field<const char*>(unit, 0xB4);
  const char* inv = sub == nullptr ? nullptr : Field<const char*>(sub, 0x94);
  if (inv == nullptr) {
    return 0;
  }
  const std::int32_t numRes = Field<std::int32_t>(db, 0x80);
  int count = 0;
  for (std::int32_t r = 0; r < numRes && r < kMaxResources; ++r) {
    if (kListGet(inv + 4, r) > kMinAmount) {
      ++count;
    }
  }
  return count;
}

// Minimized UI extra resource row via AddUnitPanelRow (0x699456): shows the extra resource(s)
// beyond the main resource that stock wrote into unitResourceLabel/Value.
std::wstring g_panelLabel;  // the last one it wrote, for IsGatherBothRow

bool __stdcall GatherBothUnitPanelRow(const char* panel, const char* unit) {
  const char* db = Database();
  if (panel == nullptr || unit == nullptr || db == nullptr) {
    return false;
  }
  const char* sub = Field<const char*>(unit, 0xB4);
  const char* inv = sub == nullptr ? nullptr : Field<const char*>(sub, 0x94);
  if (inv == nullptr) {
    return false;
  }
  const std::int32_t mainRes = kMainResource(unit);
  if (mainRes < 0) {
    return false;
  }
  const std::int32_t numRes = Field<std::int32_t>(db, 0x80);
  std::int32_t extras[kMaxResources];
  int extraCount = 0;
  for (std::int32_t r = 0; r < numRes && r < kMaxResources; ++r) {
    if (r != mainRes && kListGet(inv + 4, r) > kMinAmount) {
      extras[extraCount++] = r;
    }
  }
  if (extraCount == 0) {
    return false;
  }
  if (extraCount == 1) {
    const std::wstring label = FormatResourceLabel(db, extras[0]);
    const std::wstring value = FormatResourceValue(unit, extras[0]);
    g_panelLabel = label;
    return uhc::SetUnitPanelRow(panel, label.c_str(), value.c_str());
  }
  // Three or more held resources: "(icon) held/cap" each, all in the label gadget (the value gadget is narrow and cuts;
  // a label with an empty value runs on to the panel's edge), the help text repeating them.
  std::wstring label;
  std::wstring value;
  for (int i = 0; i < extraCount; ++i) {
    wchar_t icon[160];
    swprintf_s(icon, L"<icon=\"(32)(%hs)\"> ", kResourceIcon(db, extras[i]));
    if (!label.empty()) {
      label += L"  ";
    }
    label += icon + FormatResourceValue(unit, extras[i]);
  }
  g_panelLabel = label;
  if (!uhc::SetUnitPanelRow(panel, label.c_str(), value.c_str())) {
    return false;
  }
  uhc::SetUnitPanelRowTip(panel, label.c_str());
  return true;
}

}  // namespace

extern "C" {

// From UhcGatherBothTickHook at 0x4ECE9A. Returns 1 when `invUnit` or `target` is marked and this
// function handled the entire tick; returns 0 to let the stock gather tick run unchanged.
std::uint8_t __stdcall UhcGatherBothTick(char* action, char* target, char* invUnit, char* inv, float elapsed) {
  if (!IsMarkedUnit(invUnit) && !IsMarkedUnit(target) && !HoldsSeveral(inv, Database())) {
    return 0;
  }
  const OneKindRuleOff oneKindOff;
  const char* world = World();
  const char* db = Database();
  char* gatherer = Field<char*>(action, 0x10);
  char* player = gatherer == nullptr ? nullptr : Field<char*>(gatherer, 0x44);
  const char* protoAction = Field<const char*>(action, 0x04);
  if (world == nullptr || db == nullptr || gatherer == nullptr || player == nullptr || protoAction == nullptr) {
    return 1;
  }

  const std::int32_t numRes = Field<std::int32_t>(db, 0x80);
  const std::int32_t limit = numRes < kMaxResources ? numRes : kMaxResources;
  const char* gathererProto = Field<const char*>(gatherer, 0x5C);
  const char* targetProto = Field<const char*>(target, 0x5C);
  const char* invProto = Field<const char*>(invUnit, 0x5C);
  const char* baseAction = FindBaseProtoAction(db, gatherer, protoAction);

  const bool explicitMode = HasExplicitResourceRate(protoAction, target);
  const float techFactor = explicitMode ? PlainTechFactor(protoAction, baseAction, target) : 1.0f;
  const float genericCur = explicitMode ? 0.0f : kRateLookup(protoAction, target);
  const float genericBase = explicitMode ? 0.0f : (baseAction != nullptr ? kRateLookup(baseAction, target) : genericCur);

  const bool ownInventory = ProtoActionFlag(protoAction, 4);
  const bool gathererHasCap = gathererProto != nullptr && kProtoFlag(gathererProto, kProtoFlagCap);
  const bool unlimited = invProto != nullptr && kProtoFlag(invProto, kProtoFlagUnlimited);

  float held[kMaxResources] = {};
  float curRates[kMaxResources] = {};
  float baseRates[kMaxResources] = {};
  bool active[kMaxResources] = {};
  int activeCount = 0;
  int firstActive = -1;
  bool targetHasAnyForGatherer = false;
  bool herdHasRoom = false;

  for (std::int32_t r = 0; r < limit; ++r) {
    held[r] = kListGet(inv + 4, r);
    if (held[r] <= kMinAmount) {
      continue;
    }
    const float cr = explicitMode ? kRateByRes(protoAction, target, r) * techFactor : genericCur;
    const float br = explicitMode ? (baseAction != nullptr ? kRateByRes(baseAction, target, r) : cr) : genericBase;
    if (cr <= kMinAmount && br <= kMinAmount) {
      continue;
    }
    targetHasAnyForGatherer = true;
    if (ownInventory && gathererHasCap) {
      const float cap = kCarryCap(gatherer, r);
      if (cap <= kMinAmount) {
        continue;
      }
      if (kHeldAmt(gatherer, r) >= cap - kMinAmount) {
        continue;
      }
      herdHasRoom = true;
    }
    active[r] = true;
    curRates[r] = cr;
    baseRates[r] = br;
    if (firstActive < 0) {
      firstActive = r;
    }
    ++activeCount;
  }

  if (activeCount == 0) {
    if (ownInventory && targetHasAnyForGatherer && !herdHasRoom) {
      HerdFinishFull(action, gatherer, target, db);
    } else {
      VirtualAt<SetStateFn>(action, 0x34)(action, 7);
    }
    return 1;
  }

  // Keep [action+70h] on an active resource so gatherers stay when one inventory runs out.
  const std::int32_t tracked = Field<std::int32_t>(action, 0x70);
  if (tracked < 0 || tracked >= limit || !active[tracked]) {
    *reinterpret_cast<std::int32_t*>(action + 0x70) = firstActive;
  }

  float modGatherRate = 1.0f;
  const char* gathererSub = Field<const char*>(gatherer, 0xB4);
  const char* modRec = gathererSub == nullptr ? nullptr : Field<const char*>(gathererSub, 0xC8);
  if (modRec != nullptr) {
    const float v = Field<float>(modRec, 0x24);
    if (v >= *reinterpret_cast<const float*>(0x00B9FB64)) {
      modGatherRate = v;
    }
  }
  const float worldGatherMult = Field<float>(world, 0x318);
  const float danceFactor = kDanceFactor(player);
  const float handicap = Field<float>(player, 0x37C);
  const bool isShrine = targetProto != nullptr && kIsAbstractIndex(targetProto, kAbstractShrine);
  const bool playerBlocked = Field<std::int32_t>(player, 0x338) != 0;
  const bool gathererBuilt = Field<std::uint8_t>(gatherer, 0x88) >= 8;
  const float eff = TakeEfficiency(protoAction, gatherer, invUnit);
  // The split: each active resource gets its own rate (its <Rate resource=...> line, else the plain line) divided by
  // the number of active resources, so the total is their mean and never above the largest single-resource rate.
  const float div = static_cast<float>(activeCount);
  char* gathererInv = gathererSub == nullptr ? nullptr : Field<char*>(gathererSub, 0x94);

  std::int32_t recRes[kMaxRecorded] = {};
  float recRates[kMaxRecorded] = {};
  std::int32_t recCount = 0;
  bool anyExhausted = false;

  for (std::int32_t r = 0; r < limit; ++r) {
    if (!active[r]) {
      continue;
    }
    const float cr = curRates[r] / div;
    const float br = baseRates[r] / div;
    const float aura = uhc::GatherAuraFactorFor(gatherer, targetProto, r);
    const float rate = ((cr - br) + modGatherRate * br) * worldGatherMult * danceFactor * aura;
    if (rate <= kMinAmount) {
      continue;
    }
    if (recCount < kMaxRecorded) {
      recRes[recCount] = r;
      recRates[recCount] = rate * handicap;
      ++recCount;
    }
    float amount = rate * elapsed;
    if (amount >= held[r]) {
      amount = held[r];
      anyExhausted = true;
    }
    if (!unlimited) {
      if (eff > kMinAmount) {
        kInventoryAdd(inv, r, -(amount / eff));
      } else {
        kInventoryZero(inv, r, 0, 0);
      }
      kCheckState(invUnit);
    }
    float paid = amount * handicap;
    if (isShrine) {
      paid = 0.0f;
    }
    if (ownInventory) {
      const int before = static_cast<int>(kHeldAmt(gatherer, r));
      if (gathererBuilt && gathererInv != nullptr && paid > 0.0f) {
        kInventoryAdd(gathererInv, r, paid);
      }
      const int after = static_cast<int>(kHeldAmt(gatherer, r));
      if (paid >= *reinterpret_cast<const float*>(0x00C371AC) || (after & 0x1F) < (before & 0x1F)) {
        kHerdRefresh(gatherer, 0, 1);
      }
    } else {
      if (!playerBlocked && gathererBuilt && paid > 0.0f) {
        kAddPlayerRes(player, r, paid, 0);
        uhc::CountIncome(player, r, paid);
        if (r == 5) {
          kXpNotify(invUnit, paid);
        }
      }
    }
  }

  // Record active rates for showGatherRate / {currentUnitGatherRateString} / minUIStats.
  const std::int32_t gathererId = Field<std::int32_t>(gatherer, 0x10);
  if (gathererId >= 0 && recCount > 0) {
    GatherBothRecord& rec = g_records[static_cast<std::size_t>(gathererId) & (kRecordCount - 1)];
    rec.action = action;
    rec.target = Field<std::int32_t>(action, 0x14);
    rec.count = recCount;
    for (std::int32_t i = 0; i < recCount; ++i) {
      rec.resources[i] = recRes[i];
      rec.rates[i] = recRates[i];
    }
    rec.elapsed = elapsed;
    rec.time = Field<std::uint32_t>(world, 0x108);
    rec.unit = gathererId;
  }

  if (g_log && g_logLines < kMaxLogLines && recCount > 0) {
    ++g_logLines;
    wchar_t summary[160] = {};
    for (std::int32_t i = 0; i < recCount; ++i) {
      wchar_t part[40];
      swprintf_s(part, L"%lsr%d=%.3f/s", i == 0 ? L"" : L" + ", recRes[i], static_cast<double>(recRates[i]));
      wcscat_s(summary, part);
    }
    uhc::Log(L"gatherBoth: unit %d (%hs) -> unit %d (%hs) [%ls, %ls]: %ls", gathererId,
             gathererProto ? Field<const char*>(gathererProto, 0x10) : "?", Field<std::int32_t>(target, 0x10),
             targetProto ? Field<const char*>(targetProto, 0x10) : "?", explicitMode ? L"per-res" : L"split",
             ownInventory ? L"herd" : L"stockpile", summary);
  }

  if (ownInventory) {
    // End / walk away only when every resource the herdable can gather from this target is full.
    bool anyRoomLeft = false;
    bool anyTargetLeft = false;
    for (std::int32_t r = 0; r < limit; ++r) {
      if (kListGet(inv + 4, r) <= kMinAmount) {
        continue;
      }
      const float cr = explicitMode ? kRateByRes(protoAction, target, r) : genericCur;
      if (cr <= kMinAmount) {
        continue;
      }
      anyTargetLeft = true;
      if (!gathererHasCap) {
        anyRoomLeft = true;
        break;
      }
      const float cap = kCarryCap(gatherer, r);
      if (cap > kMinAmount && kHeldAmt(gatherer, r) < cap - kMinAmount) {
        anyRoomLeft = true;
        break;
      }
    }
    if (anyTargetLeft && !anyRoomLeft) {
      HerdFinishFull(action, gatherer, target, db);
    }
  } else if (!unlimited && anyExhausted) {
    // Switch [action+70h] to any remaining active resource; mark exhausted only if all are gone.
    std::int32_t remaining = -1;
    for (std::int32_t r = 0; r < limit; ++r) {
      if (kListGet(inv + 4, r) > kMinAmount) {
        const float cr = explicitMode ? kRateByRes(protoAction, target, r) : genericCur;
        if (cr > kMinAmount) {
          remaining = r;
          break;
        }
      }
    }
    if (remaining >= 0) {
      *reinterpret_cast<std::int32_t*>(action + 0x70) = remaining;
    } else {
      char* flags = Field<char*>(invUnit, 0x04);
      if (flags != nullptr) {
        *reinterpret_cast<std::uint8_t*>(flags + 4) |= 0x10;
      }
    }
  }

  return 1;
}

// From UhcGatherBothStatRowHook at 0x69AE0F. Adds one stat row per extra resource held by `unit`.
void __stdcall UhcGatherBothStatRows(const char* panel, const char* unit, std::int32_t* rowPtr) {
  const char* db = Database();
  if (panel == nullptr || unit == nullptr || rowPtr == nullptr || db == nullptr) {
    return;
  }
  const char* sub = Field<const char*>(unit, 0xB4);
  const char* inv = sub == nullptr ? nullptr : Field<const char*>(sub, 0x94);
  if (inv == nullptr) {
    return;
  }
  const std::int32_t mainRes = kMainResource(unit);
  if (mainRes < 0) {
    return;
  }
  const std::int32_t numRes = Field<std::int32_t>(db, 0x80);
  const std::int32_t limit = numRes < kMaxResources ? numRes : kMaxResources;
  for (std::int32_t r = 0; r < limit && *rowPtr < kStatPanelRows; ++r) {
    if (r == mainRes || kListGet(inv + 4, r) <= kMinAmount) {
      continue;
    }
    const std::int32_t row = *rowPtr;
    void* labelGadget = ResolveGadget(Field<std::int32_t>(panel, 0x174 + 4u * row));
    void* valueGadget = ResolveGadget(Field<std::int32_t>(panel, 0x198 + 4u * row));
    if (labelGadget == nullptr || valueGadget == nullptr) {
      continue;
    }
    const std::wstring label = FormatResourceLabel(db, r);
    const std::wstring value = FormatResourceValue(unit, r);
    WriteGadget(labelGadget, kLabelStyle, label.c_str());
    WriteGadget(valueGadget, kValueStyle, value.c_str());
    *rowPtr = row + 1;
  }
}

// From UhcGatherBothNextTargetCall at 0x4EDF59. True when `candidate` is marked and holds `wanted`.
std::uint8_t __stdcall UhcGatherBothHasWanted(const char* candidate, std::int32_t wanted) {
  if (wanted < 0 || candidate == nullptr) {
    return 0;
  }
  const char* sub = Field<const char*>(candidate, 0xB4);
  const char* inv = sub == nullptr ? nullptr : Field<const char*>(sub, 0x94);
  if (inv == nullptr || (!IsMarkedUnit(candidate) && !HoldsSeveral(inv, Database()))) {
    return 0;
  }
  return kListGet(inv + 4, wanted) > kMinAmount ? 1 : 0;
}

}  // extern "C"

namespace uhc {

bool GatherBothRates(const char* world, const char* unit, std::int32_t* resources, float* rates, std::int32_t maxCount,
                     std::int32_t* outCount, std::int32_t* outTarget) {
  if (!g_applied || world == nullptr || unit == nullptr || resources == nullptr || rates == nullptr || maxCount <= 0 ||
      outCount == nullptr) {
    return false;
  }
  const std::int32_t id = Field<std::int32_t>(unit, 0x10);
  if (id < 0) {
    return false;
  }
  const GatherBothRecord& rec = g_records[static_cast<std::size_t>(id) & (kRecordCount - 1)];
  const char* mgr = Field<const char*>(unit, 0x58);
  const char* current = mgr == nullptr ? nullptr : Field<const char*>(mgr, 0x24);
  if (rec.unit != id || rec.action == nullptr || rec.count <= 0 || current == nullptr ||
      Field<std::uint8_t>(rec.action, 0x61) != kGatheringState || Field<const char*>(rec.action, 0x10) != unit) {
    return false;
  }
  if (current != rec.action &&
      (Field<std::uint32_t>(current, 0) != kTreeGatherVtable ||
       Field<std::uint8_t>(current, 0x61) != kGatheringState)) {
    return false;
  }
  const std::int32_t age = static_cast<std::int32_t>(Field<std::uint32_t>(world, 0x108) - rec.time);
  float window = rec.elapsed > 0.0f ? 2000.0f * rec.elapsed : 0.0f;
  window = window < kMinFreshMs ? kMinFreshMs : (window > kMaxFreshMs ? kMaxFreshMs : window);
  if (age < 0 || static_cast<float>(age) > window) {
    return false;
  }
  const char* player = Field<const char*>(unit, 0x44);
  if (player != nullptr && Field<std::int32_t>(player, 0x338) != 0) {
    return false;
  }
  const char* target = kUnitById(world, rec.target);
  const char* targetProto = target == nullptr ? nullptr : Field<const char*>(target, 0x5C);
  if (targetProto != nullptr && kIsAbstractIndex(targetProto, kAbstractShrine)) {
    return false;
  }
  const std::int32_t n = rec.count < maxCount ? rec.count : maxCount;
  for (std::int32_t i = 0; i < n; ++i) {
    resources[i] = rec.resources[i];
    rates[i] = rec.rates[i];
  }
  *outCount = n;
  if (outTarget != nullptr) {
    *outTarget = rec.target;
  }
  return true;
}

Outcome ApplyGatherBoth(const Config& config) {
  const Config::Args* args = config.First("gatherBoth");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  bool log = false;
  bool gotMarker = false;
  std::string marker = "AbstractGatherBoth";
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      log = true;
    } else if (!gotMarker) {
      marker = arg;
      gotMarker = true;
    } else {
      Log(L"gatherBoth: unexpected argument %hs (expected: [UnitType] [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }

  if (!VerifyAll("gatherBoth",
                 {&sites::kGatherBothTick, &sites::kGatherBothTickExit, &sites::kGatherBothStatRow,
                  &sites::kGatherBothNextTargetCall, &sites::kGatherBothRateLookup, &sites::kGatherBothRateByRes,
                  &sites::kGatherBothDance, &sites::kGatherBothCarryCap, &sites::kGatherBothHeldAmt,
                  &sites::kGatherBothXpNotify, &sites::kGatherBothHerdRefresh, &sites::kGatherBothHerdFleeCheck,
                  &sites::kMainResource, &sites::kIsA, &sites::kResListGet, &sites::kProtoFlag,
                  &sites::kIsAbstractIndex, &sites::kCheckState, &sites::kUnitById, &sites::kResourceNameId,
                  &sites::kResourceIconText, &sites::kBStringFromId, &sites::kBStringFormat, &sites::kBStringFromWide,
                  &sites::kBStringFree, &sites::kBStringSet, &sites::kGadgetRef, &sites::kGadgetRelease})) {
    return Outcome::kFailed;
  }

  g_markerName = marker;
  g_log = log;
  NewDatabase(nullptr);

  if (!RequestAbstractUnitType(g_markerName.c_str(), &g_markerType) || !OnDatabaseLoad(&NewDatabase) ||
      !WriteJmp(sites::kGatherBothTick.va, reinterpret_cast<const void*>(&UhcGatherBothTickHook), 12) ||
      !WriteJmp(sites::kGatherBothStatRow.va, reinterpret_cast<const void*>(&UhcGatherBothStatRowHook), 9) ||
      !WriteCall(sites::kGatherBothNextTargetCall.va + 2, reinterpret_cast<const void*>(&UhcGatherBothNextTargetCall)) ||
      !AddUnitPanelRow(&GatherBothUnitPanelRow)) {
    return Outcome::kFailed;
  }

  g_applied = true;
  Log(L"gatherBoth: units of unittype %hs let gatherers collect all held resources at once%ls "
      L"(every player needs the same line)",
      g_markerName.c_str(), log ? L", first ticks logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc

namespace uhc::unitinfo {

bool GathersSeveral(const char* unit) {
  const char* db = Database();
  return g_applied && unit != nullptr && db != nullptr && Field<const char*>(unit, 0x5C) != nullptr &&
         CountHeldResources(unit, db) >= 2;
}

bool IsGatherBothRow(const char* unit, const std::wstring& label) {
  return !label.empty() && label == g_panelLabel && GathersSeveral(unit);
}

bool GatherBothInventory(const char* unit, int iconSize, std::wstring* out) {
  const char* db = Database();
  if (!g_applied || unit == nullptr || db == nullptr || out == nullptr) {
    return false;
  }
  const char* proto = Field<const char*>(unit, 0x5C);
  if (proto == nullptr || kProtoFlag(proto, kProtoFlagUnlimited) || CountHeldResources(unit, db) < 2) {
    return false;
  }
  const char* sub = Field<const char*>(unit, 0xB4);
  const char* inv = sub == nullptr ? nullptr : Field<const char*>(sub, 0x94);
  if (inv == nullptr) {
    return false;
  }
  const std::int32_t numRes = Field<std::int32_t>(db, 0x80);
  const std::int32_t limit = numRes < kMaxResources ? numRes : kMaxResources;
  out->clear();
  for (std::int32_t r = 0; r < limit; ++r) {
    const float amt = kListGet(inv + 4, r);
    if (amt <= kMinAmount) {
      continue;
    }
    const int held = static_cast<int>(std::ceil(amt));
    const int cap = static_cast<int>(kCarryCap(unit, r) + 0.5f);
    wchar_t text[96];
    if (cap > 0) {
      swprintf_s(text, L"%ls%d/%d <icon=\"(%d)(%hs)\">", out->empty() ? L"" : L"  ", held, cap, iconSize,
                 kResourceIcon(db, r));
    } else {
      swprintf_s(text, L"%ls%d <icon=\"(%d)(%hs)\">", out->empty() ? L"" : L"  ", held, iconSize,
                 kResourceIcon(db, r));
    }
    *out += text;
  }
  return !out->empty();
}

}  // namespace uhc::unitinfo
