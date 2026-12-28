// minUIStats: the minimized in-game interface shows what the normal one shows, and more, in rows a data file lists.
//
//   minUIStats [file]      (default minuirows.xml in the build's data folder; without it, the rows below)
//
// The minimized selection panel (uiunitselectionmin.xml) gets top-level formatText gadgets the DLL fills:
// - <row gadget="..." item="speed" label="Speed: " types="Unit"/>: one catalog item (kItems) per gadget;
// - <bigPanelRows gadget="unitselectionpanel-uhcRow%d" first="3" skip="auto,speed"/>: the rows the normal
//   interface's stat panel shows (FUN_004D70ED), mirrored: the fill runs for these gadgets and its rows are kept
//   in order, less the ones the minimized panel already shows ("auto") and the kinds `skip` names.
//   With stockRows="take" the original attack rows (StackLabel0..2) are written from the same list, so that every
//   attack row gets rofIcon="..." (the action's ROF and that icon after its damage) and the ability attacks the unit
//   cannot use are left out (ActionEnabled; abilities="all" keeps them). With projectilesIcon="...", an attack that
//   fires more than one projectile before its reload gets shots x projectiles and that icon after its ROF: the
//   tags as the data writes them (<NumberOfShots>, <NumberProjectiles>: unitinfo.h, Shots), or with
//   projectiles="combat" as combat fires them (numberOfShots and its "projectiles" option). The multipliers lose the
//   zeros that end their decimals ("1.50x" is "1.5x"; multiplierZeros="keep" keeps them), and each attack row's help
//   text gets a line for its ROF and one for its projectiles (rofTip, projectilesTip) after the game's own lines,
//   whose parentheses around an icon or around the name after one go (tipParentheses="keep" keeps them).
// - "[string:ID]" in a text, label or tip: that string of the game's string table, as the player's language has it
//   (resolved when shown: "[string:68852]" is "Hitpoints" in the English table).
// - <replace row="..." stock="a,b"/>: while that row shows, those original gadgets are hidden (the hit points and
//   resists rows with icons over the original ones, which the layout keeps in place for the panel without the key);
//   <stockLabel gadget="..." text="..."/>: an original label's text, written over the game's while it shows.
// - fit="drop" on a text= row: the last parts that do not fit its line are left out (the help text has them all).
// - join="line" on a text= row: each part on a line of its own (a two-line block); spill="<gadget>": when the row is
//   too wide for its gadget and the row of that gadget shows nothing, the words that do not fit go there.
// - <attackColumns gadget="unitselectionpanel-uhcAttack%d"/>: the attacks in four columns, siege, ranged, hand and
//   special, each value in a cell of its own: a picture (gadget ...Icon) and a number. <statColumn gadget="..."/> and
//   its <stat item="..." icon="..."/> lines: a column of such cells, filled from the bottom up without gaps.
// A row whose gadget the selection's stack portraits cover (one per unit type, placed by the panel each fill), or
// that a shown <avoid gadget="..."/> covers, is hidden for that fill (a bigPanelRows gadget is skipped and the rows
// go on in the next one); overlap="show" on a row or bigPanelRows keeps it.
// It also shows a building's armor in the stock resists gadgets (the minimized block's test of abstract type Unit
// goes), and adds a {uhc...} data ref per item for a layout's own texts (datarefs.h).
// The normal interface is unchanged: it has none of these gadgets, and every write is to a gadget found by name.
// docs/how-it-works.md, "minUIStats"; docs/unit-panel-catalog.md.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <map>
#include <string>
#include <vector>

#include "../datarefs.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../progresspie.h"
#include "../uigadgets.h"
#include "../unitpanel.h"
#include "../unitinfo.h"
#include "../unittypes.h"
#include "../xmllist.h"

extern "C" {
// 1 while minUIStats runs the stat panel fill for the minimized panel's rows (hooks/minuistats_hooks.asm).
std::uint32_t g_uhcMinUiForceFill = 0;
void UhcStatFillMinGate();
void UhcMinBlockChoice();
}

namespace {

// ---- Engine layout (docs/engine-symbols.md, "Unit panels") ----

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // +13Ch world, +140h database, +920h the UI's view
constexpr std::uint32_t kUiGlobal = 0x00C67310;    // [[+920h]+13Ch]: the data refs' current unit ID
constexpr std::uint32_t kUiManager = 0x00C66244;   // [[+44h]]: the gadget manager (show / hide)
constexpr std::uint32_t kNoGadget = 0x00C672C0;    // [..]: the handle of "no gadget"; valid ones are above it
constexpr std::uint32_t kLabelStyle = 0x00D6F5D0;  // the stat rows' label style
constexpr std::uint32_t kAttackStyle = 0x00CF05A4; // the attack rows' label style (0x4D7A90)
constexpr std::uint32_t kStatRowLabels = 0x174;    // the stat panel's row handles, 9 labels then 9 values
constexpr std::uint32_t kStatRowValues = 0x198;
constexpr int kStatRows = 9;
constexpr std::uint32_t kGadgetTip = 0x68;         // a gadget's help text, a BString
constexpr float kWholeEpsilon = 1e-6f;             // the panels' "%d" test (0xBA20B4)
// The icon size of every icon the key writes in the minimized panel (IconSize, below the Field helper).
int IconSize();

struct BString {
  wchar_t* text;
};

using GadgetByNameFn = std::int32_t*(__thiscall*)(char* panel, std::int32_t* out, BString* name, std::int32_t flag);
using GadgetRefFn = std::int32_t*(__thiscall*)(std::int32_t* ref, std::int32_t handle);
using GadgetReleaseFn = std::int32_t(__cdecl*)(std::int32_t handle);
using GadgetShowFn = void(__thiscall*)(void* manager, std::int32_t handle);
using BStringFromWideFn = BString*(__thiscall*)(BString* self, const wchar_t* text);
using BStringFromIdFn = BString*(__thiscall*)(BString* self, std::int32_t id);
using BStringSetFn = void(__thiscall*)(BString* self, const BString* source);
using BStringAssignFn = void(__thiscall*)(BString* self, const BString* source, std::int32_t, std::int32_t);
using BStringFreeFn = void(__thiscall*)(BString* self);
using StatFillFn = void(__thiscall*)(char* panel, const char* selection);
using UnitFloatFn = float(__thiscall*)(const char* unit);
using ProtoIntFn = std::int32_t(__thiscall*)(const char* proto);
using ProtoIsTypeFn = bool(__thiscall*)(const char* proto, std::int32_t typeId);
const auto kGadgetByName = reinterpret_cast<GadgetByNameFn>(0x00AB7C2F);
const auto kGadgetRef = reinterpret_cast<GadgetRefFn>(0x004C519C);
const auto kGadgetRelease = reinterpret_cast<GadgetReleaseFn>(0x0040431B);
const auto kGadgetShow = reinterpret_cast<GadgetShowFn>(0x00447F7B);
const auto kGadgetHide = reinterpret_cast<GadgetShowFn>(0x00448F13);
const auto kBStringFromWide = reinterpret_cast<BStringFromWideFn>(0x00401A12);
const auto kBStringFromId = reinterpret_cast<BStringFromIdFn>(0x0058EA52);
const auto kBStringSet = reinterpret_cast<BStringSetFn>(0x0040196F);
const auto kBStringAssign = reinterpret_cast<BStringAssignFn>(0x00443BB8);
const auto kBStringFree = reinterpret_cast<BStringFreeFn>(0x004010CA);
const auto kStatFill = reinterpret_cast<StatFillFn>(0x004D70ED);
const auto kMaxHp = reinterpret_cast<UnitFloatFn>(0x00480408);
const auto kLos = reinterpret_cast<UnitFloatFn>(0x0048206D);
const auto kMaxContained = reinterpret_cast<ProtoIntFn>(0x0049EB5A);
const auto kProtoIsType = reinterpret_cast<ProtoIsTypeFn>(0x0044D7FA);

template <typename T>
T Field(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

template <typename Fn>
Fn VirtualAt(const void* object, std::uint32_t offset) {
  return *reinterpret_cast<const Fn*>(*reinterpret_cast<const char* const*>(object) + offset);
}

const char* Game() { return *reinterpret_cast<const char* const*>(kGameGlobal); }

// The screen's height in pixels: [[0C66044h]+608h], an int (the divisor of every gadget's fractions, 0x402FCA).
int ScreenHeight() {
  const char* ui = *reinterpret_cast<const char* const*>(0x00C66044);
  return ui == nullptr ? 0 : Field<std::int32_t>(ui, 0x608);
}

// An inline icon <icon="(N)(texture)"> is drawn N + 1 pixels wide and as tall as its text line (measured at 1024 x 768
// to 2560 x 1440). The panel's font has a 17 px line on a screen kLargeFontHeight px tall or more (fonts3.xml's
// ResolutionOverride ResX="1280" sizes; 1280 x 960 has it, 1600 x 900 not) and a 14 px one below, so N = line - 1
// draws a square texture square. The game's own minimized rows write "(10)" (0xC36508, 0xC364C0): 11 x 17 at
// 1920 x 1080, every icon squeezed to 0.65 of its width; the big stat panel writes "(16)" (0xBA2100), not the key's.
constexpr int kLargeFontHeight = 960;
constexpr int kIconSizeLarge = 16;
constexpr int kIconSizeSmall = 13;

int IconSize() {
  static int logged = -1;
  const int height = ScreenHeight();
  const int size = height > 0 && height < kLargeFontHeight ? kIconSizeSmall : kIconSizeLarge;
  if (height != logged && height > 0) {
    logged = height;
    uhc::Log(L"minUIStats: screen %d px tall: icons (%d), %d px square", height, size, size + 1);
  }
  return size;
}

const char* UnitById(std::int32_t id) {
  const char* game = Game();
  const char* world = game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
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

// The unit the data refs describe, as the stock providers find it (FUN_006F49B1).
const char* CurrentRefUnit() {
  const char* ui = *reinterpret_cast<const char* const*>(kUiGlobal);
  const char* view = ui == nullptr ? nullptr : Field<const char*>(ui, 0x920);
  return view == nullptr ? nullptr : UnitById(Field<std::int32_t>(view, 0x13C));
}

std::wstring Number(float value) {
  wchar_t text[32];
  const float whole = std::floor(value);
  if (value - whole <= kWholeEpsilon) {
    swprintf_s(text, L"%d", static_cast<int>(whole));
  } else {
    swprintf_s(text, L"%.2f", static_cast<double>(value));
  }
  return text;
}

// An armor as a percent stuck to its value, to a tenth: 0.30 is "30%", 0.125 "12.5%".
std::wstring Percent(float value) {
  wchar_t text[32];
  const float tenths = std::floor(value * 1000.0f + 0.5f);
  const int whole = static_cast<int>(tenths) / 10;
  const int tenth = static_cast<int>(tenths) % 10;
  if (tenth == 0) {
    swprintf_s(text, L"%d%%", whole);
  } else {
    swprintf_s(text, L"%d.%d%%", whole, tenth);
  }
  return text;
}

std::wstring StringById(std::int32_t id) {
  BString text{nullptr};
  kBStringFromId(&text, id);
  std::wstring copy = text.text == nullptr ? L"" : text.text;
  kBStringFree(&text);
  return copy;
}

// ---- Catalog items: the value of one item for one unit, or false when it does not apply ----

// As the minimized block's hit points value: "%d/%d" (0x698B63), or overheal's text when that key runs (its max, its
// colour above 100 %).
bool ItemHitpoints(const char* unit, std::wstring* out) {
  if (uhc::unitinfo::HitpointsText(unit, out)) {
    return true;
  }
  wchar_t text[48];
  swprintf_s(text, L"%d/%d", static_cast<int>(Field<float>(unit, 0x64)), static_cast<int>(kMaxHp(unit)));
  *out = text;
  return true;
}

// The live maximum speed, with techs, snares and auras, as the stat panel's Speed row (the unit's vtable +34h).
bool ItemSpeed(const char* unit, std::wstring* out) {
  const float speed = VirtualAt<UnitFloatFn>(unit, 0x34)(unit);
  if (!(speed > 0.0f)) {
    return false;
  }
  *out = Number(speed);
  return true;
}

bool ItemBaseSpeed(const char* unit, std::wstring* out) {
  const float speed = Field<float>(Field<const char*>(unit, 0x5C), 0x80);
  if (!(speed > 0.0f)) {
    return false;
  }
  *out = Number(speed);
  return true;
}

bool ItemLos(const char* unit, std::wstring* out) {
  const float los = kLos(unit);
  if (!(los > 0.0f)) {
    return false;
  }
  *out = std::to_wstring(static_cast<int>(los));
  return true;
}

// Another DLL replaced the minimized block's armor read (0x698BFC.., e.g. a multiarmor of its own): the armor items
// then answer nothing, so a layout's armor row stays hidden and the block's own resists row shows that DLL's text.
bool g_armorOther = false;

std::wstring DamageIcon(std::uint8_t type) {
  const char* view = Game() == nullptr ? nullptr : Field<const char*>(Game(), 0x920);
  if (view == nullptr || type > 2) {
    return L"";
  }
  wchar_t tag[64];
  swprintf_s(tag, L" <icon=\"(%d)(TextureID(%d))\">", IconSize(), Field<std::int32_t>(view, 0x1CC + 4u * type));
  return tag;
}

// The armor as a percent ("20%", where the stock resists value writes "0.20") and the icon of its damage type
// ([proto+1D3h]: 0 hand, 1 ranged, 2 siege, icons [[game+920h]+1CCh/1D0h/1D4h]). With multiarmor (a proto with an
// armor per damage type), every armor above 0, by damage type: "30% <hand>  20% <ranged>".
bool ArmorText(const char* unit, bool icon, std::wstring* out) {
  if (g_armorOther) {
    return false;
  }
  const char* proto = Field<const char*>(unit, 0x5C);
  unsigned char types[8];
  float values[8];
  const int n = uhc::unitinfo::Armors(proto, types, values, 8);
  if (n >= 2) {
    std::vector<std::pair<unsigned char, float>> armors;
    for (int i = 0; i < n; ++i) {
      armors.emplace_back(types[i], values[i]);
    }
    std::sort(armors.begin(), armors.end());  // hand, ranged, siege, then the mod's own
    out->clear();
    for (const auto& [type, armor] : armors) {
      *out += (out->empty() ? L"" : L"  ") + Percent(armor) + (icon ? DamageIcon(type) : L"");
    }
    return true;
  }
  const float armor = Field<float>(proto, 0xC4);
  if (!(armor > 0.0f)) {
    return false;
  }
  *out = Percent(armor) + (icon ? DamageIcon(Field<std::uint8_t>(proto, 0x1D3)) : L"");
  return true;
}

bool ItemArmor(const char* unit, std::wstring* out) { return ArmorText(unit, true, out); }
bool ItemArmorValue(const char* unit, std::wstring* out) { return ArmorText(unit, false, out); }

bool ItemGarrison(const char* unit, std::wstring* out) {
  const std::int32_t capacity = kMaxContained(Field<const char*>(unit, 0x5C));
  if (capacity <= 0) {
    return false;
  }
  wchar_t text[48];
  swprintf_s(text, L"%d / %d", Field<std::int32_t>(unit, 0x74), capacity);
  *out = text;
  return true;
}

bool ProtoPoints(const char* unit, std::uint32_t field, std::wstring* out) {
  const float points = Field<float>(Field<const char*>(unit, 0x5C), field);
  if (!(points > 0.0f)) {
    return false;
  }
  *out = Number(points);
  return true;
}

// Train points are a unit's: a building keeps a default value there (30) that trains nothing.
std::int32_t g_unitTypeId = -1;  // the abstract type Unit, set on each database load (unittypes.h)
bool ItemTrainPoints(const char* unit, std::wstring* out) {
  if (g_unitTypeId < 0 || !kProtoIsType(Field<const char*>(unit, 0x5C), g_unitTypeId)) {
    return false;
  }
  return ProtoPoints(unit, 0x6C, out);
}
bool ItemBuildPoints(const char* unit, std::wstring* out) { return ProtoPoints(unit, 0xCC, out); }

// ---- Batch 2: attacks, costs and what other keys know ----

constexpr std::uint32_t kAttackList = 0x00CF05B0;   // the stat panel fill's attack list {data, count, capacity}
constexpr std::uint32_t kAttackListGuard = 0x00CF05BC;  // bit 0: the list was constructed (0x4D7905)

using AttackListFn = void(__thiscall*)(const char* tactic, const char* unit, std::int32_t, std::int32_t, std::int32_t,
                                       void* list);
using ResListGetFn = float(__thiscall*)(const char* list, std::int32_t resource);
using ResourceIconFn = const char*(__thiscall*)(const char* database, std::int32_t resource);
using UnitResourceFn = std::int32_t(__thiscall*)(const char* unit);
using UnitAmountFn = float(__thiscall*)(const char* unit, std::int32_t resource);
using UnitTestFn = bool(__thiscall*)(const char* unit);
const auto kAttackListFill = reinterpret_cast<AttackListFn>(0x00487EEE);
const auto kResListGet = reinterpret_cast<ResListGetFn>(0x0044EFFF);
const auto kResourceIcon = reinterpret_cast<ResourceIconFn>(0x00706EFB);
const auto kHoldsResource = reinterpret_cast<UnitTestFn>(0x0045EE8B);
using ProtoFlagFn = bool(__thiscall*)(const char* proto, std::int32_t flag);
const auto kProtoFlag = reinterpret_cast<ProtoFlagFn>(0x0045EE02);
constexpr std::int32_t kInfiniteString = 11727;  // "Infinite"
constexpr std::int32_t kInfiniteFlag = 0x24;  // the stock resource row writes "Infinite" for it
using ResourceNameIdFn = std::int32_t(__thiscall*)(const char* database, std::int32_t resource);
const auto kResourceNameId = reinterpret_cast<ResourceNameIdFn>(0x0060782A);
const auto kHeldResource = reinterpret_cast<UnitResourceFn>(0x004DBEC1);
const auto kHeldAmount = reinterpret_cast<UnitAmountFn>(0x004E5979);
const auto kHeldInitial = reinterpret_cast<UnitAmountFn>(0x00494503);

const char* Database() { return Game() == nullptr ? nullptr : Field<const char*>(Game(), 0x140); }

// ---- Ability attacks: shown only when the unit can use them ----
//
// An action of a tactics file that a power names in its <unitAction> (powers.xml) is used only through that power,
// that is through an ability record of abilities.xml (Crack Shot, Sharpshooter...). The tactic lists it as active
// all the same, so the stat panels show it on every unit of the tactics file, though most cannot use it. Such an
// action counts as enabled when one of the unit's ability records is available, as the command panel's GetNth
// (0x6EE68C..0x6EE701) tests it: the player's proto (0x45311B) is the record's +4, the record's tech +0Ch is active
// (0x94AF27), its age +10h is the player's [player+50h], and its power (0x6076E9) names that action
// ([power+12Ch]: a 4-byte block with the action name's index, set by the <unitAction> handler 0x5F22CA, the index
// space of [action+4]). Any other action is enabled.

using PlayerProtoFn = const char*(__thiscall*)(const char* player, std::int32_t protoId);
using TechActiveFn = bool(__thiscall*)(const char* techs, std::int32_t player, std::int32_t tech);
using PowerByIdFn = const char*(__thiscall*)(const char* database, std::int32_t power);
const auto kPlayerProto = reinterpret_cast<PlayerProtoFn>(0x0045311B);
const auto kTechActive = reinterpret_cast<TechActiveFn>(0x0094AF27);
const auto kPowerById = reinterpret_cast<PowerByIdFn>(0x006076E9);
constexpr std::uint32_t kWorldAbilities = 0x56C;  // [world+56Ch]: the ability manager, records {data, count}
constexpr std::uint32_t kPowerAction = 0x12C;     // [power+12Ch]: the <unitAction> block, or null
// The UnitAction powers' vtable: its +24h slot (0xB855F4) is that <unitAction> handler's function 0x5F2231, the only
// vtable slot that points there; other power classes keep other data at +12Ch.
constexpr std::uint32_t kUnitActionPowerVtable = 0x00B855D0;

bool g_abilityReads = false;  // the GetNth test and the <unitAction> handler hold the stock bytes
bool g_filterAbilities = true;  // <bigPanelRows abilities="all"> turns the filter off

struct AbilityCache {
  const char* manager = nullptr;
  std::int32_t count = -1;
  std::vector<std::int32_t> actions;  // the action name indices a power of a record names, sorted
} g_abilityCache;

std::int32_t PowerActionName(const char* database, std::int32_t powerId) {
  const char* power = kPowerById(database, powerId);
  if (power == nullptr || Field<std::uint32_t>(power, 0) != kUnitActionPowerVtable) {
    return -1;  // another kind of power: +12Ch is something else
  }
  const std::int32_t* block = Field<const std::int32_t*>(power, kPowerAction);
  return block == nullptr ? -1 : *block;
}

const char* AbilityManager() {
  const char* world = Game() == nullptr ? nullptr : Field<const char*>(Game(), 0x13C);
  return world == nullptr ? nullptr : Field<const char*>(world, kWorldAbilities);
}

// The actions some ability record's power names, rebuilt when the manager or its record count changes (a game load).
const std::vector<std::int32_t>& AbilityActions() {
  const char* manager = AbilityManager();
  const char* database = Database();
  const std::int32_t count = manager == nullptr ? 0 : Field<std::int32_t>(manager, 4);
  if (manager != g_abilityCache.manager || count != g_abilityCache.count) {
    g_abilityCache = AbilityCache{manager, count, {}};
    for (std::int32_t i = 0; database != nullptr && i < count; ++i) {
      const char* record = Field<const char* const*>(manager, 0)[i];
      const std::int32_t name = record == nullptr ? -1 : PowerActionName(database, Field<std::int32_t>(record, 8));
      if (name >= 0) {
        g_abilityCache.actions.push_back(name);
      }
    }
    std::sort(g_abilityCache.actions.begin(), g_abilityCache.actions.end());
    g_abilityCache.actions.erase(std::unique(g_abilityCache.actions.begin(), g_abilityCache.actions.end()),
                                 g_abilityCache.actions.end());
  }
  return g_abilityCache.actions;
}

bool ActionEnabled(const char* unit, const char* action) {
  if (!g_filterAbilities || !g_abilityReads || unit == nullptr || action == nullptr) {
    return true;
  }
  const std::int32_t name = Field<std::int32_t>(action, 4);
  const std::vector<std::int32_t>& powered = AbilityActions();
  if (name < 0 || !std::binary_search(powered.begin(), powered.end(), name)) {
    return true;  // not an ability's action: the tactic uses it itself
  }
  const char* manager = AbilityManager();
  const char* database = Database();
  const char* player = Field<const char*>(unit, 0x44);
  const char* proto = Field<const char*>(unit, 0x5C);
  const char* world = Field<const char*>(Game(), 0x13C);
  const char* techs = world == nullptr ? nullptr : Field<const char*>(world, 0x7C);
  if (manager == nullptr || database == nullptr || player == nullptr || proto == nullptr || techs == nullptr) {
    return true;
  }
  const char* own = kPlayerProto(player, Field<std::int32_t>(proto, 8));
  if (own == nullptr) {
    return true;
  }
  const std::int32_t ownId = Field<std::int32_t>(own, 4);
  const std::int32_t count = Field<std::int32_t>(manager, 4);
  for (std::int32_t i = 0; i < count; ++i) {
    const char* record = Field<const char* const*>(manager, 0)[i];
    if (record == nullptr || Field<std::int32_t>(record, 4) != ownId) {
      continue;
    }
    const std::int32_t tech = Field<std::int32_t>(record, 0x0C);
    if (tech >= 0 && !kTechActive(techs, Field<std::int32_t>(player, 0), tech)) {
      continue;
    }
    const std::int32_t age = Field<std::int32_t>(record, 0x10);
    if (age >= 0 && Field<std::int32_t>(player, 0x50) != age) {
      continue;
    }
    if (PowerActionName(database, Field<std::int32_t>(record, 8)) == name) {
      return true;
    }
  }
  return false;
}

// The unit's attacks, as the stat panel lists them (0x4D7892..0x4D79A1): its current tactic
// [[[proto+44h]+10h] + [[unit+58h]+0A8h]*4] fills the list through 0x487EEE, each entry's +4 an index into the
// proto's actions [[proto+44h]+1Ch]; only actions with damage ([action+24h]) are kept.
// withoutDamage: also the listed actions with no damage record, as the stat panel fill writes a row for each.
// enabledOnly: without the ability actions the unit cannot use (ActionEnabled).
std::vector<const char*> Attacks(const char* unit, bool withoutDamage = false, bool enabledOnly = true) {
  std::vector<const char*> out;
  const char* manager = Field<const char*>(unit, 0x58);
  const char* data = Field<const char*>(Field<const char*>(unit, 0x5C), 0x44);
  if (manager == nullptr || data == nullptr) {
    return out;
  }
  const std::int32_t tacticIndex = Field<std::int32_t>(manager, 0xA8);
  if (tacticIndex < 0 || tacticIndex >= Field<std::int32_t>(data, 0x14)) {
    return out;
  }
  const char* tactic = Field<const char* const*>(data, 0x10)[tacticIndex];
  if (tactic == nullptr) {
    return out;
  }
  auto* guard = reinterpret_cast<std::uint32_t*>(kAttackListGuard);
  auto* list = reinterpret_cast<std::int32_t*>(kAttackList);
  if ((*guard & 1) == 0) {  // as the fill's own first use does, less the exit handler
    *guard |= 1;
    list[0] = list[1] = list[2] = 0;
  }
  if (list[2] >= 0) {
    list[1] = 0;
  }
  kAttackListFill(tactic, unit, 0, -1, 1, list);
  const char* entries = reinterpret_cast<const char*>(static_cast<std::intptr_t>(list[0]));
  const std::int32_t actions = Field<std::int32_t>(data, 0x20);
  for (std::int32_t k = 0; entries != nullptr && k < list[1]; ++k) {
    const std::int32_t id = Field<std::int32_t>(entries, 12u * k + 4);
    const char* action = id >= 0 && id < actions ? Field<const char* const*>(data, 0x1C)[id] : nullptr;
    if (action != nullptr && (withoutDamage || Field<const char*>(action, 0x24) != nullptr) &&
        (!enabledOnly || ActionEnabled(unit, action))) {
      out.push_back(action);
    }
  }
  return out;
}

// The icon of a damage type (0 hand, 1 ranged, 2 siege), as the panels show it.
std::wstring TypeIcon(std::uint8_t type) {
  const char* view = Game() == nullptr ? nullptr : Field<const char*>(Game(), 0x920);
  if (view == nullptr || type > 2) {
    return L"";
  }
  wchar_t tag[64];
  swprintf_s(tag, L" <icon=\"(%d)(TextureID(%d))\">", IconSize(), Field<std::int32_t>(view, 0x1CC + 4u * type));
  return tag;
}

// The distinct values of the unit's attacks, each with the damage type icon of the first attack that has it (the
// panel has little room: a Musketeer's ROF reads "3 (ranged) 1.5 (hand)"), skipping the values `value` rejects.
template <typename Fn>
bool PerAttack(const char* unit, std::wstring* out, Fn value) {
  std::vector<float> seen;
  out->clear();
  for (const char* action : Attacks(unit)) {
    float v = 0.0f;
    if (!value(action, &v)) {
      continue;
    }
    bool repeated = false;
    for (const float s : seen) {
      repeated |= std::fabs(s - v) < 0.01f;
    }
    if (!repeated) {
      seen.push_back(v);
      *out += (out->empty() ? L"" : L"  ") + Number(v) +
              TypeIcon(Field<std::uint8_t>(Field<const char*>(action, 0x24), 5));
    }
  }
  return !out->empty();
}

// Hand attacks (damage type 0) have a melee reach, not a range worth a row.
bool Ranged(const char* action) { return Field<std::uint8_t>(Field<const char*>(action, 0x24), 5) != 0; }

// ROF [action+34h], ms (<ROF> x 1000), shown divided by desperateFight's factor; ranges at [[action+18h]+4] (min) and
// +8 (max); area byte [[action+24h]+6].
bool ItemRof(const char* unit, std::wstring* out) {
  const float speed = uhc::unitinfo::AttackSpeed(unit) * uhc::unitinfo::PassiveAttackRate(unit);
  return PerAttack(unit, out, [speed](const char* a, float* v) {
    *v = static_cast<float>(Field<std::int32_t>(a, 0x34)) / 1000.0f / speed;
    return *v > 0.0f;
  });
}

bool ItemRange(const char* unit, std::wstring* out) {
  return PerAttack(unit, out, [](const char* a, float* v) {
    const char* ranges = Field<const char*>(a, 0x18);
    *v = ranges == nullptr ? 0.0f : Field<float>(ranges, 8);
    return Ranged(a) && *v > 0.0f;
  });
}

bool ItemMinRange(const char* unit, std::wstring* out) {
  return PerAttack(unit, out, [](const char* a, float* v) {
    const char* ranges = Field<const char*>(a, 0x18);
    *v = ranges == nullptr ? 0.0f : Field<float>(ranges, 4);
    return *v > 0.0f;
  });
}

bool ItemArea(const char* unit, std::wstring* out) {
  return PerAttack(unit, out, [](const char* a, float* v) {
    *v = static_cast<float>(Field<std::uint8_t>(Field<const char*>(a, 0x24), 6));
    return *v > 0.0f;
  });
}

// The projectiles an attack fires before its reload: <NumberOfShots> x <NumberProjectiles> (or <NumberOfProjectiles>)
// as the data writes them, with or without numberOfShots (the default, projectiles="data"). With
// projectiles="combat", as combat fires them: the shots while numberOfShots is on, the projectiles only with its
// "projectiles" option; 1 otherwise (no game code but that key reads the tags).
bool g_projectilesData = true;

int ProjectilesPerReload(const char* unit, const char* action) {
  int shots = 1;
  int projectiles = 1;
  if (!uhc::unitinfo::Shots(Field<const char*>(unit, 0x5C), action, &shots, &projectiles, g_projectilesData)) {
    return 1;
  }
  return shots * projectiles;
}

bool ItemProjectiles(const char* unit, std::wstring* out) {
  return PerAttack(unit, out, [unit](const char* a, float* v) {
    *v = static_cast<float>(ProjectilesPerReload(unit, a));
    return *v > 1.0f;
  });
}

// ---- An attack row the stat panel fill had no room for ----

using ActionNameFn = const wchar_t* const*(__thiscall*)(const char* action);
const auto kActionName = reinterpret_cast<ActionNameFn>(0x005F8FC3);  // the action's raw name (0x69B617)

bool ActionFlag(const char* action, std::uint32_t bit) {  // the bit set [action+64h], size [action+68h] in bits
  if (bit >= Field<std::uint32_t>(action, 0x68)) {
    return false;
  }
  return (Field<const std::uint8_t*>(action, 0x64)[bit >> 3] & (1u << (bit & 7))) != 0;
}

// A modifier factor of the unit's modifier record, as the fill reads it: 1.0 below 1e-6 (0xB9FB64) or without one.
float DamageFactor(const char* unit, std::uint32_t field) {
  const char* sub = Field<const char*>(unit, 0xB4);
  const char* record = sub == nullptr ? nullptr : Field<const char*>(sub, 0xC8);
  if (record == nullptr) {
    return 1.0f;
  }
  const float value = Field<float>(record, field);
  return value < *reinterpret_cast<const float*>(0x00B9FB64) ? 1.0f : value;
}

// The label and value of one attack row as the stat panel fill writes them (0x4D7A2E..0x4D7E0F): "%s:" with the
// action's name (string ID [[db+1FE4h] + [action+4]*4], or its raw name), then "%d <icon>": the damage
// [[action+24h]] x the count scale (flag 12h: the contained units [unit+74h], capped by [action+48h] when above 0)
// x the modifier record's +8 x its +14h (hand, ranged) or +10h (siege), truncated, with the damage type's icon;
// then, with flag 0Ah, " %d <icon>": the range of the action's range entry -1 (0x4946D6) and the range icon
// [[game+920h]+218h]. The bonus multipliers that follow in the stock row are left out.
// The name the stat panel fill gives an action's row (0x4D7A2E): its string, or its raw name.
std::wstring ActionDisplayName(const char* action) {
  const char* database = Database();
  if (database == nullptr) {
    return L"";
  }
  const std::int32_t nameIndex = Field<std::int32_t>(action, 4);
  std::int32_t stringId = -1;
  if (nameIndex >= 0 && nameIndex < Field<std::int32_t>(database, 0x1FDC)) {
    stringId = Field<const std::int32_t*>(database, 0x1FE4)[nameIndex];
  }
  std::wstring name = stringId >= 0 ? StringById(stringId) : L"";
  if (name.empty()) {
    const wchar_t* const* raw = kActionName(action);
    name = raw != nullptr && *raw != nullptr ? *raw : L"";
  }
  return name;
}

bool AttackRow(const char* unit, const char* action, std::wstring* label, std::wstring* value) {
  const char* database = Database();
  const char* view = Game() == nullptr ? nullptr : Field<const char*>(Game(), 0x920);
  if (database == nullptr || view == nullptr) {
    return false;
  }
  *label = ActionDisplayName(action) + L":";
  const char* damage = Field<const char*>(action, 0x24);
  const float base = damage == nullptr ? 0.0f : Field<float>(damage, 0);
  const std::uint8_t type = damage == nullptr ? 0 : Field<std::uint8_t>(damage, 5);
  float scale = 1.0f;
  if (ActionFlag(action, 0x12)) {
    scale = static_cast<float>(Field<std::int32_t>(unit, 0x74));
    const float cap = Field<float>(action, 0x48);
    if (scale > cap && cap > 0.0f) {
      scale = cap;
    }
  }
  scale *= DamageFactor(unit, 0x08);
  const float typed = DamageFactor(unit, type == 2 ? 0x10 : 0x14);
  wchar_t text[160];
  swprintf_s(text, L"%d <icon=\"(%d)(TextureID(%d))\">", static_cast<int>(typed * scale * base), IconSize(),
             type <= 2 ? Field<std::int32_t>(view, 0x1CC + 4u * type) : 0);
  *value = text;
  if (ActionFlag(action, 0x0A)) {
    const char* ranges = Field<const char*>(action, 0x18);
    const std::int32_t count = Field<std::int32_t>(action, 0x1C);
    for (std::int32_t i = 0; ranges != nullptr && i < count; ++i) {
      if (Field<std::int32_t>(ranges, 16u * i) == -1) {
        swprintf_s(text, L" %d <icon=\"(%d)(TextureID(%d))\">", static_cast<int>(Field<float>(ranges, 16u * i + 8)),
                   IconSize(), Field<std::int32_t>(view, 0x218));
        *value += text;
        break;
      }
    }
  }
  return true;
}

// The player's proto cost list [proto+70h] (with its techs; read through 0x44EFFF, which unmasks it): each resource's
// icon, then its amount, as the game's resource bar shows them ("<food> 100  <gold> 25").
bool ItemCost(const char* unit, std::wstring* out) {
  const char* proto = Field<const char*>(unit, 0x5C);
  const char* database = Database();
  if (database == nullptr) {
    return false;
  }
  out->clear();
  const std::int32_t resources = Field<std::int32_t>(database, 0x80);
  for (std::int32_t r = 0; r < resources && r < 16; ++r) {
    const float cost = kResListGet(proto + 0x70, r);
    if (cost > 0.0f) {
      wchar_t text[96];
      swprintf_s(text, L"%ls<icon=\"(%d)(%hs)\">%d", out->empty() ? L"" : L" ", IconSize(), kResourceIcon(database, r),
                 static_cast<int>(cost + 0.5f));
      *out += text;
    }
  }
  return !out->empty();
}

bool ProtoInt(const char* unit, std::uint32_t field, std::wstring* out) {
  const std::int32_t value = Field<std::int32_t>(Field<const char*>(unit, 0x5C), field);
  if (value <= 0) {
    return false;
  }
  *out = std::to_wstring(value);
  return true;
}

// PopulationCount [proto+0D8h], stored times K by decimalPopulation (its own panels divide it back the same way).
bool ItemPopulation(const char* unit, std::wstring* out) {
  const std::int32_t value = Field<std::int32_t>(Field<const char*>(unit, 0x5C), 0xD8);
  if (value <= 0) {
    return false;
  }
  *out = Number(static_cast<float>(value) / static_cast<float>(uhc::unitinfo::PopulationScale()));
  return true;
}
bool ItemBuildLimit(const char* unit, std::wstring* out) { return ProtoInt(unit, 0x108, out); }  // BuildLimit

bool ItemBounty(const char* unit, std::wstring* out) {  // <Bounty>, float [proto+168h] (handler 0x5F5D79)
  const float bounty = Field<float>(Field<const char*>(unit, 0x5C), 0x168);
  if (!(bounty > 0.0f)) {
    return false;
  }
  *out = Number(bounty);
  return true;
}

// What a mine, bush, carcass or herd animal holds, as the stock "resource held" row reads it. A proto with an
// infinite resource (flag 24h, a Mill or a Plantation: the stock row writes "Infinite") answers nothing: its amount
// is a placeholder (a Mill read 999/100).
bool ItemInventory(const char* unit, std::wstring* out) {
  const char* database = Database();
  if (database == nullptr || !kHoldsResource(unit) || kProtoFlag(Field<const char*>(unit, 0x5C), kInfiniteFlag)) {
    return false;
  }
  if (uhc::unitinfo::GatherBothInventory(unit, IconSize(), out)) {
    return true;
  }
  const std::int32_t resource = kHeldResource(unit);
  if (resource < 0) {
    return false;
  }
  // Rounded up as the stock row writes it (a Silver Mine with 1928.x: 1929, a tree 268.x: 269); the initial amount
  // only when the unit has one (a placed Mine has 0: the stock row writes the amount alone).
  const int amount = static_cast<int>(std::ceil(kHeldAmount(unit, resource)));
  const int initial = static_cast<int>(kHeldInitial(unit, resource) + 0.5f);
  wchar_t text[96];
  if (initial > 0) {
    swprintf_s(text, L"%d/%d <icon=\"(%d)(%hs)\">", amount, initial, IconSize(), kResourceIcon(database, resource));
  } else {
    swprintf_s(text, L"%d <icon=\"(%d)(%hs)\">", amount, IconSize(), kResourceIcon(database, resource));
  }
  *out = text;
  return true;
}

// The countdown of a unit with a lifespan, [[unit+0B4h]+1Ch], while state bit 3 is set (setLifespan 0x48DCB9).
bool ItemLifespan(const char* unit, std::wstring* out) {
  const auto* bits = Field<const std::uint8_t*>(unit, 4);
  const char* sub = Field<const char*>(unit, 0xB4);
  if (bits == nullptr || sub == nullptr || (bits[0] & 0x08) == 0) {
    return false;
  }
  const float left = Field<float>(sub, 0x1C);
  if (!(left > 0.0f)) {
    return false;
  }
  wchar_t text[32];
  swprintf_s(text, L"%ds", static_cast<int>(left + 0.5f));
  *out = text;
  return true;
}

// overhealHitpointBars: the hit points above InitialHitpoints of a marked unit.
bool ItemOverheal(const char* unit, std::wstring* out) {
  const char* proto = Field<const char*>(unit, 0x5C);
  if (!uhc::unitinfo::OverhealOn(proto)) {
    return false;
  }
  const float above = Field<float>(unit, 0x64) - Field<float>(proto, 0x9C);
  if (!(above >= 1.0f)) {
    return false;
  }
  *out = L"+" + std::to_wstring(static_cast<int>(above));
  return true;
}

bool ItemVeterancy(const char* unit, std::wstring* out) { return uhc::unitinfo::Veterancy(unit, out); }
bool ItemDesperateFight(const char* unit, std::wstring* out) { return uhc::unitinfo::DesperateFight(unit, out); }
bool ItemLowHitpointHeal(const char* unit, std::wstring* out) { return uhc::unitinfo::LowHitpointHeal(unit, out); }
bool ItemPassives(const char* unit, std::wstring* out) { return uhc::unitinfo::Passives(unit, out); }
bool ItemPoison(const char* unit, std::wstring* out) { return uhc::unitinfo::Poison(unit, out); }
bool ItemRandomCost(const char* unit, std::wstring* out) { return uhc::unitinfo::RandomCost(unit, out); }
bool ItemShipments(const char* unit, std::wstring* out) { return uhc::unitinfo::ShipmentCounts(unit, out); }
bool ItemGatherRate(const char* unit, std::wstring* out) { return uhc::unitinfo::GatherRate(unit, out); }

// ---- Batch 3: building, regeneration, our auras ----

constexpr std::uint8_t kBuildActionType = 0;  // [action+60h] of a unit's Build action (the type list, 0x5227B4)
constexpr std::uint8_t kBuildingState = 8;    // [action+61h] while it works (its animation loop, 0x9D34B1)
constexpr int kMaxWorkers = 64;
bool g_buildReads = false;  // the build tick's code matches what BuildRateOn mirrors
bool g_regenReads = false;  // the regeneration's code matches what ItemRegen mirrors

bool AllMatch(std::initializer_list<const uhc::Site*> list) {
  bool all = true;
  for (const uhc::Site* site : list) {
    if (!uhc::Matches(*site)) {
      uhc::Log(L"minUIStats: site %hs at 0x%08X does not hold the stock bytes", site->name, site->va);
      all = false;
    }
  }
  return all;
}

using RateForFn = float(__thiscall*)(const char* tacticsAction, const char* target);
using BuilderFactorFn = float(__thiscall*)(const char* target, std::int32_t builderId, std::int32_t protoActionId);
const auto kRateFor = reinterpret_cast<RateForFn>(0x00487C45);
const auto kBuilderFactor = reinterpret_cast<BuilderFactorFn>(0x009C4C0C);

// What one builder adds to its target per second, as the build tick 0x9D3D6B..0x9D3DC3 computes it before it
// multiplies by the frame time [world+104h]: the rate of its tactics action for the target (0x487C45; with
// buildingWorkRateAuras, the factor that key's hook of that call applies), the builder factor 0x9C4C0C (1.0 for
// the first builder of the site, the civ's figure for the others), the world's rate [world+318h] and the
// builder's player's [player+37Ch]. 0 when the unit is not building `target` right now.
float BuildRateOn(const char* builder, const char* target) {
  if (!g_buildReads) {
    return 0.0f;
  }
  const char* manager = Field<const char*>(builder, 0x58);
  const char* action = manager == nullptr ? nullptr : Field<const char*>(manager, 0x24);
  const char* player = Field<const char*>(builder, 0x44);
  const char* world = Game() == nullptr ? nullptr : Field<const char*>(Game(), 0x13C);
  if (action == nullptr || player == nullptr || world == nullptr || Field<std::uint8_t>(action, 0x60) != kBuildActionType ||
      Field<std::uint8_t>(action, 0x61) != kBuildingState || Field<std::int32_t>(action, 0x14) != Field<std::int32_t>(target, 0x10)) {
    return 0.0f;
  }
  const char* tactics = Field<const char*>(action, 0x04);
  if (tactics == nullptr) {
    return 0.0f;
  }
  const float rate = kRateFor(tactics, target) * uhc::unitinfo::BuildWorkFactor(builder);
  const float factor = kBuilderFactor(target, Field<std::int32_t>(builder, 0x10), Field<std::int32_t>(tactics, 0x08));
  return rate * factor * Field<float>(world, 0x318) * Field<float>(player, 0x37C);
}

// A building under construction: its building data [unit+68h] (+4 the build points so far, +8 the fraction),
// below 1.0.
bool UnderConstruction(const char* unit, const char** data) {
  *data = Field<const char*>(unit, 0x68);
  return *data != nullptr && Field<float>(*data, 8) < 1.0f;
}

// The builders of a site: its worker list [unit+94h], count [unit+98h], 18h-byte entries whose +0 is the worker's
// ID (the list 0x9C4C0C walks).
float SiteBuildRate(const char* unit, int* builders) {
  const std::int32_t count = Field<std::int32_t>(unit, 0x98);
  const char* entries = Field<const char*>(unit, 0x94);
  float total = 0.0f;
  *builders = 0;
  std::int32_t seen[kMaxWorkers];
  for (std::int32_t i = 0; entries != nullptr && i < count && i < kMaxWorkers; ++i) {
    const std::int32_t id = Field<std::int32_t>(entries, 0x18u * i);
    seen[i] = id;
    bool repeated = false;
    for (std::int32_t j = 0; j < i && !repeated; ++j) {
      repeated = seen[j] == id;  // a unit is counted once, by its one current action
    }
    const char* worker = repeated ? nullptr : UnitById(id);
    const float rate = worker == nullptr ? 0.0f : BuildRateOn(worker, unit);
    if (rate > 0.0f) {
      total += rate;
      ++*builders;
    }
  }
  return total;
}

// "0:45" to finish: the build points left ([proto+0CCh], the cap the tick passes to the add 0x7ADE95, less
// [data+4]) over the sum of the builders' rates. Nothing while nobody builds it.
bool ItemBuildTime(const char* unit, std::wstring* out) {
  const char* data = nullptr;
  if (!UnderConstruction(unit, &data)) {
    return false;
  }
  int builders = 0;
  const float rate = SiteBuildRate(unit, &builders);
  const float left = Field<float>(Field<const char*>(unit, 0x5C), 0xCC) - Field<float>(data, 4);
  if (!(rate > 0.0f) || left < 0.0f) {
    return false;
  }
  const int seconds = static_cast<int>(left / rate + 0.5f);
  wchar_t text[32];
  swprintf_s(text, L"%d:%02d", seconds / 60, seconds % 60);
  *out = text;
  return true;
}

bool ItemBuildProgress(const char* unit, std::wstring* out) {
  const char* data = nullptr;
  if (!g_buildReads || !UnderConstruction(unit, &data)) {
    return false;
  }
  *out = std::to_wstring(static_cast<int>(Field<float>(data, 8) * 100.0f)) + L"%";
  return true;
}

// A builder at work: the points per second it adds to the site it builds.
bool ItemBuildRate(const char* unit, std::wstring* out) {
  const char* manager = Field<const char*>(unit, 0x58);
  const char* action = manager == nullptr ? nullptr : Field<const char*>(manager, 0x24);
  const char* target = action == nullptr ? nullptr : UnitById(Field<std::int32_t>(action, 0x14));
  const float rate = target == nullptr ? 0.0f : BuildRateOn(unit, target);
  if (!(rate > 0.0f)) {
    return false;
  }
  wchar_t text[32];
  swprintf_s(text, L"%.2f", static_cast<double>(rate));
  *out = text;
  return true;
}

// Regeneration, per player (FUN_004905E1, from the player update 0x490A52; `this` the player). For each civ ID of
// the list [player+20h] (count +24h) that the database's civ table knows ([db+24h], count [db+28h]), the records
// [player+44h] + ID*0Ch ({data, count}) of 14h bytes: +0 the unit type healed (the player's query 0x45356D),
// +8 the rate in % of max HP per second (skipped when |rate| is below 0xB9FD78), +0Ch the idle time it needs
// (0: none). A unit of that type gains rate x max HP x 0.01 per second (0x490811..0x49085D), while idle that long
// when the record asks for it. The fire pit's Regeneration dance (0x679E66, native civs and danceBonusCivs) is a
// separate source, not added here.
bool ItemRegen(const char* unit, std::wstring* out) {
  const char* player = Field<const char*>(unit, 0x44);
  const char* proto = Field<const char*>(unit, 0x5C);
  const char* database = Game() == nullptr ? nullptr : Field<const char*>(Game(), 0x140);
  if (!g_regenReads || player == nullptr || proto == nullptr || database == nullptr) {
    return false;
  }
  const std::int32_t* civs = Field<const std::int32_t*>(player, 0x20);
  const std::int32_t civCount = Field<std::int32_t>(player, 0x24);
  const char* table = Field<const char*>(player, 0x44);
  const char* const* civTable = Field<const char* const*>(database, 0x24);
  const std::int32_t civTableCount = Field<std::int32_t>(database, 0x28);
  if (civs == nullptr || table == nullptr || civTable == nullptr) {
    return false;
  }
  const float minRate = *reinterpret_cast<const float*>(0x00B9FD78);
  float percent = 0.0f;
  for (std::int32_t k = 0; k < civCount && k < 64; ++k) {
    const std::int32_t civ = civs[k];
    if (civ < 0 || civ >= civTableCount || civTable[civ] == nullptr) {
      continue;
    }
    const char* records = Field<const char*>(table, 0x0Cu * civ);
    const std::int32_t count = Field<std::int32_t>(table, 0x0Cu * civ + 4);
    for (std::int32_t r = 0; records != nullptr && r < count && r < 256; ++r) {
      const float rate = Field<float>(records, 0x14u * r + 8);
      if (!(std::fabs(rate) < minRate) && kProtoIsType(proto, Field<std::int32_t>(records, 0x14u * r))) {
        percent += rate;
      }
    }
  }
  if (!(percent > 0.0f)) {
    return false;
  }
  *out = Number(percent * kMaxHp(unit) * 0.01f);
  return true;
}

// Our aura keys only.
bool ItemAuras(const char* unit, std::wstring* out) {
  out->clear();
  std::wstring part;
  if (uhc::unitinfo::WorkAura(unit, &part)) {
    *out += part;
  }
  if (uhc::unitinfo::GatherAura(unit, &part)) {
    *out += (out->empty() ? L"" : L" ") + part;
  }
  if (uhc::unitinfo::ShieldAura(unit, &part)) {
    *out += (out->empty() ? L"" : L" ") + part;
  }
  if (uhc::unitinfo::ShieldCarrier(unit, &part)) {
    *out += (out->empty() ? L"" : L" ") + part;
  }
  if (uhc::unitinfo::ResourceAura(unit, &part)) {
    *out += (out->empty() ? L"" : L" ") + part;
  }
  return !out->empty();
}

using ItemFn = bool (*)(const char* unit, std::wstring* out);

template <ItemFn Item>
bool __stdcall ItemRef(uhc::DataRefValue* value) {
  if (value == nullptr || value->type != uhc::kDataRefString) {
    return false;
  }
  const char* unit = CurrentRefUnit();
  std::wstring text;
  if (unit == nullptr || Field<const char*>(unit, 0x5C) == nullptr || !Item(unit, &text)) {
    return true;  // the empty string the evaluator made
  }
  const BString source{text.data()};
  kBStringAssign(reinterpret_cast<BString*>(&value->text), &source, -1, -1);
  return true;
}

struct ItemInfo {
  const char* name;     // the data file's item
  const wchar_t* ref;   // its data ref
  ItemFn fn;
  uhc::DataRefProvider provider;
};

const ItemInfo kItems[] = {
    {"hitpoints", L"uhcHitpoints", &ItemHitpoints, &ItemRef<&ItemHitpoints>},
    {"speed", L"uhcSpeed", &ItemSpeed, &ItemRef<&ItemSpeed>},
    {"baseSpeed", L"uhcBaseSpeed", &ItemBaseSpeed, &ItemRef<&ItemBaseSpeed>},
    {"los", L"uhcLOS", &ItemLos, &ItemRef<&ItemLos>},
    {"armor", L"uhcArmor", &ItemArmor, &ItemRef<&ItemArmor>},
    {"armorValue", L"uhcArmorValue", &ItemArmorValue, &ItemRef<&ItemArmorValue>},
    {"garrison", L"uhcGarrison", &ItemGarrison, &ItemRef<&ItemGarrison>},
    {"trainPoints", L"uhcTrainPoints", &ItemTrainPoints, &ItemRef<&ItemTrainPoints>},
    {"buildPoints", L"uhcBuildPoints", &ItemBuildPoints, &ItemRef<&ItemBuildPoints>},
    {"rof", L"uhcROF", &ItemRof, &ItemRef<&ItemRof>},
    {"range", L"uhcRange", &ItemRange, &ItemRef<&ItemRange>},
    {"minRange", L"uhcMinRange", &ItemMinRange, &ItemRef<&ItemMinRange>},
    {"area", L"uhcArea", &ItemArea, &ItemRef<&ItemArea>},
    {"projectiles", L"uhcProjectiles", &ItemProjectiles, &ItemRef<&ItemProjectiles>},
    {"cost", L"uhcCost", &ItemCost, &ItemRef<&ItemCost>},
    {"population", L"uhcPopulation", &ItemPopulation, &ItemRef<&ItemPopulation>},
    {"bounty", L"uhcBounty", &ItemBounty, &ItemRef<&ItemBounty>},
    {"buildLimit", L"uhcBuildLimit", &ItemBuildLimit, &ItemRef<&ItemBuildLimit>},
    {"inventory", L"uhcInventory", &ItemInventory, &ItemRef<&ItemInventory>},
    {"lifespan", L"uhcLifespan", &ItemLifespan, &ItemRef<&ItemLifespan>},
    {"overheal", L"uhcOverheal", &ItemOverheal, &ItemRef<&ItemOverheal>},
    {"veterancy", L"uhcVeterancy", &ItemVeterancy, &ItemRef<&ItemVeterancy>},
    {"desperateFight", L"uhcDesperateFight", &ItemDesperateFight, &ItemRef<&ItemDesperateFight>},
    {"lowHitpointHeal", L"uhcLowHitpointHeal", &ItemLowHitpointHeal, &ItemRef<&ItemLowHitpointHeal>},
    {"passives", L"uhcPassives", &ItemPassives, &ItemRef<&ItemPassives>},
    {"poison", L"uhcPoison", &ItemPoison, &ItemRef<&ItemPoison>},
    {"randomCost", L"uhcRandomCost", &ItemRandomCost, &ItemRef<&ItemRandomCost>},
    {"shipments", L"uhcShipments", &ItemShipments, &ItemRef<&ItemShipments>},
    {"gatherRate", L"uhcGatherRate", &ItemGatherRate, &ItemRef<&ItemGatherRate>},
    {"buildTime", L"uhcBuildTime", &ItemBuildTime, &ItemRef<&ItemBuildTime>},
    {"buildProgress", L"uhcBuildProgress", &ItemBuildProgress, &ItemRef<&ItemBuildProgress>},
    {"buildRate", L"uhcBuildRate", &ItemBuildRate, &ItemRef<&ItemBuildRate>},
    {"regen", L"uhcRegen", &ItemRegen, &ItemRef<&ItemRegen>},
    {"auras", L"uhcAuras", &ItemAuras, &ItemRef<&ItemAuras>},
};

const ItemInfo* FindItem(const std::string& name) {
  for (const ItemInfo& item : kItems) {
    if (_stricmp(item.name, name.c_str()) == 0) {
      return &item;
    }
  }
  return nullptr;
}

// ---- The data file ----

struct TypeFilter {
  std::string name;
  std::int32_t id = -1;  // set on each database load (unittypes.h)
};

struct Row {
  std::wstring gadget;
  const ItemInfo* item = nullptr;  // item= ...
  std::wstring label;
  std::wstring text;               // ... or text=: segments split by '|', each with its {item}s
  std::vector<TypeFilter*> types;  // empty: every unit
  bool keep = false;               // overlap="show": shown even over the stack portraits or an <avoid> gadget
  std::wstring tip;                // tip= / tipId=: the help text (what the icons mean)
  bool lines = false;              // join="line": each part on a line of its own instead of joined by spaces
  // spill="...": the gadget of another row, the next line; when this row's text is too wide for its gadget and that
  // row shows nothing, the words that do not fit go there (four costs over the portrait of a unit without population)
  std::wstring spill;
  bool fitDrop = false;            // fit="drop": the last parts that do not fit the line go; the help text has all
  int spillRow = -1;               // its index in g_rows, set after the file is read
};

// <stockLabel gadget="..." text="..." tip="..."/>: a label of the original panel whose text the key replaces while
// the original panel shows it (the hit points and resists labels by an icon). The panel's own fill writes it each
// time; the key writes it again after.
struct StockLabel {
  std::wstring gadget;
  std::wstring text;
  std::wstring tip;
};
std::vector<StockLabel> g_labels;

// <replace row="..." stock="a,b"/>: while that row of the key shows, the original gadgets named are hidden (the
// panel's own fill shows them each time; the key hides them again after it). The layout can then keep the original
// gadgets where they were, so it reads the same without the key, and draw the key's version in a gadget of its own
// (the hit points and resists rows with their icons).
struct Replace {
  std::wstring row;
  std::vector<std::wstring> stock;
};
std::vector<Replace> g_replaces;

// "[icon:ui\ingame\stat_icon_los]" in a data file's text: the icon markup at the minimized panel's icon size.
std::wstring ExpandIcons(const std::wstring& text) {
  std::wstring out;
  size_t pos = 0;
  for (size_t open = text.find(L"[icon:"); open != std::wstring::npos; open = text.find(L"[icon:", pos)) {
    const size_t close = text.find(L']', open);
    if (close == std::wstring::npos) {
      break;
    }
    out += text.substr(pos, open - pos);
    wchar_t size[16];
    swprintf_s(size, L"(%d)", IconSize());
    out += L"<icon=\"" + std::wstring(size) + L"(" + text.substr(open + 6, close - open - 6) + L")\">";
    pos = close + 1;
  }
  return out + text.substr(pos);
}

// "[string:68852]" in a text, label or tip: that string of the game's string table, read when the row is shown (the
// tables load after the DLL starts) and kept once read.
std::map<std::int32_t, std::wstring> g_stringCache;

std::wstring ExpandStrings(const std::wstring& text) {
  static const std::wstring kOpen = L"[string:";
  size_t open = text.find(kOpen);
  if (open == std::wstring::npos) {
    return text;
  }
  std::wstring out;
  size_t pos = 0;
  for (; open != std::wstring::npos; open = text.find(kOpen, pos)) {
    const size_t close = text.find(L']', open);
    if (close == std::wstring::npos) {
      break;
    }
    out += text.substr(pos, open - pos);
    pos = close + 1;
    const std::int32_t id = _wtoi(text.c_str() + open + kOpen.size());
    auto found = g_stringCache.find(id);
    if (found == g_stringCache.end()) {
      std::wstring value = StringById(id);
      if (value.empty()) {
        continue;  // not kept: the table may not be read yet
      }
      found = g_stringCache.emplace(id, std::move(value)).first;
    }
    out += found->second;
  }
  return out + text.substr(pos);
}

// A text= row: each '|'-separated segment with its {item}s replaced; a segment with an item that has nothing for
// the unit is left out, the rest are joined by three spaces. False when no segment is left.
bool RenderTemplate(const std::wstring& text, const char* unit, std::wstring* out, bool lines = false) {
  out->clear();
  size_t start = 0;
  while (start <= text.size()) {
    size_t bar = text.find(L'|', start);
    if (bar == std::wstring::npos) {
      bar = text.size();
    }
    const std::wstring segment = text.substr(start, bar - start);
    std::wstring rendered;
    bool ok = true;
    size_t pos = 0;
    while (ok && pos < segment.size()) {
      const size_t open = segment.find(L'{', pos);
      const size_t close = open == std::wstring::npos ? std::wstring::npos : segment.find(L'}', open);
      if (open == std::wstring::npos || close == std::wstring::npos) {
        rendered += ExpandStrings(segment.substr(pos));
        break;
      }
      rendered += ExpandStrings(segment.substr(pos, open - pos));
      const std::wstring name = segment.substr(open + 1, close - open - 1);
      std::string narrow(name.begin(), name.end());
      const ItemInfo* item = FindItem(narrow);
      std::wstring value;
      ok = item != nullptr && item->fn(unit, &value);
      rendered += value;
      pos = close + 1;
    }
    if (ok && !rendered.empty()) {
      *out += (out->empty() ? L"" : (lines ? L"\n" : L"   ")) + rendered;
    }
    start = bar + 1;
  }
  return !out->empty();
}

// Kinds of mirrored stat rows.
enum Kind : std::uint32_t {
  kName = 1u << 0, kHitpoints = 1u << 1, kGroupHealth = 1u << 2, kResource = 1u << 3, kGatherers = 1u << 4,
  kRate = 1u << 5, kSpeed = 1u << 6, kResists = 1u << 7, kAttack = 1u << 8, kShownAttack = 1u << 9,
  kSpecial = 1u << 10, kOther = 1u << 11, kDropped = 1u << 12, kAuto = 1u << 31,
};

struct BigPanel {
  bool on = false;
  std::wstring pattern;  // with one %d
  int first = 0;
  int count = 16;
  std::uint32_t skip = kAuto;
  bool keep = false;  // overlap="show"
  bool takeStock = false;  // stockRows="take": the original attack rows (StackLabel0..2) are written by the key too
  std::wstring rofIcon;    // rofIcon="...": each attack row gets its ROF and this icon after its damage
  std::wstring projectilesIcon;  // projectilesIcon="...": shots x projectiles before the reload, when above 1
  bool trimZeros = true;   // multiplierZeros="keep" turns it off: "1.50x" written as "1.5x", "2.00x" as "2x"
  // tipParentheses="keep" turns it off: the game's help text lines lose the parentheses around an icon and around
  // the name right after one ("11 <icon> (Ranged) Damage" is "11 <icon> Ranged Damage")
  bool unwrapIcons = true;
  // The attack rows' help text gets a line for the ROF and one for the projectiles ("%s": the number), each with
  // its icon, after the stock lines (damage, range and area, one per multiplier).
  std::wstring rofTip = L"Rate of fire: %ss";
  std::wstring projectilesTip = L"%s projectiles";
};

// <attackColumns>: up to four columns of the unit's attacks. Column %d of the pattern has the gadgets <column>Name,
// <column>Damage, <column>Trait0..3 (range, ROF, area, projectiles, without gaps) and <column>Bonus0..3 (the largest
// multipliers); each but the name has its picture in <gadget>Icon. An optional <column>NameSmall, with a smaller font
// and lines that wrap, takes the title of two words or more that is too long for <column>Name. An attack with more than four multipliers puts the
// largest ones in the trait cells it leaves free, from the third on, in bonusColour. The gadgets of rods="...%d" show
// only while a column has an attack. The rows' icons and help text settings are <bigPanelRows>'s attributes (rofIcon,
// projectilesIcon, rofTip...), which this element takes too.
constexpr int kColumns = 4;  // siege, ranged, hand, special
constexpr int kCells = 4;    // traits and multipliers of a column
struct AttackColumns {
  bool on = false;
  std::wstring pattern;
  std::wstring titles[3] = {L"[string:35761]", L"[string:35760]", L"[string:35759]"};  // "Siege", "Ranged", "Hand"
  std::wstring rangeIcon = L"ui\\ingame\\stat_icon_range";
  std::wstring areaIcon = L"ui\\ingame\\stat_icon_area";
  std::wstring rods;                            // rods="uhcFrame-column%d": the lines between the columns
  std::wstring ownNames;  // ownNames="[string:ID]": attacks with this name have it as their title, not their type's
  std::wstring bonusColour = L"1, 0.71, 0.31";  // of a multiplier in a trait's cell, whose gadget has the traits' colour
};

// <economyColumns gadget="...uhcGather%d" lines="4" .../>: what a unit holds, a nursery's count and what it gathers by
// itself, each in a column that the attacks leave free, with the column's title and up to `lines` lines of its own.
struct EconomyColumns {
  bool on = false;
  std::wstring pattern;
  int lines = 4;
  std::wstring titles[3] = {L"Inventory", L"Nursery", L"Autogather"};
  std::wstring gatherersIcon;
  std::wstring nurseryIcon;
  std::wstring gatherersColour = L"0.59, 0.92, 0.51";
  std::vector<TypeFilter*> skip;  // units of these types keep their amounts in the corner, as <amountLine> writes them
};

// <statColumn gadget="...%d" count="7" side="...%d"/> and its <stat> lines, in order: cell 0 is the first line that has
// a value. side: a second cell in some rows (the gadgets the layout has), for the lines with beside= when the unit has
// more values than cells.
struct StatLine {
  const ItemInfo* item = nullptr;
  bool armor = false;            // item="armor": a cell per damage type, its picture the type's (icon= not used)
  bool cost = false;             // item="cost": a cell per resource, icon="...%s" with its name (food, wood...)
  std::wstring icon;
  const ItemInfo* without = nullptr;  // without="garrison": only for a unit that has nothing for that item
  std::wstring tip;
  int drop = 0;                  // drop="1": the first to go when the unit has more values than cells; 0 never
  std::vector<std::wstring> order;         // a cost's order="ships,gold,food": the resources in it first, as listed
  std::vector<const ItemInfo*> beside;     // beside="population,los": the lines whose row it may share, the first best
};
struct StatColumn {
  bool on = false;
  std::wstring pattern;
  std::wstring side;
  int count = 7;
  std::vector<StatLine> lines;
};

// <unitName big="..." bigSize="18" small="..." smallSize="12" aside="..." asideSmall="..." types="5"/>: the unit's name
// where the game writes it (big), or, when it is wider than that gadget, in the small one; with `types` stacks or more
// in the selection, whose portraits take the place of both, in aside or asideSmall. The sizes are the fonts' own.
// strip: the gadget whose middle the name and its owner stand in, each one going up while it has a second line under it:
// the row `under` for the name; the name aside or the amounts for the owner.
struct UnitName {
  bool on = false;
  std::wstring big, small, aside, asideSmall, strip, under;
  int bigSize = 18, smallSize = 12, types = 5;
  std::wstring face = L"Formal436 BT";
};

std::vector<Row> g_rows;
UnitName g_name;
std::wstring g_ownerColour;  // <ownerColour gadget="..."/>: filled with the owner's colour, whose name is then white
std::wstring g_ownerBoard;   // its board=, the frame that goes up and down with it
std::wstring g_amountIcon;   // <amountLine icon="ui\uhc\cost_%s"/>: what the unit holds and its rates, in one gadget
bool g_amountLine = false;
BigPanel g_big;
AttackColumns g_columns;
EconomyColumns g_economy;
StatColumn g_stats;
std::vector<TypeFilter*> g_filters;
std::vector<std::wstring> g_avoid;  // <avoid gadget="..."/>: stock gadgets whose text a row must not cover
std::wstring g_file;
bool g_stackReads = false;  // the stack portrait code matches what CollectBlockers reads
bool g_attackReads = false;  // the stat fill's attack rows match what AttackRow mirrors

const char kDefaultRows[] =
    "<minUIRows>"
    "<row gadget='unitselectionpanel-uhcCost' text='{cost}' tip='Cost' spill='unitselectionpanel-uhcPop'/>"
    "<row gadget='unitselectionpanel-uhcPop' text='[icon:ui\\ingame\\stat_icon_building]{population}' "
    "tip='Population'/>"
    "<row gadget='unitselectionpanel-uhcSight' text='[icon:ui\\ingame\\stat_icon_los]{los}|"
    "[icon:ui\\ingame\\stat_icon_speed]{speed}' tip='Line of sight, speed'/>"
    "<row gadget='unitselectionpanel-uhcTrainGarrison' text='[icon:ui\\ingame\\stat_icon_traintime]{trainPoints}|"
    "[icon:ui\\cursors\\cursor_garrison]{garrison}' tip='Train time (seconds), garrison'/>"
    "<row gadget='unitselectionpanel-uhcRow2' text='Done in {buildTime}|Builds {buildRate}/s|Regen {regen}/s|"
    "Overheal {overheal}|Poison {poison}|Aura {auras}|{desperateFight}|{lowHitpointHeal}|"
    "{passives}'/>"
    "<row gadget='unitselectionpanel-uhcHitpoints' "
    "text='&lt;color=1, 1, 0&gt;[string:68852]:&lt;/color&gt;  {hitpoints}' tipId='68852'/>"
    "<row gadget='unitselectionpanel-uhcResists' text='[icon:ui\\ingame\\stat_icon_armor] {armor}' tipId='35758'/>"
    "<replace row='unitselectionpanel-uhcHitpoints' "
    "stock='unitselectionpanel-unitHitPointsLabel,unitselectionpanel-unitHitPointsValue'/>"
    "<replace row='unitselectionpanel-uhcResists' "
    "stock='unitselectionpanel-unitResistsLabel,unitselectionpanel-unitResistsValue'/>"
    "<bigPanelRows gadget='unitselectionpanel-uhcRow%d' first='3' skip='auto,speed' stockRows='take' "
    "rofIcon='ui\\ingame\\stat_icon_rof' projectilesIcon='ui\\ingame\\stat_icon_projectiles'/>"
    "<avoid gadget='unitselectionpanel-unitResourceValue'/>"
    "<avoid gadget='unitselectionpanel-unitResourceRateLabel'/>"
    "</minUIRows>";

std::string Lower(std::string text) {
  for (char& c : text) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return text;
}

std::string Trim(const std::string& text) {
  const size_t a = text.find_first_not_of(" \t\r\n");
  const size_t b = text.find_last_not_of(" \t\r\n");
  return a == std::string::npos ? std::string() : text.substr(a, b - a + 1);
}

std::wstring Wide(const std::string& text) {
  if (text.empty()) {
    return {};
  }
  const int length = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), nullptr, 0);
  std::wstring out(static_cast<size_t>(length), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), out.data(), length);
  return out;
}

std::string Decode(const std::string& text) {
  std::string out;
  for (size_t i = 0; i < text.size(); ++i) {
    if (text[i] == '&') {
      static const struct { const char* name; char c; } kEntities[] = {
          {"&lt;", '<'}, {"&gt;", '>'}, {"&amp;", '&'}, {"&quot;", '"'}, {"&apos;", '\''}};
      bool done = false;
      for (const auto& e : kEntities) {
        const size_t n = std::strlen(e.name);
        if (text.compare(i, n, e.name) == 0) {
          out += e.c;
          i += n - 1;
          done = true;
          break;
        }
      }
      if (done) {
        continue;
      }
    }
    out += text[i];
  }
  return out;
}

struct Element {
  std::string tag;
  std::map<std::string, std::string> attributes;
};

// The start tags of `text` with their attributes (names lowercased); comments and declarations skipped. False if a
// tag is not closed or an attribute is malformed.
bool ParseTags(const std::string& text, std::vector<Element>* out) {
  size_t pos = 0;
  while ((pos = text.find('<', pos)) != std::string::npos) {
    if (text.compare(pos, 4, "<!--") == 0) {
      const size_t end = text.find("-->", pos + 4);
      if (end == std::string::npos) {
        return false;
      }
      pos = end + 3;
      continue;
    }
    size_t gt = pos + 1;
    for (char quote = 0; gt < text.size(); ++gt) {
      const char c = text[gt];
      if (quote != 0) {
        quote = c == quote ? 0 : quote;
      } else if (c == '"' || c == '\'') {
        quote = c;
      } else if (c == '>') {
        break;
      }
    }
    if (gt >= text.size()) {
      return false;
    }
    const std::string body = text.substr(pos + 1, gt - pos - 1);
    pos = gt + 1;
    if (body.empty() || body[0] == '?' || body[0] == '!' || body[0] == '/') {
      continue;
    }
    Element element;
    size_t i = 0;
    while (i < body.size() && (std::isalnum(static_cast<unsigned char>(body[i])) || body[i] == '_')) {
      ++i;
    }
    element.tag = Lower(body.substr(0, i));
    while (i < body.size()) {
      while (i < body.size() && (std::isspace(static_cast<unsigned char>(body[i])) || body[i] == '/')) {
        ++i;
      }
      if (i >= body.size()) {
        break;
      }
      const size_t nameStart = i;
      while (i < body.size() && body[i] != '=' && !std::isspace(static_cast<unsigned char>(body[i]))) {
        ++i;
      }
      const std::string name = Lower(body.substr(nameStart, i - nameStart));
      while (i < body.size() && std::isspace(static_cast<unsigned char>(body[i]))) {
        ++i;
      }
      if (i >= body.size() || body[i] != '=') {
        return false;
      }
      ++i;
      while (i < body.size() && std::isspace(static_cast<unsigned char>(body[i]))) {
        ++i;
      }
      if (i >= body.size() || (body[i] != '"' && body[i] != '\'')) {
        return false;
      }
      const size_t close = body.find(body[i], i + 1);
      if (close == std::string::npos) {
        return false;
      }
      element.attributes[name] = Decode(body.substr(i + 1, close - i - 1));
      i = close + 1;
    }
    out->push_back(std::move(element));
  }
  return true;
}

const std::string* Attr(const Element& element, const char* name) {
  const auto found = element.attributes.find(name);
  return found == element.attributes.end() ? nullptr : &found->second;
}

std::vector<std::string> SplitList(const std::string& text) {
  std::vector<std::string> out;
  size_t start = 0;
  while (start <= text.size()) {
    const size_t comma = text.find(',', start);
    const std::string part = Trim(text.substr(start, comma == std::string::npos ? std::string::npos : comma - start));
    if (!part.empty()) {
      out.push_back(part);
    }
    if (comma == std::string::npos) {
      break;
    }
    start = comma + 1;
  }
  return out;
}

std::wstring Label(const Element& element) {
  if (const std::string* id = Attr(element, "labelid")) {
    return L"\x01" + Wide(*id);  // resolved when shown: the string table is read after the DLL starts
  }
  const std::string* label = Attr(element, "label");
  return label == nullptr ? std::wstring() : ExpandIcons(Wide(*label));
}

// tip="..." or tipId="..." (a string ID, resolved when shown, as labelId).
std::wstring Tip(const Element& element) {
  if (const std::string* id = Attr(element, "tipid")) {
    return L"\x01" + Wide(*id);
  }
  const std::string* tip = Attr(element, "tip");
  return tip == nullptr ? std::wstring() : Wide(*tip);
}

bool LoadRows(const std::string& arg) {
  std::wstring path;
  std::string raw;
  std::string text;
  if (uhc::ReadDataListFile(arg, L"minuirows.xml", &path, &raw)) {
    g_file = path;
    if (raw.size() >= 2 && static_cast<unsigned char>(raw[0]) == 0xFF && static_cast<unsigned char>(raw[1]) == 0xFE) {
      const wchar_t* wide = reinterpret_cast<const wchar_t*>(raw.data() + 2);
      const int count = static_cast<int>((raw.size() - 2) / 2);
      const int length = WideCharToMultiByte(CP_UTF8, 0, wide, count, nullptr, 0, nullptr, nullptr);
      text.assign(static_cast<size_t>(length), '\0');
      WideCharToMultiByte(CP_UTF8, 0, wide, count, text.data(), length, nullptr, nullptr);
    } else {
      text = raw.compare(0, 3, "\xEF\xBB\xBF") == 0 ? raw.substr(3) : raw;
    }
  } else if (!arg.empty()) {
    uhc::Log(L"minUIStats: cannot read %ls (error %lu); feature not applied", path.c_str(), GetLastError());
    return false;
  } else {
    g_file = L"(built-in rows; no " + path + L")";
    text = kDefaultRows;
  }
  std::vector<Element> elements;
  if (!ParseTags(text, &elements)) {
    uhc::Log(L"minUIStats: %ls is not well-formed XML; feature not applied", g_file.c_str());
    return false;
  }
  std::map<std::string, TypeFilter*> filters;
  auto typeList = [&](const Element& element, const char* attribute = "types") {
    std::vector<TypeFilter*> list;
    if (const std::string* types = Attr(element, attribute)) {
      for (const std::string& name : SplitList(*types)) {
        TypeFilter*& filter = filters[Lower(name)];
        if (filter == nullptr) {
          filter = new TypeFilter{name};
          g_filters.push_back(filter);
        }
        list.push_back(filter);
      }
    }
    return list;
  };
  // overlap="show" keeps a row over the stack portraits and <avoid> gadgets; "hide" (the default) hides it there.
  auto keepOnOverlap = [&](const Element& element) {
    const std::string* overlap = Attr(element, "overlap");
    if (overlap == nullptr || _stricmp(Trim(*overlap).c_str(), "hide") == 0) {
      return false;
    }
    if (_stricmp(Trim(*overlap).c_str(), "show") != 0) {
      uhc::Log(L"minUIStats: %ls: overlap=\"%hs\" is not hide or show; hide used", g_file.c_str(), overlap->c_str());
      return false;
    }
    return true;
  };
  for (const Element& element : elements) {
    if (element.tag == "minuirows") {
      continue;
    }
    if (element.tag == "avoid") {
      const std::string* gadget = Attr(element, "gadget");
      if (gadget == nullptr || Trim(*gadget).empty()) {
        uhc::Log(L"minUIStats: %ls: avoid needs gadget; ignored", g_file.c_str());
        continue;
      }
      g_avoid.push_back(Wide(Trim(*gadget)));
      continue;
    }
    if (element.tag == "row") {
      const std::string* gadget = Attr(element, "gadget");
      const std::string* item = Attr(element, "item");
      const std::string* text = Attr(element, "text");
      const ItemInfo* info = item == nullptr ? nullptr : FindItem(Trim(*item));
      if (gadget == nullptr || (info == nullptr && text == nullptr)) {
        uhc::Log(L"minUIStats: %ls: a row needs gadget and a known item= (%hs) or text=; ignored", g_file.c_str(),
                 item == nullptr ? "none" : item->c_str());
        continue;
      }
      if (text != nullptr) {
        const std::wstring wide = Wide(*text);
        for (size_t open = wide.find(L'{'); open != std::wstring::npos; open = wide.find(L'{', open + 1)) {
          const size_t close = wide.find(L'}', open);
          const std::wstring name = close == std::wstring::npos ? L"" : wide.substr(open + 1, close - open - 1);
          if (FindItem(std::string(name.begin(), name.end())) == nullptr) {
            uhc::Log(L"minUIStats: %ls: unknown item {%ls} in a text= row; its segment never shows", g_file.c_str(),
                     name.c_str());
          }
        }
        const std::string* join = Attr(element, "join");
        g_rows.push_back({Wide(Trim(*gadget)), nullptr, L"", ExpandIcons(wide), typeList(element),
                          keepOnOverlap(element), Tip(element),
                          join != nullptr && _stricmp(Trim(*join).c_str(), "line") == 0});
      } else {
        g_rows.push_back({Wide(Trim(*gadget)), info, Label(element), L"", typeList(element), keepOnOverlap(element),
                          Tip(element)});
      }
      const std::string* fit = Attr(element, "fit");
      g_rows.back().fitDrop = fit != nullptr && _stricmp(Trim(*fit).c_str(), "drop") == 0;
      if (const std::string* spill = Attr(element, "spill")) {
        g_rows.back().spill = Wide(Trim(*spill));
      }
      continue;
    }
    if (element.tag == "replace") {
      const std::string* row = Attr(element, "row");
      const std::string* stock = Attr(element, "stock");
      if (row == nullptr || stock == nullptr) {
        uhc::Log(L"minUIStats: %ls: replace needs row and stock; ignored", g_file.c_str());
        continue;
      }
      Replace replace{Wide(Trim(*row)), {}};
      for (const std::string& name : SplitList(*stock)) {
        replace.stock.push_back(Wide(name));
      }
      g_replaces.push_back(replace);
      continue;
    }
    if (element.tag == "stocklabel") {
      const std::string* gadget = Attr(element, "gadget");
      const std::string* labelText = Attr(element, "text");
      if (gadget == nullptr || labelText == nullptr) {
        uhc::Log(L"minUIStats: %ls: stockLabel needs gadget and text; ignored", g_file.c_str());
        continue;
      }
      g_labels.push_back({Wide(Trim(*gadget)), ExpandIcons(Wide(*labelText)), Tip(element)});
      continue;
    }
    if (element.tag == "statcolumn") {
      const std::string* gadget = Attr(element, "gadget");
      if (gadget == nullptr || gadget->find("%d") == std::string::npos) {
        uhc::Log(L"minUIStats: %ls: statColumn needs gadget with %%d; ignored", g_file.c_str());
        continue;
      }
      g_stats.on = true;
      g_stats.pattern = Wide(Trim(*gadget));
      if (const std::string* count = Attr(element, "count")) {
        g_stats.count = (std::min)((std::max)(std::atoi(count->c_str()), 1), 16);
      }
      const std::string* side = Attr(element, "side");
      if (side != nullptr && side->find("%d") != std::string::npos) {
        g_stats.side = Wide(Trim(*side));
      }
      continue;
    }
    if (element.tag == "unitname") {
      const std::string* big = Attr(element, "big");
      if (big == nullptr) {
        uhc::Log(L"minUIStats: %ls: unitName needs big=, the game's name gadget; ignored", g_file.c_str());
        continue;
      }
      g_name.on = true;
      for (const auto& [name, field] : {std::pair<const char*, std::wstring*>{"big", &g_name.big},
                                        {"small", &g_name.small},
                                        {"aside", &g_name.aside},
                                        {"asidesmall", &g_name.asideSmall},
                                        {"strip", &g_name.strip},
                                        {"under", &g_name.under},
                                        {"face", &g_name.face}}) {
        if (const std::string* value = Attr(element, name)) {
          *field = Wide(Trim(*value));
        }
      }
      for (const auto& [name, field] : {std::pair<const char*, int*>{"bigsize", &g_name.bigSize},
                                        {"smallsize", &g_name.smallSize},
                                        {"types", &g_name.types}}) {
        if (const std::string* value = Attr(element, name)) {
          *field = (std::max)(std::atoi(value->c_str()), 1);
        }
      }
      continue;
    }
    if (element.tag == "ownercolour") {
      if (const std::string* gadget = Attr(element, "gadget")) {
        g_ownerColour = Wide(Trim(*gadget));
      }
      if (const std::string* board = Attr(element, "board")) {
        g_ownerBoard = Wide(Trim(*board));
      }
      continue;
    }
    if (element.tag == "amountline") {
      g_amountLine = true;
      if (const std::string* icon = Attr(element, "icon")) {
        g_amountIcon = Wide(Trim(*icon));
      }
      continue;
    }
    if (element.tag == "stat") {
      const std::string* item = Attr(element, "item");
      const std::string* icon = Attr(element, "icon");
      StatLine line;
      line.item = item == nullptr ? nullptr : FindItem(Trim(*item));
      line.armor = line.item != nullptr && line.item->fn == &ItemArmor;
      if (line.item == nullptr || (icon == nullptr && !line.armor)) {
        uhc::Log(L"minUIStats: %ls: a stat needs a known item= (%hs) and icon=; ignored", g_file.c_str(),
                 item == nullptr ? "none" : item->c_str());
        continue;
      }
      line.cost = _stricmp(line.item->name, "cost") == 0;
      line.icon = icon == nullptr ? L"" : Wide(Trim(*icon));
      line.tip = Tip(element);
      if (const std::string* order = Attr(element, "order")) {
        for (const std::string& name : SplitList(*order)) {
          line.order.push_back(Wide(name));
        }
      }
      if (const std::string* beside = Attr(element, "beside")) {
        for (const std::string& name : SplitList(*beside)) {
          if (const ItemInfo* other = FindItem(name)) {
            line.beside.push_back(other);
          } else {
            uhc::Log(L"minUIStats: %ls: beside=\"%hs\" is not an item; ignored", g_file.c_str(), name.c_str());
          }
        }
      }
      if (const std::string* without = Attr(element, "without")) {
        line.without = FindItem(Trim(*without));
        if (line.without == nullptr) {
          uhc::Log(L"minUIStats: %ls: without=\"%hs\" is not an item; ignored", g_file.c_str(), without->c_str());
        }
      }
      if (const std::string* drop = Attr(element, "drop")) {
        line.drop = std::atoi(drop->c_str());
      }
      g_stats.lines.push_back(line);
      continue;
    }
    if (element.tag == "economycolumns") {
      const std::string* gadget = Attr(element, "gadget");
      if (gadget == nullptr || gadget->find("%d") == std::string::npos) {
        uhc::Log(L"minUIStats: %ls: economyColumns needs gadget with %%d; ignored", g_file.c_str());
        continue;
      }
      g_economy.on = true;
      g_economy.pattern = Wide(Trim(*gadget));
      g_economy.skip = typeList(element, "skip");
      if (const std::string* lines = Attr(element, "lines")) {
        g_economy.lines = (std::max)(1, (std::min)(std::atoi(lines->c_str()), 8));
      }
      for (const auto& [name, field] : {std::pair<const char*, std::wstring*>{"inventorytitle", &g_economy.titles[0]},
                                        {"nurserytitle", &g_economy.titles[1]},
                                        {"autogathertitle", &g_economy.titles[2]},
                                        {"gatherersicon", &g_economy.gatherersIcon},
                                        {"nurseryicon", &g_economy.nurseryIcon},
                                        {"gathererscolour", &g_economy.gatherersColour}}) {
        if (const std::string* value = Attr(element, name)) {
          *field = Wide(Trim(*value));
        }
      }
      continue;
    }
    const bool columns = element.tag == "attackcolumns";
    if (columns || element.tag == "bigpanelrows") {
      const std::string* gadget = Attr(element, "gadget");
      if (gadget == nullptr || gadget->find("%d") == std::string::npos) {
        uhc::Log(L"minUIStats: %ls: %hs needs gadget with %%d; ignored", g_file.c_str(), element.tag.c_str());
        continue;
      }
      if (columns) {
        g_columns.on = true;
        g_columns.pattern = Wide(Trim(*gadget));
        for (const auto& [name, field] : {std::pair<const char*, std::wstring*>{"siegetitle", &g_columns.titles[0]},
                                          {"rangedtitle", &g_columns.titles[1]},
                                          {"handtitle", &g_columns.titles[2]},
                                          {"rangeicon", &g_columns.rangeIcon},
                                          {"areaicon", &g_columns.areaIcon},
                                          {"rods", &g_columns.rods},
                                          {"ownnames", &g_columns.ownNames},
                                          {"bonuscolour", &g_columns.bonusColour}}) {
          if (const std::string* value = Attr(element, name)) {
            *field = Wide(Trim(*value));
          }
        }
      } else {
        g_big.on = true;
        g_big.pattern = Wide(Trim(*gadget));
      }
      g_big.keep = keepOnOverlap(element);
      if (const std::string* first = Attr(element, "first")) {
        g_big.first = std::atoi(first->c_str());
      }
      if (const std::string* count = Attr(element, "count")) {
        g_big.count = std::atoi(count->c_str());
      }
      if (const std::string* skip = Attr(element, "skip")) {
        static const struct { const char* name; std::uint32_t kind; } kKinds[] = {
            {"auto", kAuto}, {"name", kName}, {"hitpoints", kHitpoints}, {"grouphealth", kGroupHealth},
            {"resource", kResource}, {"gatherers", kGatherers}, {"rate", kRate}, {"speed", kSpeed},
            {"resists", kResists}, {"attacks", kAttack}, {"shownattacks", kShownAttack}, {"special", kSpecial},
            {"other", kOther}};
        g_big.skip = 0;
        for (const std::string& part : SplitList(*skip)) {
          bool known = false;
          for (const auto& kind : kKinds) {
            if (_stricmp(kind.name, part.c_str()) == 0) {
              g_big.skip |= kind.kind;
              known = true;
            }
          }
          if (!known) {
            uhc::Log(L"minUIStats: %ls: unknown skip kind %hs; ignored", g_file.c_str(), part.c_str());
          }
        }
      }
      g_big.count = g_big.count < 2 ? 2 : (g_big.count > 32 ? 32 : g_big.count);
      if (const std::string* stock = Attr(element, "stockrows")) {
        g_big.takeStock = _stricmp(Trim(*stock).c_str(), "take") == 0;
        if (!g_big.takeStock && _stricmp(Trim(*stock).c_str(), "keep") != 0) {
          uhc::Log(L"minUIStats: %ls: stockRows=\"%hs\" is not take or keep; keep used", g_file.c_str(), stock->c_str());
        }
      }
      if (const std::string* rof = Attr(element, "roficon")) {
        g_big.rofIcon = Wide(Trim(*rof));
      }
      if (const std::string* projectiles = Attr(element, "projectilesicon")) {
        g_big.projectilesIcon = Wide(Trim(*projectiles));
      }
      if (const std::string* from = Attr(element, "projectiles")) {
        g_projectilesData = _stricmp(Trim(*from).c_str(), "combat") != 0;
        if (g_projectilesData && _stricmp(Trim(*from).c_str(), "data") != 0) {
          uhc::Log(L"minUIStats: %ls: projectiles=\"%hs\" is not data or combat; data used", g_file.c_str(),
                   from->c_str());
        }
      }
      if (const std::string* zeros = Attr(element, "multiplierzeros")) {
        g_big.trimZeros = _stricmp(Trim(*zeros).c_str(), "keep") != 0;
        if (g_big.trimZeros && _stricmp(Trim(*zeros).c_str(), "drop") != 0) {
          uhc::Log(L"minUIStats: %ls: multiplierZeros=\"%hs\" is not drop or keep; drop used", g_file.c_str(),
                   zeros->c_str());
        }
      }
      if (const std::string* parentheses = Attr(element, "tipparentheses")) {
        g_big.unwrapIcons = _stricmp(Trim(*parentheses).c_str(), "keep") != 0;
        if (g_big.unwrapIcons && _stricmp(Trim(*parentheses).c_str(), "drop") != 0) {
          uhc::Log(L"minUIStats: %ls: tipParentheses=\"%hs\" is not drop or keep; drop used", g_file.c_str(),
                   parentheses->c_str());
        }
      }
      for (const auto& [name, field] : {std::pair<const char*, std::wstring*>{"roftip", &g_big.rofTip},
                                        {"projectilestip", &g_big.projectilesTip}}) {
        if (const std::string* tip = Attr(element, name)) {
          const std::wstring wide = Wide(*tip);
          const size_t at = wide.find(L"%s");
          if (!wide.empty() && (at == std::wstring::npos || wide.find(L'%', at + 2) != std::wstring::npos)) {
            uhc::Log(L"minUIStats: %ls: %hs=\"%hs\" needs one %%s (the number) and no other %%; the default used",
                     g_file.c_str(), name, tip->c_str());
          } else {
            *field = wide;  // empty: no such line
          }
        }
      }
      if (const std::string* abilities = Attr(element, "abilities")) {
        g_filterAbilities = _stricmp(Trim(*abilities).c_str(), "all") != 0;
      }
      continue;
    }
    uhc::Log(L"minUIStats: %ls: unknown element <%hs>; ignored", g_file.c_str(), element.tag.c_str());
  }
  for (Row& row : g_rows) {
    if (row.spill.empty()) {
      continue;
    }
    for (size_t j = 0; j < g_rows.size(); ++j) {
      if (&g_rows[j] != &row && _wcsicmp(g_rows[j].gadget.c_str(), row.spill.c_str()) == 0) {
        row.spillRow = static_cast<int>(j);
      }
    }
    if (row.spillRow < 0) {
      uhc::Log(L"minUIStats: %ls: spill=\"%ls\" is not the gadget of another row; ignored", g_file.c_str(),
               row.spill.c_str());
    }
  }
  return true;
}

// ---- The gadgets of the panel ----

struct Gadget {
  std::int32_t handle = 0;
  bool valid = false;
  bool shown = true;  // as far as the DLL knows: show and hide only on a change
  bool known = false;
  std::wstring text;
  std::uint32_t style = 0;
  std::wstring tip;
};

constexpr std::uint32_t kStockRows = 0x344;      // the selection panel's StackLabel0..2 handles (bind 0x9BB18F)
constexpr std::uint32_t kResourceLabel = 0x300;  // unitResourceLabel: shown, the attack rows start at StackLabel1

// A cell of the columns: a text gadget and the gadget its picture is drawn in.
struct Cell {
  Gadget text;
  Gadget icon;  // its `text` is the picture set last
};

struct Column {
  Gadget name;
  Gadget nameSmall;  // optional: for a title of two words or more that is too long for the name's line
  Gadget economyName;       // optional: an economy column's own title, as wide as the column
  Gadget economyNameSmall;  // the same in a smaller font
  Cell damage;
  Cell traits[kCells];
  Cell bonuses[kCells];
  std::vector<Cell> lines;  // <economyColumns>
};

struct PanelGadgets {
  char* panel = nullptr;
  std::int32_t typeNameHandle = 0;
  std::vector<Gadget> rows;  // g_rows order
  std::vector<Gadget> big;   // the bigPanelRows block, consecutive gadgets
  std::vector<std::int32_t> avoid;  // the <avoid> gadgets this layout has
  std::vector<Gadget> stock;        // StackLabel0..2 ([panel+344h+i*4]), written by the key with stockRows="take"
  std::vector<std::int32_t> labels; // the <stockLabel> gadgets, in g_labels order (0 when the layout lacks one)
  struct ReplaceState {
    int row = -1;                       // its index in g_rows, or -1
    std::vector<std::int32_t> stock;    // the original gadgets this layout has
    bool active = false;                // the row showed at the last full fill
  };
  std::vector<ReplaceState> replaces;  // in g_replaces order
  std::vector<Column> columns;         // <attackColumns>: kColumns, or none when the layout lacks one's name gadget
  std::vector<Cell> stats;             // <statColumn>
  std::vector<Cell> sides;             // its second cells, one per cell of `stats`, valid where the layout has one
  std::vector<Gadget> rods;            // <attackColumns rods>
  Gadget bigName, smallName, aside, asideSmall;  // <unitName>
  std::int32_t ownerColour = 0;        // <ownerColour>, or 0
  std::int32_t ownerBoard = 0;         // its board=, or 0
  std::int32_t nameStrip = 0;          // <unitName strip=>, or 0
  bool any = false;
  bool logged = false;  // the first fill with stack portraits in our rows' band was logged
};
PanelGadgets g_panel;

void* Manager() {
  const char* ui = *reinterpret_cast<const char* const*>(kUiManager);
  return ui == nullptr ? nullptr : Field<void*>(ui, 0x44);
}

std::int32_t Lookup(char* panel, const std::wstring& name) {
  BString text{nullptr};
  kBStringFromWide(&text, name.c_str());
  std::int32_t handle = 0;
  kGadgetByName(panel, &handle, &text, 1);
  kBStringFree(&text);
  return handle;
}

bool ValidHandle(std::int32_t handle) {
  return handle != *reinterpret_cast<const std::int32_t*>(kNoGadget) && handle != 0;
}

// The gadget object behind a handle, or null; the reference is released at once, as stock does.
void* GadgetObject(std::int32_t handle) {
  std::int32_t ref[2] = {0, 0};
  std::int32_t* result = kGadgetRef(ref, handle);
  void* gadget = reinterpret_cast<void*>(static_cast<std::intptr_t>(result[1]));
  if (gadget != nullptr) {
    kGadgetRelease(result[0]);
  }
  return gadget;
}

Gadget NamedGadget(char* panel, const std::wstring& name) {
  Gadget gadget;
  gadget.handle = Lookup(panel, name);
  gadget.valid = ValidHandle(gadget.handle);
  return gadget;
}

Cell NamedCell(char* panel, const std::wstring& name) {
  return {NamedGadget(panel, name), NamedGadget(panel, name + L"Icon")};
}

std::wstring Numbered(const std::wstring& pattern, int n) {
  std::wstring name = pattern;
  return name.replace(name.find(L"%d"), 2, std::to_wstring(n));
}

// Finds this panel's gadgets by name, once per panel (the panel's own type name handle tells a new panel at the
// same address).
void ResolvePanel(char* panel) {
  const std::int32_t typeName = Field<std::int32_t>(panel, 0x2E8);
  if (g_panel.panel == panel && g_panel.typeNameHandle == typeName) {
    return;
  }
  g_panel = PanelGadgets{};
  g_panel.panel = panel;
  g_panel.typeNameHandle = typeName;
  for (const Row& row : g_rows) {
    Gadget gadget;
    gadget.handle = Lookup(panel, row.gadget);
    gadget.valid = ValidHandle(gadget.handle);
    g_panel.any |= gadget.valid;
    g_panel.rows.push_back(gadget);
  }
  if (g_big.on) {
    for (int i = 0; i < g_big.count; ++i) {
      wchar_t name[160];
      swprintf_s(name, g_big.pattern.c_str(), g_big.first + i);
      Gadget gadget;
      gadget.handle = Lookup(panel, name);
      gadget.valid = ValidHandle(gadget.handle);
      if (!gadget.valid) {
        break;
      }
      g_panel.big.push_back(gadget);
    }
    g_panel.any |= !g_panel.big.empty();
  }
  if (g_columns.on) {
    for (int c = 0; c < kColumns; ++c) {
      const std::wstring base = Numbered(g_columns.pattern, c);
      Column column;
      column.name = NamedGadget(panel, base + L"Name");
      if (!column.name.valid) {
        g_panel.columns.clear();
        break;
      }
      column.nameSmall = NamedGadget(panel, base + L"NameSmall");
      column.damage = NamedCell(panel, base + L"Damage");
      for (int i = 0; i < kCells; ++i) {
        column.traits[i] = NamedCell(panel, base + L"Trait" + std::to_wstring(i));
        column.bonuses[i] = NamedCell(panel, base + L"Bonus" + std::to_wstring(i));
      }
      if (g_economy.on) {
        column.economyName = NamedGadget(panel, Numbered(g_economy.pattern, c) + L"Name");
        column.economyNameSmall = NamedGadget(panel, Numbered(g_economy.pattern, c) + L"NameSmall");
      }
      for (int i = 0; g_economy.on && i < g_economy.lines; ++i) {
        const Cell line = NamedCell(panel, Numbered(g_economy.pattern, c) + L"Line" + std::to_wstring(i));
        if (!line.text.valid) {
          break;
        }
        column.lines.push_back(line);
      }
      g_panel.columns.push_back(column);
    }
    g_panel.any |= !g_panel.columns.empty();
  }
  for (int i = 0; g_stats.on && i < g_stats.count; ++i) {
    const Cell cell = NamedCell(panel, Numbered(g_stats.pattern, i));
    if (!cell.text.valid) {
      break;
    }
    g_panel.stats.push_back(cell);
    g_panel.sides.push_back(g_stats.side.empty() ? Cell{} : NamedCell(panel, Numbered(g_stats.side, i)));
    g_panel.any = true;
  }
  if (!g_panel.columns.empty() && g_columns.rods.find(L"%d") != std::wstring::npos) {
    for (int i = 0; i < kColumns; ++i) {
      const Gadget rod = NamedGadget(panel, Numbered(g_columns.rods, i));
      if (!rod.valid) {
        break;
      }
      g_panel.rods.push_back(rod);
    }
  }
  if (g_name.on) {
    g_panel.bigName = NamedGadget(panel, g_name.big);
    for (const auto& [name, gadget] : {std::pair<const std::wstring*, Gadget*>{&g_name.small, &g_panel.smallName},
                                       {&g_name.aside, &g_panel.aside},
                                       {&g_name.asideSmall, &g_panel.asideSmall}}) {
      if (!name->empty()) {
        *gadget = NamedGadget(panel, *name);
        g_panel.any |= gadget->valid;
      }
    }
  }
  for (const auto& [name, handle] : {std::pair<const std::wstring*, std::int32_t*>{&g_ownerColour, &g_panel.ownerColour},
                                     {&g_ownerBoard, &g_panel.ownerBoard},
                                     {&g_name.strip, &g_panel.nameStrip}}) {
    const std::int32_t found = name->empty() ? 0 : Lookup(panel, *name);
    *handle = ValidHandle(found) ? found : 0;
  }
  for (const std::wstring& name : g_avoid) {
    const std::int32_t handle = Lookup(panel, name);
    if (ValidHandle(handle)) {
      g_panel.avoid.push_back(handle);
    }
  }
  if (g_big.takeStock) {
    for (int i = 0; i < 3; ++i) {
      Gadget gadget;
      gadget.handle = Field<std::int32_t>(panel, kStockRows + 4u * i);
      gadget.valid = ValidHandle(gadget.handle);
      g_panel.stock.push_back(gadget);
    }
  }
  for (const StockLabel& label : g_labels) {
    const std::int32_t handle = Lookup(panel, label.gadget);
    g_panel.labels.push_back(ValidHandle(handle) ? handle : 0);
  }
  for (const Replace& replace : g_replaces) {
    PanelGadgets::ReplaceState state;
    for (size_t i = 0; i < g_rows.size(); ++i) {
      if (_wcsicmp(g_rows[i].gadget.c_str(), replace.row.c_str()) == 0 && g_panel.rows[i].valid) {
        state.row = static_cast<int>(i);
      }
    }
    for (const std::wstring& name : replace.stock) {
      const std::int32_t handle = Lookup(panel, name);
      if (ValidHandle(handle)) {
        state.stock.push_back(handle);
      }
    }
    g_panel.replaces.push_back(state);
  }
  int rows = 0;
  for (const Gadget& g : g_panel.rows) {
    rows += g.valid ? 1 : 0;
  }
  uhc::Log(L"minUIStats: panel %p: %d of %u row gadgets, %u big panel row gadgets, %u attack columns, %u stat cells",
           panel, rows, static_cast<unsigned>(g_panel.rows.size()), static_cast<unsigned>(g_panel.big.size()),
           static_cast<unsigned>(g_panel.columns.size()), static_cast<unsigned>(g_panel.stats.size()));
}

void SetVisible(Gadget* gadget, bool visible) {
  void* manager = Manager();
  if (manager == nullptr || (gadget->known && gadget->shown == visible)) {
    return;
  }
  (visible ? kGadgetShow : kGadgetHide)(manager, gadget->handle);
  gadget->shown = visible;
  gadget->known = true;
}

// Writes the gadget's text (and style, when not 0, and help text) only when they changed.
void SetText(Gadget* gadget, const std::wstring& text, std::uint32_t style, const std::wstring& tip) {
  if (gadget->text == text && gadget->style == style && gadget->tip == tip && !gadget->text.empty()) {
    SetVisible(gadget, true);
    return;
  }
  void* object = GadgetObject(gadget->handle);
  if (object == nullptr) {
    return;
  }
  BString value{nullptr};
  kBStringFromWide(&value, text.c_str());
  if (style != 0) {
    VirtualAt<void(__thiscall*)(void*, std::uint32_t)>(object, 0x84)(object, style);
  }
  VirtualAt<void(__thiscall*)(void*, const BString*)>(object, 0x80)(object, &value);
  VirtualAt<void(__thiscall*)(void*)>(object, 0x54)(object);
  kBStringFree(&value);
  BString help{nullptr};
  kBStringFromWide(&help, tip.c_str());
  kBStringSet(reinterpret_cast<BString*>(static_cast<char*>(object) + kGadgetTip), &help);
  kBStringFree(&help);
  gadget->text = text;
  gadget->style = style;
  gadget->tip = tip;
  SetVisible(gadget, true);
}

void Hide(Gadget* gadget) {
  gadget->text.clear();
  SetVisible(gadget, false);
}

using SetTextureFn = void(__thiscall*)(void* gadget, const BString* path);
const auto kSetTexture = reinterpret_cast<SetTextureFn>(0x00638823);  // a new background drawable with that texture
constexpr std::uint32_t kGadgetBackground = 0x58;  // the background drawable (0x593B58 stores it)

// Shows a picture in a gadget: a texture path, or "TextureID(n)", the way the panels' own icon markup names a texture
// the engine loaded: then the drawable gets it by number, its vtable +78h (texture, -1), what the setter by path
// (+7Ch, 0x638883) ends in.
void SetPicture(Gadget* gadget, const std::wstring& picture, const std::wstring& tip) {
  if (!gadget->valid || picture.empty()) {
    return;
  }
  if (gadget->text != picture || gadget->tip != tip) {
    // GadgetObject asks for a text gadget: a picture's gadget is of the plain type.
    void* object = uhc::ui::Gadget(gadget->handle, uhc::ui::kAnyGadget);
    if (object == nullptr) {
      return;
    }
    if (gadget->text != picture) {
      static const std::wstring kById = L"TextureID(";
      const bool byId = picture.compare(0, kById.size(), kById) == 0;
      BString path{nullptr};
      kBStringFromWide(&path, byId ? L"ui\\ingame\\stat_icon_attack" : picture.c_str());
      // The layout's own drawable keeps its place and size: only its texture changes. A gadget the layout gave no
      // background gets a new one (0x638823).
      void* drawable = Field<void*>(object, kGadgetBackground);
      if (drawable == nullptr) {
        kSetTexture(object, &path);
        drawable = Field<void*>(object, kGadgetBackground);
      } else if (!byId) {
        VirtualAt<void(__thiscall*)(void*, const BString*, std::int32_t)>(drawable, 0x7C)(drawable, &path, -1);
      }
      if (byId && drawable != nullptr) {
        VirtualAt<void(__thiscall*)(void*, std::int32_t, std::int32_t)>(drawable, 0x78)(
            drawable, _wtoi(picture.c_str() + kById.size()), -1);
      }
      kBStringFree(&path);
    }
    BString help{nullptr};
    kBStringFromWide(&help, tip.c_str());
    kBStringSet(reinterpret_cast<BString*>(static_cast<char*>(object) + kGadgetTip), &help);
    kBStringFree(&help);
    gadget->text = picture;
    gadget->tip = tip;
  }
  SetVisible(gadget, true);
}

void SetCell(Cell* cell, const std::wstring& picture, const std::wstring& text, const std::wstring& tip) {
  if (cell->text.valid) {
    SetText(&cell->text, text, 0, tip);
  }
  SetPicture(&cell->icon, picture, tip);
}

void HideCell(Cell* cell) {
  if (cell->text.valid) {
    Hide(&cell->text);
  }
  if (cell->icon.valid) {
    SetVisible(&cell->icon, false);  // its picture stays set
  }
}

// A gadget the panel's own fill writes and shows each time (the original attack rows and labels): what the DLL
// knows of it is stale after every fill, so it is written again as if new.
void ForceText(Gadget* gadget, const std::wstring& text, std::uint32_t style, const std::wstring& tip) {
  gadget->text.clear();
  gadget->known = false;
  SetText(gadget, text, style, tip);
}

void ForceHide(Gadget* gadget) {
  gadget->known = false;
  Hide(gadget);
}

// A label of the original panel: only its text (and help text when one is given), not whether it shows.
void WriteLabel(std::int32_t handle, const std::wstring& text, const std::wstring& tip) {
  void* object = GadgetObject(handle);
  if (object == nullptr) {
    return;
  }
  BString value{nullptr};
  kBStringFromWide(&value, text.c_str());
  VirtualAt<void(__thiscall*)(void*, const BString*)>(object, 0x80)(object, &value);
  VirtualAt<void(__thiscall*)(void*)>(object, 0x54)(object);
  kBStringFree(&value);
  if (!tip.empty()) {
    BString help{nullptr};
    kBStringFromWide(&help, tip.c_str());
    kBStringSet(reinterpret_cast<BString*>(static_cast<char*>(object) + kGadgetTip), &help);
    kBStringFree(&help);
  }
}

// ---- The stack portraits and the <avoid> gadgets: where a row must not be drawn ----

// A gadget's rectangle in screen pixels: its top left point at +28h ({x, y} as fractions of the screen, then
// {x, y} in pixels at +30h / +34h) and its bottom right one at +38h (+40h / +44h), as 0x44B9D8 and the stack
// layout 0x4C8F49 read them. Every gadget of the screen uses the same space, whatever its parent.
struct Box {
  std::int32_t left = 0, top = 0, right = 0, bottom = 0;
  float screenHeight = 0.0f;  // the screen's height in pixels, from the gadget's top as pixels and as a fraction
};

// Any gadget behind a handle, buttons included (0x404296: the lookup 0x40423C with type mask 0; GadgetObject's
// 0x44900A asks for mask 10h, which a button does not have), released at once as the stack layout does (0x40431B).
using GadgetAnyFn = void*(__cdecl*)(std::int32_t handle);
const auto kGadgetAny = reinterpret_cast<GadgetAnyFn>(0x00404296);

bool g_anyLookup = false;  // 0x404296 holds the stock bytes

const char* AnyGadget(std::int32_t handle) {
  if (!g_anyLookup) {
    return nullptr;
  }
  void* object = kGadgetAny(handle);
  if (object != nullptr) {
    kGadgetRelease(handle);
  }
  return static_cast<const char*>(object);
}

bool GadgetBox(std::int32_t handle, Box* out) {
  if (!ValidHandle(handle)) {
    return false;
  }
  const char* object = AnyGadget(handle);
  if (object == nullptr) {
    return false;
  }
  *out = {Field<std::int32_t>(object, 0x30), Field<std::int32_t>(object, 0x34), Field<std::int32_t>(object, 0x40),
          Field<std::int32_t>(object, 0x44)};
  const float fy = Field<float>(object, 0x2C);  // the top as a fraction of the screen
  out->screenHeight = fy > 0.01f ? static_cast<float>(out->top) / fy : 0.0f;
  return out->right > out->left && out->bottom > out->top;
}

// About how wide one character of the panel's text font is, in pixels: the font follows the screen's height, not the
// gadget's (measured at 1920 x 1080: 38 characters and two icons, an icon counting as two, in 210 px, 4.9 px each).
// Below 1080 lines it does not shrink with it: at 1024 x 768 an attack row is as wide in pixels as at 1920 x 1080
// (an Escopetero's ranged row, 61 characters in 314 px, 5.1 px each).
float CharPixelsAt(float screenHeight) {
  return screenHeight > 0.0f ? 0.00452f * (std::max)(screenHeight, 1080.0f) : 0.217f * 23.0f;
}

float CharPixels(const Box& box) { return CharPixelsAt(box.screenHeight); }

// Shown, as the base show (0x447BBC) tests it before doing nothing: flag bits 0 and 1 of [gadget+0A4h] set, bit 7
// clear.
bool GadgetShown(std::int32_t handle) {
  if (!ValidHandle(handle)) {
    return false;
  }
  const char* object = AnyGadget(handle);
  const std::uint8_t flags = object == nullptr ? 0 : Field<std::uint8_t>(object, 0xA4);
  return (flags & 0x03) == 0x03 && (flags & 0x80) == 0;
}

constexpr std::uint32_t kStackPlaced = 0x2CC;     // the buttons the stack fill placed this fill {data, count}
constexpr std::uint32_t kStackBigIndex = 0x36C;   // the index of the current stack's Big0 in that list, or -1
constexpr std::uint32_t kStackBigBack = 0x324;    // unitStackButtonBigBackground
constexpr int kMaxStackButtons = 16;              // 9 small + Big0 in the stock fill

struct Blockers {
  std::vector<Box> stack;  // the portraits the panel shows now
  std::vector<Box> avoid;  // the <avoid> gadgets shown now
};

// The stack portraits as the selection panel's fill placed them earlier in this same fill (0x4C940E: the list
// [panel+2CCh] emptied, then one button per stack, at most 9; 0x4C8F49 centred them in buttonArea and showed
// them, with the big background around the current one), and the <avoid> gadgets that are shown.
void CollectBlockers(const char* panel, Blockers* out) {
  out->stack.clear();
  out->avoid.clear();
  if (g_stackReads) {
    const std::int32_t* placed = Field<const std::int32_t*>(panel, kStackPlaced);
    const std::int32_t count = Field<std::int32_t>(panel, kStackPlaced + 4);
    for (std::int32_t i = 0; placed != nullptr && i < count && i < kMaxStackButtons; ++i) {
      Box box;
      if (GadgetBox(placed[i], &box)) {
        out->stack.push_back(box);
      }
    }
    const std::int32_t big = Field<std::int32_t>(panel, kStackBigIndex);
    Box box;
    if (big >= 0 && big < count && GadgetBox(Field<std::int32_t>(panel, kStackBigBack), &box)) {
      out->stack.push_back(box);
    }
  }
  for (const std::int32_t handle : g_panel.avoid) {
    Box box;
    if (GadgetShown(handle) && GadgetBox(handle, &box)) {
      out->avoid.push_back(box);
    }
  }
}

// A portrait is an image that fills its rectangle: any common pixel blocks the row. A text gadget's rectangle is
// padded (the stock ones overlap each other by a few pixels): it blocks only a row it covers over more than half
// the row's height.
bool Blocked(const Gadget& gadget, const Blockers& blockers) {
  if (blockers.stack.empty() && blockers.avoid.empty()) {
    return false;
  }
  Box own;
  if (!GadgetBox(gadget.handle, &own)) {
    return false;
  }
  auto across = [&](const Box& other) {
    return (std::min)(own.right, other.right) - (std::max)(own.left, other.left);
  };
  auto down = [&](const Box& other) {
    return (std::min)(own.bottom, other.bottom) - (std::max)(own.top, other.top);
  };
  for (const Box& box : blockers.stack) {
    if (across(box) > 0 && down(box) > 0) {
      return true;
    }
  }
  for (const Box& box : blockers.avoid) {
    if (across(box) > 0 && 2 * down(box) > own.bottom - own.top) {
      return true;
    }
  }
  return false;
}

// Once per panel, the first time the portraits cover one of our rows: where they are, for the log.
void LogBlocked(const Blockers& blockers, const std::wstring& names) {
  if (g_panel.logged) {
    return;
  }
  g_panel.logged = true;
  std::wstring boxes;
  for (const Box& box : blockers.stack) {
    wchar_t text[64];
    swprintf_s(text, L" %d,%d-%d,%d", box.left, box.top, box.right, box.bottom);
    boxes += text;
  }
  uhc::Log(L"minUIStats: %u stack portraits (px%ls) and %u avoid gadgets shown; hidden for them:%ls",
           static_cast<unsigned>(blockers.stack.size()), boxes.c_str(), static_cast<unsigned>(blockers.avoid.size()),
           names.c_str());
}

// ---- The mirrored stat panel rows ----

struct StatRow {
  std::uint32_t labelStyle = 0;
  std::wstring label;
  std::wstring value;
  std::wstring tip;
  bool labelSet = false;
  bool valueSet = false;
  const char* action = nullptr;  // an attack row matched with its action (MarkAttacks)
  size_t compactEnd = std::wstring::npos;  // an attack row: the end of its damage, ROF and projectiles (MarkAttacks)
};

constexpr int kVtableSlots = 128;
void* g_stageLabel = nullptr;
void* g_stageValue = nullptr;
StatRow g_current;
std::vector<StatRow> g_stat;
void* g_vtableCopy[kVtableSlots];
const void* g_vtableOf = nullptr;

std::wstring BStringText(const void* field) {
  const wchar_t* text = *reinterpret_cast<const wchar_t* const*>(field);
  return text == nullptr ? std::wstring() : std::wstring(text);
}

void FinishRow() {
  if (!g_current.labelSet && !g_current.valueSet) {
    return;
  }
  g_current.tip = BStringText(static_cast<char*>(g_stageLabel) + kGadgetTip);
  g_stat.push_back(g_current);
  g_current = StatRow{};
}

// The staging gadgets' vtable entries while the fill runs (thiscall: ECX = the gadget, the callee pops the
// arguments, as __fastcall with the EDX slot unused does).
void __fastcall RecordStyle(void* gadget, void*, std::uint32_t style) {
  if (gadget == g_stageLabel) {
    if (g_current.labelSet || g_current.valueSet) {
      FinishRow();
    }
    g_current.labelStyle = style;
  }
}

void __fastcall RecordText(void* gadget, void*, const BString* text) {
  const std::wstring copy = text == nullptr || text->text == nullptr ? std::wstring() : std::wstring(text->text);
  if (gadget == g_stageLabel) {
    if (g_current.labelSet) {
      FinishRow();
    }
    g_current.label = copy;
    g_current.labelSet = true;
  } else if (gadget == g_stageValue) {
    g_current.value = copy;
    g_current.valueSet = true;
  }
}

void __fastcall RecordRefresh(void*, void*) {}
void __fastcall RecordShow(void*, void*, std::int32_t) {}

// The fill's rows for the selection, as the normal interface's stat panel would show them; false if it could not
// run. The fill writes row i into the gadgets of handles [panel+174h+i*4] / [panel+198h+i*4] and reads nothing
// else of its panel; here every row points to the same two staging gadgets, whose text, style, refresh and
// show calls are recorded instead of done while it runs.
bool MirrorStatRows(const char* selection) {
  std::int32_t staging[2];
  if (g_panel.big.size() >= 2) {
    staging[0] = g_panel.big[0].handle;
    staging[1] = g_panel.big[1].handle;
  } else if (g_panel.columns.size() >= 2) {
    staging[0] = g_panel.columns[0].name.handle;
    staging[1] = g_panel.columns[1].name.handle;
  } else {
    return false;
  }
  void* label = GadgetObject(staging[0]);
  void* value = GadgetObject(staging[1]);
  if (label == nullptr || value == nullptr || label == value) {
    return false;
  }
  const void* vtable = *static_cast<void**>(label);
  if (vtable != *static_cast<void**>(value)) {
    return false;
  }
  if (g_vtableOf != vtable) {
    std::memcpy(g_vtableCopy, vtable, sizeof(g_vtableCopy));
    g_vtableCopy[0x54 / 4] = reinterpret_cast<void*>(&RecordRefresh);
    g_vtableCopy[0x58 / 4] = reinterpret_cast<void*>(&RecordShow);
    g_vtableCopy[0x80 / 4] = reinterpret_cast<void*>(&RecordText);
    g_vtableCopy[0x84 / 4] = reinterpret_cast<void*>(&RecordStyle);
    g_vtableOf = vtable;
  }
  char panel[kStatRowValues + 4 * kStatRows] = {};
  for (int i = 0; i < kStatRows; ++i) {
    *reinterpret_cast<std::int32_t*>(panel + kStatRowLabels + 4 * i) = staging[0];
    *reinterpret_cast<std::int32_t*>(panel + kStatRowValues + 4 * i) = staging[1];
  }
  // The staging gadgets' help texts, which the fill overwrites, are put back after.
  const std::wstring labelTip = BStringText(static_cast<char*>(label) + kGadgetTip);
  const std::wstring valueTip = BStringText(static_cast<char*>(value) + kGadgetTip);
  g_stageLabel = label;
  g_stageValue = value;
  g_current = StatRow{};
  g_stat.clear();
  *static_cast<const void**>(label) = g_vtableCopy;
  *static_cast<const void**>(value) = g_vtableCopy;
  g_uhcMinUiForceFill = 1;
  kStatFill(panel, selection);
  g_uhcMinUiForceFill = 0;
  FinishRow();
  *static_cast<const void**>(label) = vtable;
  *static_cast<const void**>(value) = vtable;
  for (const auto& [object, tip] : {std::pair<void*, const std::wstring*>{label, &labelTip}, {value, &valueTip}}) {
    BString help{nullptr};
    kBStringFromWide(&help, tip->c_str());
    kBStringSet(reinterpret_cast<BString*>(static_cast<char*>(object) + kGadgetTip), &help);
    kBStringFree(&help);
  }
  g_stageLabel = g_stageValue = nullptr;
  return true;
}

struct KindStrings {
  std::wstring hitpoints, speed, resists, gatherers;
  bool loaded = false;
} g_strings;

void LoadKindStrings() {
  if (g_strings.loaded) {
    return;
  }
  g_strings.hitpoints = StringById(24320);  // "Hitpoints:" (0x4D750E)
  g_strings.speed = StringById(24323);      // "Speed:" (0x69B21C)
  g_strings.resists = StringById(35758);    // "Resists:" (0x69B3DF)
  g_strings.gatherers = StringById(34986);  // "Gatherers:" (0x69AED2)
  g_strings.loaded = !g_strings.hitpoints.empty();
}

std::uint32_t Classify(const StatRow& row, size_t index) {
  if (index == 0) {
    return kName;
  }
  if (row.labelStyle == kAttackStyle) {
    return kAttack;
  }
  if (row.label == g_strings.hitpoints) {
    return kHitpoints;
  }
  if (row.label == g_strings.speed) {
    return kSpeed;
  }
  if (row.label == g_strings.resists) {
    return kResists;
  }
  if (row.label == g_strings.gatherers) {
    return kGatherers;
  }
  if (row.label == L"Group Health") {  // a literal in the exe (0xC36838)
    return kGroupHealth;
  }
  if (row.value.size() >= 2 && row.value.compare(row.value.size() - 2, 2, L"/s") == 0) {
    return kRate;
  }
  if (row.label.find(L"<icon=\"(32)") != std::wstring::npos) {
    return kResource;  // "%s (<icon="(32)(%S)">):" with a held amount
  }
  return kOther;
}

// The stat panel fill stops at its 9th row (0x4D7957: cmp ebx,9 / jge): a unit with more attacks than rows left
// loses the last ones. They are added after the fill's last attack row, from the same list (0x487EEE, every action
// it gives, as the fill writes a row for each) and in the fill's own format (AttackRow).
void AddOverflowAttacks(const char* unit, std::vector<std::uint32_t>* kinds, size_t* lastAttack) {
  if (!g_attackReads || unit == nullptr || g_stat.size() < static_cast<size_t>(kStatRows)) {
    return;
  }
  size_t written = 0;
  for (const std::uint32_t kind : *kinds) {
    written += kind == kAttack ? 1 : 0;
  }
  const std::vector<const char*> actions = Attacks(unit, true, false);  // as the fill lists them; MarkAttacks filters
  size_t at = *lastAttack;
  for (size_t i = written; i < actions.size() && i < 32; ++i) {
    StatRow row;
    if (!AttackRow(unit, actions[i], &row.label, &row.value)) {
      break;
    }
    row.labelStyle = kAttackStyle;
    row.labelSet = row.valueSet = true;
    g_stat.insert(g_stat.begin() + static_cast<std::ptrdiff_t>(at), row);
    kinds->insert(kinds->begin() + static_cast<std::ptrdiff_t>(at), kAttack);
    *lastAttack = ++at;
  }
}

// The text without its markup (<icon=...> and the like).
std::wstring StripMarkup(const std::wstring& text) {
  std::wstring out;
  bool tag = false;
  for (const wchar_t c : text) {
    if (c == L'<') {
      tag = true;
    } else if (c == L'>') {
      tag = false;
    } else if (!tag) {
      out += c;
    }
  }
  return out;
}

// Characters on screen, an icon counting as the characters its width takes (IconSize + 1 pixels: 17 px, about three
// and a half characters, at 1920 x 1080).
size_t VisibleLength(const std::wstring& text) {
  size_t icons = 0;
  for (size_t at = text.find(L"<icon"); at != std::wstring::npos; at = text.find(L"<icon", at + 1)) {
    ++icons;
  }
  const float perIcon = static_cast<float>(IconSize() + 1) / CharPixelsAt(static_cast<float>(ScreenHeight()));
  return StripMarkup(text).size() + static_cast<size_t>(std::ceil(perIcon * static_cast<float>(icons)));
}

// About how many characters of the stat font fit one line of the gadget (CharPixels, with 10 % to spare).
size_t LineBudget(const Gadget& gadget) {
  Box box;
  if (!GadgetBox(gadget.handle, &box) || box.bottom <= box.top) {
    return 30;
  }
  return static_cast<size_t>(0.9f * static_cast<float>(box.right - box.left) / CharPixels(box));
}

// A row in short form, for the last gadget when the rows outnumber the gadgets: an attack's name and damage (its
// value up to the first icon), any other row's label and value. With `withRof`, an attack keeps what MarkAttacks put
// after its damage too (its ROF and projectiles), which a row too long for its column shows when that fits.
std::wstring Compact(const StatRow& row, bool withRof = false) {
  if (row.labelStyle != kAttackStyle) {
    return row.value.empty() ? row.label : row.label + L" " + row.value;
  }
  const size_t icon = row.value.find(L'>');
  std::wstring name = row.label;
  if (!name.empty() && name.back() == L':') {
    name.pop_back();
  }
  if (withRof && row.compactEnd != std::wstring::npos && row.compactEnd <= row.value.size()) {
    return name + L" " + row.value.substr(0, row.compactEnd);
  }
  return name + L" " + (icon == std::wstring::npos ? row.value : row.value.substr(0, icon + 1));
}

// Every icon of a row at the minimized panel's icon size: the stat panel fill writes "(16)" icons (0xBA2100), the
// minimized block "(10)" ones (0xC36508), and both kinds of rows share the panel.
std::wstring NormaliseIcons(const std::wstring& text) {
  static const std::wstring kOpen = L"<icon=\"(";
  std::wstring out = text;
  for (size_t at = out.find(kOpen); at != std::wstring::npos; at = out.find(kOpen, at + 1)) {
    const size_t start = at + kOpen.size();
    const size_t close = out.find(L')', start);
    if (close == std::wstring::npos) {
      break;
    }
    out.replace(start, close - start, std::to_wstring(IconSize()));
  }
  return out;
}

// The multipliers of a text without the zeros that end their decimals: "1.50x" is "1.5x", "2.00x" is "2x", "1.25x"
// stays (a number with a decimal point right before an x or X that ends a word, as the rows' ", %.2fx <icon>" and the
// help text's "%1.2fX Bonus Damage" write them).
std::wstring TrimMultipliers(const std::wstring& text) {
  std::wstring out;
  out.reserve(text.size());
  for (size_t i = 0; i < text.size(); ++i) {
    const wchar_t c = text[i];
    const bool endsWord = i + 1 == text.size() || text[i + 1] == L' ' || text[i + 1] == L'<';
    if ((c == L'x' || c == L'X') && endsWord && !out.empty() && iswdigit(out.back())) {
      size_t digits = out.size();
      while (digits > 0 && iswdigit(out[digits - 1])) {
        --digits;
      }
      if (digits >= 2 && out[digits - 1] == L'.' && iswdigit(out[digits - 2])) {
        size_t end = out.size();
        while (end > digits && out[end - 1] == L'0') {
          --end;
        }
        out.erase(end == digits ? digits - 1 : end);
      }
    }
    out += c;
  }
  return out;
}

// One help text line of the key: `format` with the number for its %s, then " <icon>" (no parentheses).
std::wstring TipLine(const std::wstring& format, const std::wstring& number, const std::wstring& icon) {
  const size_t at = format.find(L"%s");
  if (format.empty() || at == std::wstring::npos) {
    return L"";
  }
  std::wstring line = ExpandStrings(format.substr(0, at) + number + format.substr(at + 2));
  if (!icon.empty()) {
    line += L" <icon=\"(16)(" + icon + L")\">";
  }
  return line;
}

// A help text without the parentheses around its icons, nor around the name right after an icon: the game's lines
// "11 <icon> (Ranged) Damage" (string 42226, "%1s (%2s) Damage"), "1.5X Bonus Damage against <icon> (<color>Maneuver
// Unit</color>)" (42229 and 42230, "... against %2s (%3s)") and "Resists 20% of Ranged (<icon>) Damage" (42223) read
// "11 <icon> Ranged Damage", "... against <icon> Maneuver Unit" and "... of Ranged <icon> Damage". A pair is removed
// only when it holds no other parenthesis and does not run past the line (the next "<ttf>").
std::wstring UnwrapIcons(const std::wstring& text) {
  static const std::wstring kOpen = L"<icon=\"";
  std::wstring out = text;
  for (size_t at = out.find(kOpen); at != std::wstring::npos; at = out.find(kOpen, at + 1)) {
    const size_t end = out.find(L"\">", at);
    if (end == std::wstring::npos) {
      break;
    }
    const size_t after = end + 2;
    size_t before = at;  // "(<icon>)": the icon alone in its pair
    while (before > 0 && out[before - 1] == L' ') {
      --before;
    }
    size_t close = after;
    while (close < out.size() && out[close] == L' ') {
      ++close;
    }
    if (before > 0 && out[before - 1] == L'(' && close < out.size() && out[close] == L')') {
      out.erase(close, 1);
      out.erase(before - 1, 1);
      at = before - 1;
      continue;
    }
    if (close < out.size() && close > after && out[close] == L'(') {  // "<icon> (name)": the name after the icon
      const size_t shut = out.find(L')', close + 1);
      const size_t line = out.find(L"<ttf>", close + 1);
      const size_t nested = out.find(L'(', close + 1);
      if (shut != std::wstring::npos && (line == std::wstring::npos || shut < line) &&
          (nested == std::wstring::npos || nested > shut)) {
        out.erase(shut, 1);
        out.erase(close, 1);
      }
    }
  }
  return out;
}

// What starts each bulleted line of a help text the fill builds: 0x4C5076(text, line, 1, 0) puts "<ttf><ttb>" before
// the line (0x4C50B0); with its fourth argument 1, "<ttf><ttr>" (0x4C8F35), a red line; with both 0, "<ttf><tti>".
const std::wstring kTipLine = L"<ttf><ttb>";

// The attack rows of the fill (and the ones AddOverflowAttacks added), matched in order with the attack list they
// come from (0x487EEE, every listed action, as the fill writes one row per action): a row of an ability action the
// unit cannot use is dropped (ActionEnabled), the others get the minimized panel's icon size and, with rofIcon,
// the action's ROF after the damage: "Ranged ATK:  23 <ranged> 3 <rof> 12 <range>, 3x <cavalry>", and with
// projectilesIcon the projectiles it fires before its reload after that, when above 1 ("4 <cylinder>"); their help
// text gets the same two numbers as lines of their own. The row's label must be the action's name; at the first
// that is not, the matching stops (rows left as written, less the multipliers' zeros).
void MarkAttacks(const char* unit, std::vector<std::uint32_t>* kinds) {
  const std::vector<const char*> actions = Attacks(unit, true, false);
  const float speed = uhc::unitinfo::AttackSpeed(unit) * uhc::unitinfo::PassiveAttackRate(unit);
  size_t next = 0;
  for (size_t i = 0; i < g_stat.size(); ++i) {
    if ((*kinds)[i] != kAttack) {
      continue;
    }
    StatRow& row = g_stat[i];
    row.value = NormaliseIcons(row.value);
    if (g_big.trimZeros) {
      row.value = TrimMultipliers(row.value);
      row.tip = TrimMultipliers(row.tip);
    }
    if (g_big.unwrapIcons) {
      row.tip = UnwrapIcons(row.tip);
    }
    const std::wstring shown = StripMarkup(row.label);
    if (shown.find_first_not_of(L" :") == std::wstring::npos) {
      (*kinds)[i] = kDropped;  // nothing to read: a blank line in the panel
    }
    if (next >= actions.size()) {
      break;
    }
    const char* action = actions[next++];
    const std::wstring name = ActionDisplayName(action);
    if (row.label != name + L":") {
      break;
    }
    if (name.empty() || !ActionEnabled(unit, action)) {  // a nameless action's row is a blank line
      (*kinds)[i] = kDropped;
      continue;
    }
    row.action = action;
    const float rof = static_cast<float>(Field<std::int32_t>(action, 0x34)) / 1000.0f / speed;
    const size_t icon = row.value.find(L"\">");
    if (icon == std::wstring::npos) {
      continue;
    }
    wchar_t size[16];
    swprintf_s(size, L"(%d)", IconSize());
    size_t at = icon + 2;  // after the damage and its icon
    std::wstring tipLines;
    if (!g_big.rofIcon.empty() && rof > 0.0f) {
      const std::wstring text = L" " + Number(rof) + L" <icon=\"" + size + L"(" + g_big.rofIcon + L")\">";
      row.value.insert(at, text);
      at += text.size();
      const std::wstring line = TipLine(g_big.rofTip, Number(rof), g_big.rofIcon);
      tipLines += line.empty() ? L"" : kTipLine + line;
    }
    const int projectiles = g_big.projectilesIcon.empty() ? 1 : ProjectilesPerReload(unit, action);
    if (projectiles > 1) {
      const std::wstring text =
          L" " + std::to_wstring(projectiles) + L" <icon=\"" + size + L"(" + g_big.projectilesIcon + L")\">";
      row.value.insert(at, text);
      at += text.size();
      const std::wstring line = TipLine(g_big.projectilesTip, std::to_wstring(projectiles), g_big.projectilesIcon);
      tipLines += line.empty() ? L"" : kTipLine + line;
    }
    row.compactEnd = at;
    if (!tipLines.empty()) {
      // After the game's first bulleted line (the damage), as the numbers follow the damage in the row; at the end
      // when the help text has no such line.
      const size_t first = row.tip.find(kTipLine);
      const size_t next = first == std::wstring::npos ? first : row.tip.find(L"<ttf>", first + kTipLine.size());
      if (next == std::wstring::npos) {
        row.tip += tipLines;
      } else {
        row.tip.insert(next, tipLines);
      }
    }
  }
}

// What the key writes into the original attack rows this fill (stockRows="take"), written again after each fill of
// the panel, which rewrites them, until the next selection change or refresh.
struct StockWrite {
  bool show = false;
  std::wstring text;
  std::uint32_t style = 0;
  std::wstring tip;
};
std::vector<StockWrite> g_stockPlan;

void ApplyStockPlan() {
  for (size_t i = 0; i < g_stockPlan.size() && i < g_panel.stock.size(); ++i) {
    Gadget& gadget = g_panel.stock[i];
    if (!gadget.valid) {
      continue;
    }
    if (g_stockPlan[i].show) {
      ForceText(&gadget, g_stockPlan[i].text, g_stockPlan[i].style, g_stockPlan[i].tip);
    } else {
      ForceHide(&gadget);
    }
  }
}

constexpr std::uint32_t kResistsValue = 0x2FC;  // the selection panel's unitResistsValue handle

// The minimized block's resists value is the stock armor as "%.2f %s" (0x698C41..): "0.30 <ranged>". The key writes
// it as the armor items do, a percent stuck to the value, and with multiarmor (a proto with an armor per damage type)
// every armor above 0: "30% <hand>  20% <ranged>". Another DLL's armor text there (g_armorOther) is left as it is.
void ApplyResists(const char* unit) {
  unsigned char types[8];
  float values[8];
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  const std::int32_t handle = Field<std::int32_t>(g_panel.panel, kResistsValue);
  if (g_armorOther || proto == nullptr || !ValidHandle(handle) || !GadgetShown(handle)) {
    return;
  }
  int n = uhc::unitinfo::Armors(proto, types, values, 8);
  if (n == 0) {  // no multiarmor, or no armor above 0: the stock armor, as the game shows it
    types[0] = Field<std::uint8_t>(proto, 0x1D3);
    values[0] = Field<float>(proto, 0xC4);
    n = 1;
  }
  std::vector<std::pair<unsigned char, float>> armors;
  for (int i = 0; i < n; ++i) {
    armors.emplace_back(types[i], values[i]);
  }
  std::sort(armors.begin(), armors.end());  // by damage type: hand, ranged, siege, then the mod's own
  std::wstring text;
  for (const auto& [type, armor] : armors) {
    text += (text.empty() ? L"" : L"  ") + Percent(armor) + TypeIcon(type);
  }
  WriteLabel(handle, text, L"");
}

// <replace>: the original gadgets of a row the key shows are hidden again after the panel's own fill showed them.
void ApplyReplaces() {
  void* manager = Manager();
  if (manager == nullptr) {
    return;
  }
  for (const auto& state : g_panel.replaces) {
    if (state.active) {
      for (const std::int32_t handle : state.stock) {
        kGadgetHide(manager, handle);
      }
    }
  }
}

// The <stockLabel> texts, while the original panel shows those labels.
void ApplyStockLabels(const char* unit) {
  ApplyResists(unit);
  for (size_t i = 0; i < g_labels.size() && i < g_panel.labels.size(); ++i) {
    if (g_panel.labels[i] != 0 && GadgetShown(g_panel.labels[i])) {
      std::wstring tip = g_labels[i].tip;
      if (!tip.empty() && tip[0] == L'\x01') {
        tip = StringById(_wtoi(tip.c_str() + 1));
        while (!tip.empty() && (tip.back() == L':' || tip.back() == L' ')) {
          tip.pop_back();
        }
      }
      WriteLabel(g_panel.labels[i], ExpandStrings(g_labels[i].text), ExpandStrings(tip));
    }
  }
}

// An original attack row (its gadget spans the panel to its right edge) too long for its line: the multipliers at its
// end go, last first, until it fits, and " (+N)" says how many; the help text lists them all. At 1920 x 1080 every
// row tested fits; at 1024 x 768 the font is relatively wider and an Escopetero's three multipliers reach the edge.
std::wstring FitMultipliers(const std::wstring& text, const Gadget& gadget) {
  Box box;
  if (!GadgetBox(gadget.handle, &box) || box.right <= box.left) {
    return text;
  }
  const size_t budget = static_cast<size_t>(static_cast<float>(box.right - box.left) / CharPixels(box));
  if (VisibleLength(text) <= budget) {
    return text;
  }
  // Where each multiplier begins: ", " then a digit, up to an x right after a digit (", 1.25x <icon>").
  std::vector<size_t> starts;
  for (size_t at = text.find(L", "); at != std::wstring::npos; at = text.find(L", ", at + 1)) {
    size_t i = at + 2;
    if (i >= text.size() || !iswdigit(text[i])) {
      continue;
    }
    while (i < text.size() && (iswdigit(text[i]) || text[i] == L'.')) {
      ++i;
    }
    if (i < text.size() && (text[i] == L'x' || text[i] == L'X')) {
      starts.push_back(at);
    }
  }
  for (size_t dropped = 1; dropped <= starts.size(); ++dropped) {
    const std::wstring shorter = text.substr(0, starts[starts.size() - dropped]) + L" (+" +
                                 std::to_wstring(dropped) + L")";
    if (VisibleLength(shorter) <= budget || dropped == starts.size()) {
      return shorter;
    }
  }
  return text;
}

// The help text of a row shown in short form: the game's own help text of the row (an attack's damage, range, area
// and multipliers, worded, with the key's ROF and projectiles lines), or the whole row as text when it has none.
// `first`: the help text starts with it (otherwise a plain row goes on a line of its own).
std::wstring FullTip(const StatRow& row, bool first) {
  if (!row.tip.empty()) {
    return row.tip;
  }
  return (first ? L"" : L"\n") + StripMarkup(row.label + L" " + row.value);
}

bool FillBigRows(const char* selection, const char* unit, bool minimizedBlock, const Blockers& blockers,
                 std::wstring* blockedNames) {
  const bool take = g_big.takeStock && minimizedBlock && g_panel.stock.size() == 3;
  g_stockPlan.clear();
  if (!MirrorStatRows(selection)) {
    for (Gadget& gadget : g_panel.big) {
      Hide(&gadget);
    }
    return false;  // the original attack rows stay as the panel wrote them
  }
  LoadKindStrings();
  std::uint32_t skip = g_big.skip;
  bool resourceShown = false;
  std::vector<std::uint32_t> kinds;
  size_t lastAttack = 0;
  for (size_t i = 0; i < g_stat.size(); ++i) {
    kinds.push_back(Classify(g_stat[i], i));
    resourceShown |= kinds.back() == kResource;
    if (kinds.back() == kAttack) {
      lastAttack = i + 1;
    }
  }
  AddOverflowAttacks(unit, &kinds, &lastAttack);
  MarkAttacks(unit, &kinds);
  if (skip & kAuto) {
    // What the minimized block shows itself (0x6987D7..0x69A60F): the owner, hit points, resists, the resource held,
    // the AutoGather rate, the special attacks inline, and the first three rows of attacks less the resource row.
    // With stockRows="take" the key writes those attack and special rows itself, from the first original row on.
    skip |= minimizedBlock ? (kName | kHitpoints | kResists | kResource | kRate | kShownAttack | kSpecial) : kName;
  }
  if (take) {
    skip &= ~(kShownAttack | kSpecial);
  }
  skip |= kDropped;
  int shownAttacks = (skip & kShownAttack) ? (resourceShown ? 2 : 3) : 0;
  // The rows to show, in order.
  std::vector<const StatRow*> rows;
  for (size_t i = 0; i < g_stat.size(); ++i) {
    std::uint32_t kind = kinds[i];
    if (kind == kOther && lastAttack != 0 && i >= lastAttack) {
      kind = kSpecial;
    }
    if (kind == kAttack && shownAttacks > 0) {
      --shownAttacks;
      continue;
    }
    const std::wstring visible = StripMarkup(g_stat[i].label + g_stat[i].value);
    if (!(skip & kind) && visible.find_first_not_of(L" :") != std::wstring::npos) {
      rows.push_back(&g_stat[i]);  // a row with nothing to read would be a blank line
    }
  }
  // The gadgets the rows go into, in order: with stockRows="take", the original attack rows the minimized block
  // used (StackLabel0..2, from StackLabel1 when it showed a resource row), then the bigPanelRows block. A block
  // gadget under a stack portrait or a shown <avoid> gadget is left empty, and the rows go on in the next one; the
  // original rows are never covered (they are the panel's own lines).
  struct Slot {
    Gadget* gadget;
    int stock;  // its StackLabel index, or -1
  };
  std::vector<Slot> free;
  if (take) {
    g_stockPlan.assign(3, StockWrite{});
    // The block's resource row (its own gadgets, on the first line) moved its attacks down one line; a shown but
    // empty resource label (seen on cavalry) does not count, so both tests.
    const bool resourceRow = resourceShown && GadgetShown(Field<std::int32_t>(g_panel.panel, kResourceLabel));    for (int i = resourceRow ? 1 : 0; i < 3; ++i) {
      if (g_panel.stock[i].valid) {
        free.push_back({&g_panel.stock[i], i});
      }
    }
  }
  // An original row too long for its column (a Villero's ranged row with five multipliers reaches x ~600) runs under
  // the block gadget on its line: that gadget is left empty, and the rows go on in the next one (CharPixels per
  // character, an icon counting as two).
  std::vector<std::pair<Box, size_t>> stockLines;
  for (size_t n = 0; n < free.size() && n < rows.size(); ++n) {
    Box box;
    if (GadgetBox(free[n].gadget->handle, &box)) {
      stockLines.emplace_back(box, VisibleLength(rows[n]->label + L"  " + rows[n]->value));
    }
  }
  auto runsUnder = [&](const Gadget& gadget) {
    Box box;
    if (!GadgetBox(gadget.handle, &box)) {
      return false;
    }
    const int middle = (box.top + box.bottom) / 2;
    for (const auto& [line, chars] : stockLines) {
      if (middle > line.top && middle < line.bottom && box.left > line.left &&
          static_cast<float>(chars) * CharPixels(line) > static_cast<float>(box.left - line.left)) {
        return true;
      }
    }
    return false;
  };
  for (size_t k = 0; k < g_panel.big.size(); ++k) {
    if (runsUnder(g_panel.big[k])) {
      Hide(&g_panel.big[k]);
      continue;
    }
    if (!g_big.keep && Blocked(g_panel.big[k], blockers)) {
      Hide(&g_panel.big[k]);
      wchar_t name[160];
      swprintf_s(name, g_big.pattern.c_str(), g_big.first + static_cast<int>(k));
      *blockedNames += L" " + std::wstring(name);
    } else {
      free.push_back({&g_panel.big[k], -1});
    }
  }
  auto write = [](const Slot& slot, const std::wstring& text, std::uint32_t style, const std::wstring& tip) {
    if (slot.stock >= 0) {
      g_stockPlan[slot.stock] = {true, text, style, tip};
    } else {
      SetText(slot.gadget, text, style, tip);
    }
  };
  for (size_t n = 0; n < free.size(); ++n) {
    if (n >= rows.size()) {
      if (free[n].stock < 0) {
        Hide(free[n].gadget);
      }
      continue;  // an original row left empty stays hidden (its plan entry)
    }
    const StatRow& row = *rows[n];
    const std::uint32_t style = row.labelStyle == kAttackStyle ? kAttackStyle : kLabelStyle;
    if (n + 1 == free.size() && rows.size() > free.size()) {
      // One line: as many short rows as fit the gadget (a formatText wraps a longer text and centres it, which
      // would show a middle line), then "+N more"; the help text lists them all.
      const size_t budget = LineBudget(*free[n].gadget);
      std::wstring text;
      std::wstring tip;
      size_t shown = 0;
      for (size_t r = n; r < rows.size(); ++r) {
        const std::wstring part = Compact(*rows[r]);
        const size_t left = rows.size() - r - 1;
        const std::wstring more = left == 0 ? L"" : L" +" + std::to_wstring(left) + L" more";
        if (shown == 0 || VisibleLength(text + L"   " + part + more) <= budget) {
          text += (text.empty() ? L"" : L"   ") + part;
          ++shown;
        } else {
          text += L" +" + std::to_wstring(rows.size() - r) + L" more";
          break;
        }
      }
      for (size_t r = n; r < rows.size(); ++r) {
        tip += FullTip(*rows[r], tip.empty());
      }
      write(free[n], text, style, tip);
      continue;
    }
    std::wstring text = row.label;
    if (!row.value.empty()) {
      text += L"  " + row.value;
    }
    if (free[n].stock < 0 && VisibleLength(text) > LineBudget(*free[n].gadget)) {
      // Too long for its column ("Anti-artillery Crackshot Attack", a Spanish name): name and damage, the whole row
      // in the help text, rather than a row cut at the panel's edge.
      const std::wstring longer = Compact(row, true);
      write(free[n], VisibleLength(longer) <= LineBudget(*free[n].gadget) ? longer : Compact(row), style,
            FullTip(row, true));
      continue;
    }
    if (free[n].stock >= 0 && row.labelStyle == kAttackStyle) {
      text = FitMultipliers(text, *free[n].gadget);
    }
    write(free[n], text, style, row.tip);
  }
  ApplyStockPlan();
  return true;
}

// ---- The attack columns and the stat column ----

const char* g_columnUnit = nullptr;  // the unit FillColumn writes

struct Bonus {
  float factor = 1.0f;
  std::wstring text;     // "3x"
  std::wstring picture;  // the texture of the unit type's icon
};

// The first icon markup of `text` from `from` on, <icon="(16)(X)">: X, and where the markup ends in *end.
std::wstring IconPicture(const std::wstring& text, size_t from, size_t* end) {
  static const std::wstring kOpen = L"<icon=\"(";
  const size_t open = text.find(kOpen, from);
  const size_t size = open == std::wstring::npos ? open : text.find(L")(", open);
  const size_t close = size == std::wstring::npos ? size : text.find(L")\">", size);
  if (close == std::wstring::npos) {
    return L"";
  }
  if (end != nullptr) {
    *end = close + 3;
  }
  return text.substr(size + 2, close - size - 2);
}

// The multipliers of an attack row as the fill writes them (", 1.5x <icon>" each), the farthest from 1 first.
std::vector<Bonus> RowBonuses(const std::wstring& value) {
  std::vector<Bonus> out;
  for (size_t at = value.find(L", "); at != std::wstring::npos; at = value.find(L", ", at + 1)) {
    const size_t start = at + 2;
    size_t i = start;
    while (i < value.size() && (iswdigit(value[i]) || value[i] == L'.')) {
      ++i;
    }
    if (i == start || i >= value.size() || (value[i] != L'x' && value[i] != L'X')) {
      continue;
    }
    const std::wstring number = value.substr(start, i - start);
    Bonus bonus{static_cast<float>(_wtof(number.c_str())), number + L"x", IconPicture(value, i, nullptr)};
    if (!bonus.picture.empty()) {
      out.push_back(bonus);
    }
  }
  std::stable_sort(out.begin(), out.end(), [](const Bonus& a, const Bonus& b) {
    return std::fabs(a.factor - 1.0f) > std::fabs(b.factor - 1.0f);
  });
  return out;
}

// The text cut at a word (else at a character) to the gadget's line, "..." after it.
std::wstring FitTitle(const std::wstring& text, const Gadget& gadget) {
  const size_t budget = LineBudget(gadget);
  if (text.size() <= budget || budget < 5) {
    return text;
  }
  std::wstring out = text.substr(0, budget - 2);
  const size_t space = out.rfind(L' ');
  if (space != std::wstring::npos && space >= budget / 2) {
    out.resize(space);
  }
  return out + L"...";
}

// A cell's number without the zeros that end its decimals ("1.5", where the rows write "1.50"); any other text, an
// armor or a garrison, as it is.
std::wstring TrimNumber(std::wstring text) {
  if (text.find(L'.') != std::wstring::npos && text.find_first_not_of(L"0123456789.") == std::wstring::npos) {
    text.erase(text.find_last_not_of(L'0') + 1);
    if (text.back() == L'.') {
      text.pop_back();
    }
  }
  return text;
}
std::wstring CellNumber(float value) { return TrimNumber(Number(value)); }

// The attack's name without what the column already says: "Crackshot ATK" is "Crackshot".
std::wstring SpecialTitle(std::wstring name) {
  for (const wchar_t* end : {L" ATK", L" Attack"}) {
    const size_t length = wcslen(end);
    if (name.size() > length && _wcsicmp(name.c_str() + name.size() - length, end) == 0) {
      name.resize(name.size() - length);
    }
  }
  return name;
}

constexpr int kSmallTitleSize = 0;  // the smaller font, 8, for NameWidth
constexpr int kTitleSize = 14;  // the size of the columns' titles, 12, and a margin: the game breaks a line that just fits
bool NameFits(const Gadget& gadget, const std::wstring& name, int size);  // with the unit's name, below

// A column's title, with "+N" after it (`more`): in two smaller lines when it has two words, or a word and that count,
// and is too long for its line. A first word too long even so ends in a dot: the game would break it in two.
void SetTitle(Gadget* name, Gadget* small, const std::wstring& title, const std::wstring& more, const std::wstring& tip) {
  const std::wstring whole = title + more;
  if (small->valid && whole.find(L' ') != std::wstring::npos && !NameFits(*name, whole, kTitleSize)) {
    const size_t space = whole.find(L' ');
    std::wstring word = whole.substr(0, space);
    while (word.size() > 4 && !NameFits(*small, word, kSmallTitleSize)) {
      word.resize(word.size() - (word.back() == L'.' ? 2 : 1));
      word += L'.';
    }
    Hide(name);
    SetText(small, word + whole.substr(space), 0, tip);
    return;
  }
  if (small->valid) {
    Hide(small);
  }
  SetText(name, FitTitle(title, *name) + more, 0, tip);
}

void HideTitle(Gadget* name, Gadget* small) {
  for (Gadget* gadget : {name, small}) {
    if (gadget->valid) {
      Hide(gadget);
    }
  }
}

void FillColumn(Column* column, int index, const StatRow& row, const std::wstring& more) {
  HideTitle(&column->economyName, &column->economyNameSmall);
  for (Cell& line : column->lines) {
    HideCell(&line);
  }
  const char* action = row.action;
  const char* damage = Field<const char*>(action, 0x24);
  std::wstring name = row.label;
  if (!name.empty() && name.back() == L':') {
    name.pop_back();
  }
  // A name of its own says more than the type of its damage: "Anti Ship" does siege damage, but not to buildings.
  const bool own = index == 3 || (!g_columns.ownNames.empty() && name == ExpandStrings(g_columns.ownNames));
  const std::wstring title = own ? SpecialTitle(name) : ExpandStrings(g_columns.titles[index]);
  const std::wstring& tip = row.tip;
  SetTitle(&column->name, &column->nameSmall, title, more, tip);
  size_t end = 0;
  const std::wstring picture = IconPicture(row.value, 0, &end);
  SetCell(&column->damage, picture, row.value.substr(0, row.value.find_first_of(L" <")), tip);

  std::vector<std::pair<std::wstring, std::wstring>> traits;  // picture, text
  const char* ranges = Field<const char*>(action, 0x18);
  const float range = ranges == nullptr ? 0.0f : Field<float>(ranges, 8);
  if (Field<std::uint8_t>(damage, 5) != 0 && range > 0.0f) {
    traits.emplace_back(g_columns.rangeIcon, CellNumber(range));
  }
  const float speed = uhc::unitinfo::AttackSpeed(g_columnUnit) * uhc::unitinfo::PassiveAttackRate(g_columnUnit);
  const float rof = static_cast<float>(Field<std::int32_t>(action, 0x34)) / 1000.0f / speed;
  if (rof > 0.0f && !g_big.rofIcon.empty()) {
    traits.emplace_back(g_big.rofIcon, CellNumber(rof));
  }
  if (const std::uint8_t area = Field<std::uint8_t>(damage, 6)) {
    traits.emplace_back(g_columns.areaIcon, std::to_wstring(area));
  }
  const int projectiles = g_big.projectilesIcon.empty() ? 1 : ProjectilesPerReload(g_columnUnit, action);
  if (projectiles > 1) {
    traits.emplace_back(g_big.projectilesIcon, std::to_wstring(projectiles));
  }
  std::vector<Bonus> bonuses = RowBonuses(row.value);
  // The largest ones above four go to the trait cells this attack leaves free: the second line's, then the first's.
  const Bonus* up[kCells] = {};
  size_t moved = 0;
  for (const size_t i : {2u, 3u, 1u}) {
    if (bonuses.size() > kCells + moved && i >= traits.size()) {
      up[i] = &bonuses[moved++];
    }
  }
  for (size_t i = 0; i < kCells; ++i) {
    if (i < traits.size()) {
      SetCell(&column->traits[i], traits[i].first, traits[i].second, tip);
    } else if (up[i] != nullptr) {
      SetCell(&column->traits[i], up[i]->picture,
              L"<color=" + g_columns.bonusColour + L">" + up[i]->text + L"</color>", tip);
    } else {
      HideCell(&column->traits[i]);
    }
    if (const size_t b = i + moved; b < bonuses.size()) {
      std::wstring text = bonuses[b].text;
      if (i + 1 == kCells && b + 1 < bonuses.size()) {  // the help text lists them all
        const std::wstring rest = text + L" +" + std::to_wstring(bonuses.size() - b - 1);
        text = !column->bonuses[i].text.valid || rest.size() <= LineBudget(column->bonuses[i].text) + 1 ? rest : text;
      }
      SetCell(&column->bonuses[i], bonuses[b].picture, text, tip);
    } else {
      HideCell(&column->bonuses[i]);
    }
  }
}

void HideAttack(Column* column) {
  HideCell(&column->damage);
  for (int i = 0; i < kCells; ++i) {
    HideCell(&column->traits[i]);
    HideCell(&column->bonuses[i]);
  }
}

void HideColumn(Column* column) {
  HideTitle(&column->name, &column->nameSmall);
  HideTitle(&column->economyName, &column->economyNameSmall);
  HideAttack(column);
  for (Cell& line : column->lines) {
    HideCell(&line);
  }
}

// ---- The economy columns ----

// A column of <economyColumns>: its title and its lines, each with a picture. The help text has every line.
struct EconomyColumn {
  std::wstring title;
  std::vector<std::pair<std::wstring, std::wstring>> lines;  // picture, text
  std::wstring tip;
  bool rate = false;  // it takes the rate of the corner's amounts; without it, what the unit holds
  bool both = false;  // what the unit holds, and the corner's rate is more of it
};

std::vector<EconomyColumn> EconomyOf(const char* unit, const std::wstring& gatherers);
bool g_tookHeld = false;  // the columns show what the unit holds, or its rate: the corner leaves it out
bool g_tookRate = false;

void FillEconomy(Column* column, const EconomyColumn& economy) {
  HideAttack(column);
  if (column->economyName.valid) {
    HideTitle(&column->name, &column->nameSmall);
    SetTitle(&column->economyName, &column->economyNameSmall, economy.title, L"", economy.tip);
  } else {
    SetTitle(&column->name, &column->nameSmall, economy.title, L"", economy.tip);
  }
  for (size_t i = 0; i < column->lines.size(); ++i) {
    if (i < economy.lines.size()) {
      SetCell(&column->lines[i], economy.lines[i].first, economy.lines[i].second, economy.tip);
    } else {
      HideCell(&column->lines[i]);
    }
  }
}

// The selection's attacks, from the rows the stat panel fill writes for it (their values, icons and help texts),
// each in the column of its damage type; a second one of a type goes to the special column, and "+N" after that
// column's title counts the ones left out, whose help text the title's has. The economy columns take the ones that are
// left, from the first. `mirrored`: FillBigRows ran the fill.
void FillColumns(const char* selection, const char* unit, bool mirrored) {
  if (g_panel.columns.empty()) {
    return;
  }
  const StatRow* shown[kColumns] = {};
  std::vector<const StatRow*> extra;
  std::wstring gatherers;
  g_tookHeld = g_tookRate = false;
  if (mirrored || MirrorStatRows(selection)) {
    if (!mirrored) {
      LoadKindStrings();
      std::vector<std::uint32_t> kinds;
      size_t lastAttack = 0;
      for (size_t i = 0; i < g_stat.size(); ++i) {
        kinds.push_back(Classify(g_stat[i], i));
        lastAttack = kinds.back() == kAttack ? i + 1 : lastAttack;
      }
      AddOverflowAttacks(unit, &kinds, &lastAttack);
      MarkAttacks(unit, &kinds);
    }
    for (const StatRow& row : g_stat) {
      if (!g_strings.gatherers.empty() && row.label == g_strings.gatherers) {
        gatherers = row.value;
      }
      const char* damage = row.action == nullptr ? nullptr : Field<const char*>(row.action, 0x24);
      if (damage == nullptr || row.value.empty() || row.value[0] == L'0') {
        continue;  // no damage to show
      }
      const auto same = [&row](const StatRow* other) {
        return other != nullptr && other->label == row.label && other->value == row.value;
      };
      if (std::any_of(std::begin(shown), std::end(shown), same) || std::any_of(extra.begin(), extra.end(), same)) {
        continue;  // a second action with the very same numbers says nothing new
      }
      const std::uint8_t type = Field<std::uint8_t>(damage, 5);
      int slot = type == 2 ? 0 : (type == 1 ? 1 : (type == 0 ? 2 : 3));
      slot = shown[slot] == nullptr ? slot : 3;
      if (shown[slot] == nullptr) {
        shown[slot] = &row;
      } else {
        extra.push_back(&row);
      }
    }
  }
  g_columnUnit = unit;
  const std::vector<EconomyColumn> economy = EconomyOf(unit, gatherers);
  size_t next = 0;
  for (int c = 0; c < kColumns; ++c) {
    if (shown[c] == nullptr) {
      if (next < economy.size() && !g_panel.columns[c].lines.empty()) {
        (economy[next].rate ? g_tookRate : g_tookHeld) = true;
        g_tookRate |= economy[next].both;
        FillEconomy(&g_panel.columns[c], economy[next++]);
      } else {
        HideColumn(&g_panel.columns[c]);
      }
      continue;
    }
    if (c == 3 && !extra.empty()) {
      StatRow row = *shown[c];
      for (const StatRow* other : extra) {
        row.tip += FullTip(*other, row.tip.empty());
      }
      FillColumn(&g_panel.columns[c], c, row, L" +" + std::to_wstring(extra.size()));
      continue;
    }
    FillColumn(&g_panel.columns[c], c, *shown[c], L"");
  }
  const bool any =
      next > 0 || std::any_of(std::begin(shown), std::end(shown), [](const StatRow* row) { return row != nullptr; });
  for (Gadget& rod : g_panel.rods) {
    SetVisible(&rod, any);
  }
}

constexpr std::uint32_t kGadgetTextString = 0x168;  // a formatText's text, a BString its setter (vtable +80h) fills

struct ArmorCell {
  std::wstring picture, text;
};

std::wstring TypePicture(std::int32_t texture) { return L"TextureID(" + std::to_wstring(texture) + L")"; }

// The armor another DLL wrote in the original resists value (g_armorOther), "0.10 <icon="(20)(TextureID(n))">", once
// per damage type. The fill has just shown that gadget for this unit, or hidden it when the unit has no armor. Only
// for the <statColumn>, whose layout has no place for the original row.
void OtherArmors(std::vector<ArmorCell>* out) {
  const std::int32_t handle = Field<std::int32_t>(g_panel.panel, kResistsValue);
  const char* object = GadgetShown(handle) ? static_cast<const char*>(GadgetObject(handle)) : nullptr;
  if (object == nullptr) {
    return;
  }
  const std::wstring text = BStringText(object + kGadgetTextString);
  for (size_t at = 0; at < text.size();) {
    const size_t digit = text.find_first_of(L"0123456789", at);
    if (digit == std::wstring::npos) {
      return;
    }
    wchar_t* end = nullptr;
    const float armor = wcstof(text.c_str() + digit, &end);
    const size_t tag = text.find(L"TextureID(", digit);
    if (armor > 0.0f && tag != std::wstring::npos) {
      out->push_back({TypePicture(_wtoi(text.c_str() + tag + 10)), Percent(armor)});
    }
    const size_t close = tag == std::wstring::npos ? tag : text.find(L'>', tag);
    if (close == std::wstring::npos) {
      return;
    }
    at = close + 1;
  }
}

// An armor per damage type above 0, each with its type's picture: ArmorText's values, a cell each.
std::vector<ArmorCell> ArmorCells(const char* unit) {
  std::vector<ArmorCell> out;
  if (g_armorOther) {
    OtherArmors(&out);
    return out;
  }
  const char* view = Game() == nullptr ? nullptr : Field<const char*>(Game(), 0x920);
  const char* proto = Field<const char*>(unit, 0x5C);
  unsigned char types[8];
  float values[8];
  int n = uhc::unitinfo::Armors(proto, types, values, 8);
  if (n < 2) {
    n = 1;
    types[0] = Field<std::uint8_t>(proto, 0x1D3);
    values[0] = Field<float>(proto, 0xC4);
  }
  std::vector<std::pair<unsigned char, float>> armors;
  for (int i = 0; i < n; ++i) {
    armors.emplace_back(types[i], values[i]);
  }
  std::sort(armors.begin(), armors.end());  // hand, ranged, siege
  for (const auto& [type, armor] : armors) {
    if (armor > 0.0f && type <= 2 && view != nullptr) {
      out.push_back({TypePicture(Field<std::int32_t>(view, 0x1CC + 4u * type)), Percent(armor)});
    }
  }
  return out;
}

// A resource's short name, from the game's icon of it: "ui\ingame\resource_food" is "food", "ui\ingame\shipment" is
// "shipment", "ui\ingame\resource_skill_16" is "skill"; experience has the population's. Empty when the resource has no icon.
std::wstring ResourceName(const char* database, std::int32_t resource) {
  const char* stock = kResourceIcon(database, resource);
  std::wstring path = stock == nullptr ? L"" : Wide(stock);
  size_t cut = path.find_last_of(L"_\\");
  if (cut != std::wstring::npos && path[cut] == L'_' && path.find_first_not_of(L"0123456789", cut + 1) == std::wstring::npos) {
    path.resize(cut);  // the picture's size
    cut = path.find_last_of(L"_\\");
  }
  return cut == std::wstring::npos ? path : path.substr(cut + 1);
}

std::int32_t Resources(const char* database) {
  return database == nullptr ? 0 : (std::min)(Field<std::int32_t>(database, 0x80), 16);
}

struct StatValue {
  std::wstring picture, text, tip;
  const StatLine* line;
};

// A line's cost, a value per resource: those of order= first, as listed, then the rest.
void CostValues(const char* unit, const StatLine& line, const std::wstring& tip, std::vector<StatValue>* out) {
  const char* database = Database();
  std::vector<std::pair<size_t, StatValue>> costs;
  for (std::int32_t r = 0; r < Resources(database); ++r) {
    const float cost = kResListGet(Field<const char*>(unit, 0x5C) + 0x70, r);
    const std::wstring name = cost > 0.0f ? ResourceName(database, r) : L"";
    if (name.empty()) {
      continue;
    }
    size_t place = 0;
    while (place < line.order.size() && _wcsicmp(line.order[place].c_str(), name.c_str()) != 0) {
      ++place;
    }
    std::wstring picture = line.icon;
    if (const size_t at = picture.find(L"%s"); at != std::wstring::npos) {
      picture.replace(at, 2, name);
    }
    costs.push_back({place, {picture, std::to_wstring(static_cast<int>(cost + 0.5f)), tip, &line}});
  }
  std::stable_sort(costs.begin(), costs.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
  for (auto& [place, value] : costs) {
    out->push_back(std::move(value));
  }
}

// Moves one value of `values` beside the row of another (beside=), where the layout has a second cell that is free.
bool MoveBeside(std::vector<StatValue>* values, std::vector<StatValue>* sides) {
  for (size_t v = 0; v < values->size(); ++v) {
    for (const ItemInfo* target : (*values)[v].line->beside) {
      for (size_t row = 0; row < values->size() && row < sides->size(); ++row) {
        if (row == v || (*values)[row].line->item != target || !g_panel.sides[row].text.valid ||
            (*sides)[row].line != nullptr) {
          continue;
        }
        if (row > v) {
          continue;  // the rows after the one that leaves move down
        }
        (*sides)[row] = (*values)[v];
        values->erase(values->begin() + static_cast<std::ptrdiff_t>(v));
        return true;
      }
    }
  }
  return false;
}

void FillStats(const char* unit) {
  std::vector<StatValue> values;
  for (const StatLine& line : g_stats.lines) {
    std::wstring text;
    if (unit == nullptr || (line.without != nullptr && line.without->fn(unit, &text))) {
      continue;
    }
    const std::wstring tip = line.tip.empty() || line.tip[0] != L'\x01' ? ExpandStrings(line.tip)
                                                                        : StringById(_wtoi(line.tip.c_str() + 1));
    if (line.armor) {
      for (const ArmorCell& armor : ArmorCells(unit)) {
        values.push_back({armor.picture, armor.text, tip, &line});
      }
    } else if (line.cost) {
      CostValues(unit, line, tip, &values);
    } else if (line.item->fn(unit, &text)) {
      values.push_back({line.icon, TrimNumber(text), tip, &line});
    }
  }
  std::vector<StatValue> sides(g_panel.sides.size());
  while (values.size() > g_panel.stats.size()) {
    if (MoveBeside(&values, &sides)) {
      continue;
    }
    auto out = values.end();  // the lowest drop= goes first, then the last value
    for (auto v = values.begin(); v != values.end(); ++v) {
      if (v->line->drop > 0 && (out == values.end() || v->line->drop < out->line->drop)) {
        out = v;
      }
    }
    values.erase(out == values.end() ? values.end() - 1 : out);
  }
  for (size_t i = 0; i < g_panel.stats.size(); ++i) {
    if (i < values.size()) {
      SetCell(&g_panel.stats[i], values[i].picture, values[i].text, values[i].tip);
    } else {
      HideCell(&g_panel.stats[i]);
    }
    if (sides[i].line != nullptr) {
      SetCell(&g_panel.sides[i], sides[i].picture, sides[i].text, sides[i].tip);
    } else {
      HideCell(&g_panel.sides[i]);
    }
  }
}

// ---- The unit's name, its owner and what it holds, in the gadgets the panel's own fill writes every time ----

// How wide a text of the panel's name font is, in pixels: GDI measures it in the game's own typeface, which the game
// has registered for its process, at a size whose ascent is known, and the width goes with the ascent the font has on
// the screen: its size at 768 lines, more on a taller one.
// The game has no such font at size 8 and draws it with the system's, 11 pixels high at 768 lines: that is size 0 here,
// measured one pixel higher, because the game breaks a line that just fits.
int NameWidth(const std::wstring& text, int size) {
  struct Face {
    HDC dc = nullptr;
    int ascent = 0;
  };
  static Face faces[2];
  constexpr int kEm = 200;
  const bool small = size == 0;
  Face& face = faces[small ? 1 : 0];
  if (face.dc == nullptr) {
    face.dc = CreateCompatibleDC(nullptr);
    LOGFONTW font{};
    font.lfHeight = -kEm;
    font.lfWeight = small ? FW_NORMAL : FW_BOLD;
    wcsncpy_s(font.lfFaceName, small ? L"Tahoma" : g_name.face.c_str(), _TRUNCATE);
    SelectObject(face.dc, CreateFontIndirectW(&font));
    TEXTMETRICW metric{};
    GetTextMetricsW(face.dc, &metric);
    face.ascent = small ? kEm : metric.tmAscent;
    wchar_t got[LF_FACESIZE] = L"";
    GetTextFaceW(face.dc, LF_FACESIZE, got);
    uhc::Log(L"minUIStats: names measured in %ls (asked %ls), ascent %d", got, font.lfFaceName, face.ascent);
  }
  SIZE extent{};
  GetTextExtentPoint32W(face.dc, text.c_str(), static_cast<int>(text.size()), &extent);
  const float lines = static_cast<float>((std::max)(ScreenHeight(), 768)) / 768.0f;
  const float height = static_cast<float>(small ? 12 : size);
  return face.ascent <= 0 ? 0 : static_cast<int>(static_cast<float>(extent.cx) * height * lines / face.ascent);
}

bool NameFits(const Gadget& gadget, const std::wstring& name, int size) {
  Box box;
  return !GadgetBox(gadget.handle, &box) || NameWidth(name, size) <= box.right - box.left;
}

// The name the fill wrote in the game's gadget: kept there, or that one emptied and the name written in another.
void PlaceName(bool selected, int stacks) {
  if (!g_name.on || !g_panel.bigName.valid) {
    return;
  }
  Gadget* const others[] = {&g_panel.smallName, &g_panel.aside, &g_panel.asideSmall};
  Gadget* chosen = nullptr;
  std::wstring name;
  if (const char* object = selected ? static_cast<const char*>(GadgetObject(g_panel.bigName.handle)) : nullptr) {
    static std::wstring last;
    name = BStringText(object + kGadgetTextString);
    name = name.empty() ? last : name;  // emptied below, and not written again since
    last = name;
    if (stacks >= g_name.types && g_panel.aside.valid) {
      chosen = !g_panel.asideSmall.valid || NameFits(g_panel.aside, name, g_name.bigSize) ? &g_panel.aside
                                                                                           : &g_panel.asideSmall;
    } else if (g_panel.smallName.valid && !NameFits(g_panel.bigName, name, g_name.bigSize)) {
      chosen = &g_panel.smallName;
    }
  }
  for (Gadget* gadget : others) {
    if (gadget->valid && gadget != chosen) {
      Hide(gadget);
    }
  }
  if (chosen != nullptr) {
    SetText(chosen, name, 0, L"");
    WriteLabel(g_panel.bigName.handle, L"", L"");  // not hidden: the panel shows it again after its fill
  }
}

constexpr std::uint32_t kPlayerColour = 0xC8;  // [player+0C8h], 00RRGGBBh, as the fill reads it for the owner's name
constexpr std::uint32_t kOwnerName = 0x2EC;    // [panel+2ECh] unitPlayerName
constexpr std::uint32_t kWhite = 0x00C6657C;   // the colour the fill gives the names that have none of their own

// The owner's colour in a square of its own, drawn as a train button's cover with nothing done, and its name in white: a
// player's colour can be too dark to read on the panel's wood.
void PaintOwner(const char* unit) {
  const char* player = unit == nullptr ? nullptr : Field<const char*>(unit, 0x44);
  if (g_panel.ownerColour == 0) {
    return;
  }
  if (player == nullptr) {
    uhc::HideGadgetPie(g_panel.ownerColour);
    return;
  }
  uhc::ShowGadgetPie(g_panel.ownerColour, 0.0f, 0xFF000000u | Field<std::uint32_t>(player, kPlayerColour));
  if (void* name = GadgetObject(Field<std::int32_t>(g_panel.panel, kOwnerName))) {
    BString text{nullptr};  // written again: a colour takes effect with the next text
    kBStringFromWide(&text, BStringText(static_cast<const char*>(name) + kGadgetTextString).c_str());
    VirtualAt<void(__thiscall*)(void*, std::uint32_t)>(name, 0x84)(name, kWhite);
    VirtualAt<void(__thiscall*)(void*, const BString*)>(name, 0x80)(name, &text);
    VirtualAt<void(__thiscall*)(void*)>(name, 0x54)(name);
    kBStringFree(&text);
  }
}

constexpr std::uint32_t kResourceValue = 0x304;  // [panel+..]: unitResourceValue, unitResourceRateLabel, ...RateValue
constexpr std::uint32_t kRateLabel = 0x33C;
constexpr std::uint32_t kRateValue = 0x340;
constexpr std::int32_t kAutoGather = 0x1D;  // the action type of a trickle

using UnitActionFn = const char*(__thiscall*)(const char* manager, std::int32_t type);
using TrickleFn = float(__thiscall*)(const char* action, std::int32_t resource);
const auto kUnitAction = reinterpret_cast<UnitActionFn>(0x00485CAC);
const auto kTrickle = reinterpret_cast<TrickleFn>(0x0049EBE4);
bool g_trickleReads = false;  // the two addresses above hold the stock code (or our own hook of the second)

std::wstring ShownText(std::int32_t handle) {
  const char* object = GadgetShown(handle) ? static_cast<const char*>(GadgetObject(handle)) : nullptr;
  return object == nullptr ? L"" : BStringText(object + kGadgetTextString);
}

// `value` with the resource of its label after it, "Food (<icon>):" and "0.67/s" as "0.67/s <icon>". A label with no
// icon, or with words of its own before a value that has one, goes before the value.
std::wstring WithLabel(const std::wstring& label, const std::wstring& value) {
  std::wstring picture = value.find(L"<icon") == std::wstring::npos ? IconPicture(label, 0, nullptr) : L"";
  if (value.empty() || label.empty() || picture.empty()) {
    return value.empty() || label.empty() ? value : label + L" " + value;
  }
  const size_t name = picture.rfind(L"resource_");
  if (const size_t at = g_amountIcon.find(L"%s"); at != std::wstring::npos && name != std::wstring::npos) {
    picture = std::wstring(g_amountIcon).replace(at, 2, picture.substr(name + 9));
  }
  return value + L" <icon=\"(" + std::to_wstring(IconSize()) + L")(" + picture + L")\">";
}

// Every resource a building trickles: the fill writes only the first one, with two decimals always.
std::wstring Trickles(const char* unit) {
  const char* manager = g_trickleReads ? Field<const char*>(unit, 0x58) : nullptr;
  const char* action = manager == nullptr ? nullptr : kUnitAction(manager, kAutoGather);
  const char* database = Database();
  std::wstring out;
  for (std::int32_t r = 0; action != nullptr && r < Resources(database); ++r) {
    const float rate = kTrickle(action, r);
    const std::wstring name = rate > 0.001f ? ResourceName(database, r) : L"";
    if (name.empty()) {
      continue;
    }
    const char* stock = kResourceIcon(database, r);
    std::wstring picture = g_amountIcon.empty() ? Wide(stock) : g_amountIcon;
    if (const size_t at = picture.find(L"%s"); at != std::wstring::npos) {
      picture.replace(at, 2, name);
    }
    out += (out.empty() ? L"" : L"  ") + CellNumber(rate) + L"/s <icon=\"(" + std::to_wstring(IconSize()) + L")(" +
           picture + L")\">";
  }
  return out;
}

// What the fill has just written about the unit's resources: nothing of it for a unit whose amounts the player may not
// see, so the columns only show what the fill does.
struct Amounts {
  std::int32_t unitId = -1;
  bool held = false;
  bool trickle = false;  // the rate is the building's own, "Food (<icon>):", not a villager's or an aura's
  bool other = false;    // it is something else: a nursery's count, or one of those
  bool several = false;  // it is gatherBoth's row: the unit's other resources, which are held too
};
Amounts g_amounts;

void ReadAmounts(const char* unit) {
  const std::wstring label = ShownText(Field<std::int32_t>(g_panel.panel, kRateLabel));
  g_amounts.unitId = Field<std::int32_t>(unit, 0x10);
  g_amounts.held = !ShownText(Field<std::int32_t>(g_panel.panel, kResourceValue)).empty();
  g_amounts.several = uhc::unitinfo::IsGatherBothRow(unit, label);
  g_amounts.trickle = !g_amounts.several && label.find(L"(<icon") != std::wstring::npos;
  g_amounts.other = !label.empty() && !g_amounts.trickle && !g_amounts.several;
}

std::wstring ResourceDisplayName(const char* database, std::int32_t resource) {
  const std::int32_t id = kResourceNameId(database, resource);
  return id < 0 ? L"" : StringById(id);
}

std::wstring AmountPicture(const char* database, std::int32_t resource) {
  const char* stock = kResourceIcon(database, resource);
  if (g_amountIcon.empty() || stock == nullptr) {
    return stock == nullptr ? L"" : Wide(stock);
  }
  std::wstring picture = g_amountIcon;
  if (const size_t at = picture.find(L"%s"); at != std::wstring::npos) {
    picture.replace(at, 2, ResourceName(database, resource));
  }
  return picture;
}

// The name of a unit's own gathering, when its data gives it one that says more than that: a mod may call most of them
// "Autogather gold", whatever they gather, and the lines name the resource.
std::wstring GatherTitle(const char* unit) {
  const char* manager = g_trickleReads ? Field<const char*>(unit, 0x58) : nullptr;
  const char* action = manager == nullptr ? nullptr : kUnitAction(manager, kAutoGather);
  const char* tactics = action == nullptr ? nullptr : Field<const char*>(action, 4);
  const char* database = Database();
  const std::int32_t index = tactics == nullptr ? -1 : Field<std::int32_t>(tactics, 4);
  std::wstring name;
  if (index >= 0 && index < Field<std::int32_t>(database, 0x1FDC)) {
    const std::int32_t id = Field<const std::int32_t*>(database, 0x1FE4)[index];
    name = id < 0 ? L"" : SpecialTitle(StringById(id));
  }
  std::wstring plain;
  for (const wchar_t c : name) {
    if (c != L' ' && c != L'-') {
      plain += static_cast<wchar_t>(towlower(c));
    }
  }
  if (name.empty() || plain.compare(0, 10, L"autogather") == 0) {
    return ExpandStrings(g_economy.titles[2]);
  }
  name[0] = static_cast<wchar_t>(towupper(name[0]));  // "all resources" in the data
  return name;
}

// "58 / 300 Food" per resource the unit holds: all of them with gatherBoth, else its main one as the fill does.
void HeldLines(const char* unit, EconomyColumn* out) {
  const char* database = Database();
  const std::int32_t main = kHeldResource(unit);
  if (main < 0) {
    return;
  }
  if (kProtoFlag(Field<const char*>(unit, 0x5C), kInfiniteFlag)) {
    const bool several = uhc::unitinfo::GathersSeveral(unit);
    for (std::int32_t r = 0; r < Resources(database); ++r) {
      if (r == main || (several && kHeldAmount(unit, r) > 0.0f)) {
        out->lines.emplace_back(AmountPicture(database, r),
                                StringById(kInfiniteString) + L" " + ResourceDisplayName(database, r));
      }
    }
    return;
  }
  std::wstring both;
  const bool all = uhc::unitinfo::GatherBothInventory(unit, IconSize(), &both);
  for (std::int32_t r = 0; r < Resources(database); ++r) {
    const int amount = all || r == main ? static_cast<int>(std::ceil(kHeldAmount(unit, r))) : 0;
    if (amount <= 0 && (all || r != main)) {
      continue;
    }
    const int most = static_cast<int>(kHeldInitial(unit, r) + 0.5f);
    out->lines.emplace_back(AmountPicture(database, r),
                            std::to_wstring(amount) + (most > 0 ? L" / " + std::to_wstring(most) : L"") + L" " +
                                ResourceDisplayName(database, r));
  }
}

void RateLines(const char* unit, EconomyColumn* out) {
  const char* manager = g_trickleReads ? Field<const char*>(unit, 0x58) : nullptr;
  const char* action = manager == nullptr ? nullptr : kUnitAction(manager, kAutoGather);
  const char* database = Database();
  for (std::int32_t r = 0; action != nullptr && r < Resources(database); ++r) {
    const float rate = kTrickle(action, r);
    if (rate > 0.001f) {
      out->lines.emplace_back(AmountPicture(database, r), CellNumber(rate) + L"/s " + ResourceDisplayName(database, r));
    }
  }
}

// The columns a unit fills besides its attacks: what it holds with its gatherers, a nursery's count, and what it gathers
// by itself (under the nursery's count when it is one). None for the types of skip=.
std::vector<EconomyColumn> EconomyOf(const char* unit, const std::wstring& gatherers) {
  std::vector<EconomyColumn> out;
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  if (!g_economy.on || proto == nullptr || Database() == nullptr || g_amounts.unitId != Field<std::int32_t>(unit, 0x10)) {
    return out;
  }
  for (const TypeFilter* filter : g_economy.skip) {
    if (filter->id >= 0 && kProtoIsType(proto, filter->id)) {
      return out;
    }
  }
  EconomyColumn held;
  held.both = g_amounts.several;
  if (g_amounts.held) {
    HeldLines(unit, &held);
  }
  if (!gatherers.empty()) {
    std::wstring label = g_strings.gatherers;
    label.resize(label.find_last_not_of(L": ") + 1);
    held.lines.emplace_back(g_economy.gatherersIcon,
                            L"<color=" + g_economy.gatherersColour + L">" + label + L" " + gatherers + L"</color>");
  }
  if (!held.lines.empty()) {
    held.title = ExpandStrings(g_economy.titles[0]);
    out.push_back(held);
  }
  EconomyColumn own;
  own.rate = true;
  std::wstring count;
  std::wstring countTip;
  if (g_amounts.other && uhc::unitinfo::NurseryCount(unit, &count, &countTip)) {
    own.title = ExpandStrings(g_economy.titles[1]);
    own.lines.emplace_back(g_economy.nurseryIcon, count);
    RateLines(unit, &own);
  } else if (g_amounts.trickle) {
    own.title = GatherTitle(unit);
    RateLines(unit, &own);
  }
  if (!own.lines.empty()) {
    out.push_back(own);
  }
  for (EconomyColumn& column : out) {
    for (const auto& [picture, text] : column.lines) {
      column.tip += (column.tip.empty() ? column.title + L"\n" : L"\n") + StripMarkup(text);
    }
    if (column.rate && !countTip.empty()) {
      column.tip += L"\n" + countTip;
    }
  }
  return out;
}

// What the unit holds and what it gathers, pays or gets, which the fill writes in two pairs of label and value: all in
// the rate's value, one line. Right after a fill, never twice on the same texts.
void JoinAmounts(const char* unit) {
  if (!g_amountLine || unit == nullptr) {
    return;
  }
  const std::int32_t held = Field<std::int32_t>(g_panel.panel, kResourceValue);
  const std::int32_t rate = Field<std::int32_t>(g_panel.panel, kRateValue);
  const std::wstring rateLabel = ShownText(Field<std::int32_t>(g_panel.panel, kRateLabel));
  std::wstring line = WithLabel(ShownText(Field<std::int32_t>(g_panel.panel, kResourceLabel)), ShownText(held));
  std::wstring rates = WithLabel(rateLabel, ShownText(rate));
  if (rateLabel.find(L"(<icon") != std::wstring::npos) {  // the fill's own row, a trickle
    const std::wstring all = Trickles(unit);
    rates = all.empty() ? rates : all;
  }
  if (g_tookHeld) {
    line.clear();
  }
  if (!rates.empty() && !g_tookRate) {
    line += (line.empty() ? L"" : L"   ") + rates;
  }
  if (line.empty()) {
    for (const std::int32_t handle : {held, rate}) {
      if ((g_tookHeld || g_tookRate) && ValidHandle(handle)) {
        kGadgetHide(Manager(), handle);
      }
    }
    return;
  }
  Gadget value;
  value.handle = rate;
  value.valid = ValidHandle(rate);
  if (!value.valid) {
    return;
  }
  SetText(&value, line, kWhite, L"");  // the fill gives this gadget a colour only when it writes a rate there
  if (ValidHandle(held)) {
    kGadgetHide(Manager(), held);
  }
}

// Moves a gadget up or down until its top is at `top`, in pixels; how far it went. Its children stay where they are: the
// health bars are the name's (the only way they show in this panel), and the engine's move takes them along.
std::int32_t MoveTo(std::int32_t handle, std::int32_t top) {
  Box box;
  if (!GadgetBox(handle, &box) || box.top == top) {
    return 0;
  }
  void* object = const_cast<char*>(AnyGadget(handle));
  struct Step { float fx, fy; std::int32_t x, y; };
  const Step step{0.0f, 0.0f, 0, top - box.top};
  const Step back{0.0f, 0.0f, 0, box.top - top};
  VirtualAt<void(__thiscall*)(void*, const void*)>(object, 0x3C)(object, &step);
  const std::int32_t* children = Field<const std::int32_t*>(object, 0x1C);  // handles, their count at +20h
  const std::int32_t count = Field<std::int32_t>(object, 0x20);
  for (std::int32_t i = 0; children != nullptr && i < count; ++i) {
    if (void* child = const_cast<char*>(AnyGadget(children[i]))) {
      VirtualAt<void(__thiscall*)(void*, const void*)>(child, 0x3C)(child, &back);
    }
  }
  return step.y;
}

// The top a line of the strip takes: over the one that is `under` it, or in the middle of the strip.
bool LineTop(std::int32_t handle, const Box& strip, std::int32_t under, std::int32_t* top) {
  Box box;
  Box low;
  if (!GadgetBox(handle, &box)) {
    return false;
  }
  const std::int32_t tall = box.bottom - box.top;
  *top = under != 0 && GadgetBox(under, &low) ? low.top - tall : (strip.top + strip.bottom - tall) / 2;
  return true;
}

// The name and its owner in the middle of their strip, or up while there is a line under them. From where they are now:
// the layout is loaded again, and with it their places, when the screen or the interface changes.
void AlignNames() {
  Box strip;
  if (g_panel.nameStrip == 0 || !GadgetBox(g_panel.nameStrip, &strip)) {
    return;
  }
  std::int32_t status = 0;
  for (size_t i = 0; i < g_rows.size() && i < g_panel.rows.size(); ++i) {
    const Gadget& row = g_panel.rows[i];
    if (g_rows[i].gadget == g_name.under && row.valid && row.shown && !row.text.empty()) {
      status = row.handle;
    }
  }
  std::int32_t top = 0;
  for (const Gadget* name : {&g_panel.bigName, &g_panel.smallName}) {
    if (name->valid && LineTop(name->handle, strip, status, &top)) {
      MoveTo(name->handle, top);
    }
  }
  std::int32_t under = 0;
  for (const Gadget* aside : {&g_panel.aside, &g_panel.asideSmall}) {
    under = aside->valid && aside->shown && !aside->text.empty() ? aside->handle : under;
  }
  for (const std::uint32_t amount : {kResourceValue, kRateValue}) {
    const std::int32_t handle = Field<std::int32_t>(g_panel.panel, amount);
    under = under == 0 && !ShownText(handle).empty() ? handle : under;
  }
  const std::int32_t owner = Field<std::int32_t>(g_panel.panel, kOwnerName);
  if (!LineTop(owner, strip, under, &top)) {
    return;
  }
  if (const std::int32_t step = MoveTo(owner, top)) {
    for (const std::int32_t handle : {g_panel.ownerBoard, g_panel.ownerColour}) {
      Box box;
      if (handle != 0 && GadgetBox(handle, &box)) {
        MoveTo(handle, box.top + step);
      }
    }
  }
}

bool Applies(const Row& row, const char* proto) {
  if (row.types.empty()) {
    return true;
  }
  for (const TypeFilter* filter : row.types) {
    if (filter->id >= 0 && kProtoIsType(proto, filter->id)) {
      return true;
    }
  }
  return false;
}

std::wstring ResolveLabel(const std::wstring& label) {
  if (!label.empty() && label[0] == L'\x01') {
    return StringById(_wtoi(label.c_str() + 1));
  }
  return ExpandStrings(label);
}

// A text too wide for a line of `budget` characters (VisibleLength) cut in two lines at a space outside markup: of the
// cuts whose first part fits, the one that makes the two lines most even ("600 600 / 200 200", not "600 600 200 /
// 200"). The first part stays in `text`, the rest goes to `rest`. False when it fits, or no space does.
bool SplitToFit(std::wstring* text, std::wstring* rest, size_t budget) {
  if (VisibleLength(*text) <= budget) {
    return false;
  }
  size_t cut = std::wstring::npos;
  size_t best = static_cast<size_t>(-1);
  bool tag = false;
  for (size_t k = 0; k < text->size(); ++k) {
    const wchar_t c = (*text)[k];
    tag = c == L'<' ? true : (c == L'>' ? false : tag);
    if (c != L' ' || tag || k == 0) {
      continue;
    }
    const size_t first = VisibleLength(text->substr(0, k));
    const size_t second = VisibleLength(text->substr(k + 1));
    if (first <= budget && (std::max)(first, second) < best) {
      best = (std::max)(first, second);
      cut = k;
    }
  }
  if (cut == std::wstring::npos) {
    return false;
  }
  *rest = text->substr(cut + 1);
  text->resize(cut);
  return true;
}

// The last selection the rows were written for, and when.
std::int32_t g_lastUnitId = -1;
std::int32_t g_lastCount = -1;
std::int32_t g_lastStacks = -1;
std::int32_t g_lastBigIndex = -2;
ULONGLONG g_lastTick = 0;
constexpr ULONGLONG kRefreshMs = 250;
bool g_busy = false;

void __stdcall MinUiTail(char* panel, const char* selection, const char* unit, bool minimizedBlock) {
  if (g_busy) {
    return;
  }
  ResolvePanel(panel);
  if (!g_panel.any) {
    return;  // a layout without these gadgets: the normal interface, or one that does not use them
  }
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  const std::int32_t unitId = unit == nullptr ? -1 : Field<std::int32_t>(unit, 0x10);
  const std::int32_t count = selection == nullptr ? 0 : Field<std::int32_t>(selection, 0x14);
  // The portraits move with the number of stacks and the current one.
  const std::int32_t stacks = g_stackReads ? Field<std::int32_t>(panel, kStackPlaced + 4) : 0;
  const std::int32_t bigIndex = g_stackReads ? Field<std::int32_t>(panel, kStackBigIndex) : 0;
  const ULONGLONG now = GetTickCount64();
  if (unitId == g_lastUnitId && count == g_lastCount && stacks == g_lastStacks && bigIndex == g_lastBigIndex &&
      now - g_lastTick < kRefreshMs && !(minimizedBlock && g_economy.on && unit != nullptr && g_amounts.unitId != unitId)) {
    // The panel's own fill wrote its original rows and labels again: the key's texts go back over them.
    if (minimizedBlock) {
      g_busy = true;
      JoinAmounts(unit);
      PlaceName(proto != nullptr && count > 0, stacks);
      AlignNames();
      PaintOwner(count > 0 ? unit : nullptr);
      ApplyStockPlan();
      ApplyStockLabels(unit);
      ApplyReplaces();
      g_busy = false;
    }
    return;
  }
  g_lastUnitId = unitId;
  g_lastCount = count;
  g_lastStacks = stacks;
  g_lastBigIndex = bigIndex;
  g_lastTick = now;
  g_busy = true;
  Blockers blockers;
  CollectBlockers(panel, &blockers);
  std::wstring blockedNames;
  // Each row's text first (empty: hidden), then the spills, then the writes.
  std::vector<std::wstring> texts(g_rows.size());
  std::vector<std::wstring> tips(g_rows.size());
  std::vector<bool> open(g_rows.size(), false);  // valid and not covered: the row is written or hidden this fill
  for (size_t i = 0; i < g_rows.size(); ++i) {
    Gadget& gadget = g_panel.rows[i];
    if (!gadget.valid) {
      continue;
    }
    if (!g_rows[i].keep && Blocked(gadget, blockers)) {
      Hide(&gadget);
      blockedNames += L" " + g_rows[i].gadget;
      continue;
    }
    open[i] = true;
    std::wstring value;
    const bool has = proto != nullptr && Applies(g_rows[i], proto) &&
                     (g_rows[i].item != nullptr ? g_rows[i].item->fn(unit, &value)
                                                : RenderTemplate(g_rows[i].text, unit, &value, g_rows[i].lines));
    if (has) {
      texts[i] = ResolveLabel(g_rows[i].label) + value;
      tips[i] = ResolveLabel(g_rows[i].tip);
      if (g_rows[i].fitDrop) {
        const size_t budget = LineBudget(gadget);
        const std::wstring whole = StripMarkup(texts[i]);
        for (size_t cut = texts[i].rfind(L"   "); VisibleLength(texts[i]) > budget && cut != std::wstring::npos;
             cut = texts[i].rfind(L"   ")) {
          texts[i].resize(cut);
          tips[i] = whole;
        }
      }
    }
  }
  for (size_t i = 0; i < g_rows.size(); ++i) {
    const int j = g_rows[i].spillRow;
    if (j >= 0 && open[i] && open[j] && !texts[i].empty() && texts[j].empty()) {
      std::wstring rest;
      if (SplitToFit(&texts[i], &rest, LineBudget(g_panel.rows[i]))) {
        texts[j] = rest;
        tips[j] = tips[i];
      }
    }
  }
  for (size_t i = 0; i < g_rows.size(); ++i) {
    if (!open[i]) {
      continue;
    }
    if (texts[i].empty()) {
      Hide(&g_panel.rows[i]);
    } else {
      SetText(&g_panel.rows[i], texts[i], 0, tips[i]);
    }
  }
  const bool selected = proto != nullptr && selection != nullptr && count > 0;
  bool mirrored = false;
  if (!g_panel.big.empty()) {
    if (!selected) {
      for (Gadget& gadget : g_panel.big) {
        Hide(&gadget);
      }
      g_stockPlan.clear();
    } else {
      mirrored = FillBigRows(selection, unit, minimizedBlock, blockers, &blockedNames);
    }
  }
  if (selected) {
    if (minimizedBlock) {
      ReadAmounts(unit);
    }
    FillColumns(selection, unit, mirrored);
  } else {
    for (Column& column : g_panel.columns) {
      HideColumn(&column);
    }
    for (Gadget& rod : g_panel.rods) {
      SetVisible(&rod, false);
    }
  }
  FillStats(selected ? unit : nullptr);
  if (minimizedBlock) {
    JoinAmounts(selected ? unit : nullptr);
  }
  PlaceName(selected, stacks);
  AlignNames();
  PaintOwner(selected ? unit : nullptr);
  for (auto& state : g_panel.replaces) {
    state.active = minimizedBlock && state.row >= 0 && g_panel.rows[state.row].shown &&
                   !g_panel.rows[state.row].text.empty();
  }
  if (minimizedBlock && proto != nullptr) {
    ApplyStockLabels(unit);
    ApplyReplaces();
  }
  if (!blockedNames.empty() && !blockers.stack.empty()) {
    LogBlocked(blockers, blockedNames);
  }
  g_busy = false;
}

void OnDatabase(char*) {}

}  // namespace

namespace uhc {

Outcome ApplyMinUiStats(const Config& config) {
  const Config::Args* args = config.First("minUIStats");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  if (args->size() > 1) {
    Log(L"minUIStats: expected at most one argument, the rows file; feature not applied");
    return Outcome::kFailed;
  }
  if (!LoadRows(args->empty() ? std::string() : args->front())) {
    return Outcome::kFailed;
  }
  if (!VerifyAll("minUIStats",
                 {&sites::kStatFillHead, &sites::kStatFillMinGate, &sites::kMinResistsUnitGate, &sites::kMinBlockChoice,
                  &sites::kGadgetByName, &sites::kGadgetRef, &sites::kGadgetRelease, &sites::kGadgetShow,
                  &sites::kGadgetHide, &sites::kBStringFromWide, &sites::kBStringFromId, &sites::kBStringSet,
                  &sites::kBStringAssign, &sites::kBStringFree, &sites::kCurrentUnitRef, &sites::kMaxHitpointsGetter,
                  &sites::kLosGetterHead, &sites::kMaxContained, &sites::kIsA, &sites::kAttackListFill,
                  &sites::kResListGet, &sites::kResourceIconText, &sites::kHoldsResource, &sites::kMainResource,
                  &sites::kHeldAmount, &sites::kUnitCarryCapacity, &sites::kProtoFlag})) {
    return Outcome::kFailed;
  }
  if ((g_columns.on || g_stats.on) &&
      !VerifyAll("minUIStats", {&sites::kGadgetLookup, &sites::kGadgetSetTexture, &sites::kGadgetSetBackground,
                                &sites::kDrawableSetPath})) {
    Log(L"minUIStats: a gadget's picture cannot be set; <attackColumns> and <statColumn> off");
    g_columns.on = g_stats.on = false;
  }
  if (g_economy.on && (!g_columns.on || !g_amountLine || !VerifyAll("minUIStats", {&sites::kResourceNameId}))) {
    Log(L"minUIStats: <economyColumns> needs <attackColumns>, <amountLine> and the resources' names; off");
    g_economy.on = false;
  }
  if (!g_name.strip.empty() && !VerifyAll("minUIStats", {&sites::kGadgetMove})) {
    Log(L"minUIStats: the names cannot be moved; <unitName strip> off");
    g_name.strip.clear();
  }
  if (!g_ownerColour.empty() && !VerifyProgressPie("minUIStats")) {
    Log(L"minUIStats: the owner's colour cannot be drawn; <ownerColour> off");
    g_ownerColour.clear();
  }
  g_trickleReads = g_amountLine && AllMatch({&sites::kUnitActionOfType}) &&
                   (AllMatch({&sites::kAutoGatherRateEntry}) || *reinterpret_cast<const std::uint8_t*>(0x0049EBE4) == 0xE9);
  // The build and regeneration items mirror stock code they never write to; they are checked apart, so another DLL
  // that changed that code turns off only these items (each checks its flag), not the key.
  g_buildReads = AllMatch({&sites::kBuildTickRateHead, &sites::kBuildTickScale, &sites::kBuildTickAdd,
                           &sites::kBuildPointsAddCall, &sites::kBuildPointsAdd, &sites::kBuilderFactor,
                           &sites::kRateLookupHead});
  g_regenReads = AllMatch({&sites::kRegenPlayerHead, &sites::kRegenRateRead});
  if (!g_buildReads || !g_regenReads) {
    Log(L"minUIStats: the stock %ls code is not what these items mirror; %ls left empty",
        !g_buildReads ? L"build tick" : L"regeneration", !g_buildReads ? L"buildTime, buildProgress, buildRate" : L"regen");
  }
  g_anyLookup = AllMatch({&sites::kGadgetLookupAny});
  // Where the stack portraits are is read from the panel after the fill placed them; checked apart too, so a
  // changed stack code only stops the rows from making room for the portraits.
  g_stackReads = AllMatch({&sites::kStackFillReset, &sites::kStackFillCurrent, &sites::kStackFillAppend,
                           &sites::kStackLayoutCall, &sites::kStackLayout, &sites::kGadgetLookupAny});
  if (!g_stackReads) {
    Log(L"minUIStats: the stock stack portrait code is not what the rows read; rows are not hidden under portraits");
  }
  g_attackReads = AllMatch({&sites::kStatFillRowCap, &sites::kAttackRowName, &sites::kAttackRowDamage,
                            &sites::kAttackRowTypeIcon, &sites::kAttackRowRange, &sites::kAttackRowSiege,
                            &sites::kAttackRowCold, &sites::kAttackRowModifier, &sites::kAttackRowTyped,
                            &sites::kActionRawName, &sites::kActionRangeEntry});
  if (!g_attackReads) {
    Log(L"minUIStats: the stock attack row code is not what the rows mirror; attacks past the 9th stat row left out");
  }
  g_abilityReads =
      AllMatch({&sites::kAbilityAvailableTest, &sites::kPowerUnitActionStore, &sites::kPowerUnitActionVtable});
  if (!g_abilityReads && g_filterAbilities) {
    Log(L"minUIStats: the stock ability code is not what the rows mirror; ability attacks shown on every unit");
  }
  // Building armor: the minimized block's resists show only for type Unit (0x698BF6). The gate goes only while the
  // armor test after it is stock: another DLL's armor there (a multiarmor of its own) writes a text made for units only
  // ("0 (null)" on a building), so then buildings keep the stock rule and show no resists row.
  const bool buildingArmor = AllMatch({&sites::kMinResistsArmorTest});
  g_armorOther = !buildingArmor;
  if (!buildingArmor) {
    Log(L"minUIStats: another DLL changed the resists armor test (0x698BFC); building armor not shown, unit armor as "
        L"that DLL writes it (the armor items answer nothing; a <statColumn> shows that DLL's text)");
  }
  // The projectiles per reload (projectilesIcon, the projectiles item): as the data writes them (the default), the key
  // registers the tag reader itself, with no effect on combat; as combat fires them (projectiles="combat"), they are
  // what numberOfShots fires, so its own reader is enough. Another DLL on the shared action tag site only leaves the
  // number out.
  const bool shotTags = !g_projectilesData || uhc::unitinfo::RequestShotTags();
  if (!shotTags) {
    Log(L"minUIStats: the action tags cannot be read; projectiles per reload not shown");
  }
  for (TypeFilter* filter : g_filters) {
    if (!RequestAbstractUnitType(filter->name.c_str(), &filter->id)) {
      return Outcome::kFailed;
    }
  }
  if (!RequestAbstractUnitType("Unit", &g_unitTypeId)) {  // the trainPoints item
    return Outcome::kFailed;
  }
  static const std::uint8_t kNops[6] = {0x90, 0x90, 0x90, 0x90, 0x90, 0x90};
  if (!WriteJmp(sites::kStatFillMinGate.va + 0x41, reinterpret_cast<const void*>(&UhcStatFillMinGate), 11) ||
      (buildingArmor && !WriteBytes(sites::kMinResistsUnitGate.va + 0x14, kNops, sizeof(kNops))) ||
      !AddUnitPanelTail(&MinUiTail) ||
      // After the tail hook, which verifies these bytes too: the minimized block also runs for a minimized layout
      // loaded without the profile option.
      !WriteJmp(sites::kMinBlockChoice.va, reinterpret_cast<const void*>(&UhcMinBlockChoice), 11)) {
    return Outcome::kFailed;
  }
  int refs = 0;
  for (const ItemInfo& item : kItems) {
    refs += AddDataRef(item.ref, kDataRefString, item.provider) ? 1 : 0;
  }
  Log(L"minUIStats: %u rows and %ls from %ls; %ls; %d data refs {uhc...} (UI only); rows give way to the stack "
      L"portraits and %u avoid gadgets; %u stock labels; attack rows: %ls, %ls, %ls, ability attacks %ls",
      static_cast<unsigned>(g_rows.size()), g_big.on ? L"the normal interface's stat rows" : L"no stat rows",
      g_file.c_str(), buildingArmor ? L"building armor shown in the minimized panel's resists" : L"no building armor",
      refs, static_cast<unsigned>(g_avoid.size()), static_cast<unsigned>(g_labels.size()),
      g_big.takeStock ? L"the original ones written by the key" : L"the original ones kept",
      g_big.rofIcon.empty() ? L"no ROF" : L"ROF after the damage",
      g_big.projectilesIcon.empty() ? L"no projectiles"
      : !shotTags                   ? L"no projectiles (tags not read)"
      : g_projectilesData           ? L"projectiles per reload after it (the tags as the data writes them)"
                                    : L"projectiles per reload after it (as numberOfShots fires them)",
      g_filterAbilities && g_abilityReads ? L"only when enabled" : L"all");
  Log(L"minUIStats: multipliers %ls; help text lines for ROF %ls and projectiles %ls",
      g_big.trimZeros ? L"without their trailing zeros" : L"as written", g_big.rofTip.empty() ? L"off" : L"on",
      g_big.projectilesTip.empty() ? L"off" : L"on");
  (void)&OnDatabase;
  return Outcome::kApplied;
}

}  // namespace uhc
