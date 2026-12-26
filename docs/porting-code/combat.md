# Code for WoL: Combat

Generated from `src/` by `tools/porting_code.py`. Don't edit this page: change `src/` and run the
script. The code is under the [MIT license](../../LICENSE): keep the notice when you copy it.

Read the [porting guide](../porting-to-another-dll.md) first: it says what each hook expects and what it must preserve.
Every feature also needs the core [helpers](helpers.md): the site table, patching and the log.

Contents:
- [dodgeAnyUnit, dodgeSoundSet and criticalSoundSet](#dodgeanyunit-dodgesoundset-and-criticalsoundset)
- [damageOverTime](#damageovertime)
- [shieldAuras](#shieldauras)
- [damagePropagation](#damagepropagation)
- [spreadAnyAccuracy](#spreadanyaccuracy)
- [desperateFight](#desperatefight)
- [containedUnitsROF](#containedunitsrof)
- [numberOfShots](#numberofshots)
- [multiLaunchpoint](#multilaunchpoint)
- [retargetInAction](#retargetinaction)
- [handReachCharge and handChargeRetarget](#handreachcharge-and-handchargeretarget)
- [powerShots](#powershots)
- [attackTargetLock](#attacktargetlock)
- [turretArc](#turretarc)
- [accuracyTechs](#accuracytechs)
- [broadsideMuzzleLimit](#broadsidemuzzlelimit)
- [broadsideSoundSet](#broadsidesoundset)
- [broadsideArc and broadsideBothSides](#broadsidearc-and-broadsidebothsides)
- [snareOnlyHitUnit](#snareonlyhitunit)
- [cantBeSlowed](#cantbeslowed)
- [snareValues](#snarevalues)
- [stealthTargeting](#stealthtargeting)
- [attackOrderApproach](#attackorderapproach)
- [directionalAttack](#directionalattack)
- [killBountyTechs, resourceBounty and teamKillBounty](#killbountytechs-resourcebounty-and-teamkillbounty)
- [pillageGold](#pillagegold)
- [auraStacking](#aurastacking)
- [veterancyBonus](#veterancybonus)
- [killSpawn](#killspawn)
- [partisans](#partisans)
- [lowHitpointHeal](#lowhitpointheal)
- [detonationDeath](#detonationdeath)
- [impactBoneFix](#impactbonefix)
- [customImpactTypes](#customimpacttypes)

## dodgeAnyUnit, dodgeSoundSet and criticalSoundSet

Contract: [dodgeAnyUnit, dodgeSoundSet and criticalSoundSet](../porting-to-another-dll.md#dodgeanyunit-dodgesoundset-and-criticalsoundset).

Besides the core helpers, it needs: [`prototags.h`](helpers.md#proto-tags), [`techsubtypes.h`](helpers.md#tech-subtypes), [`unittypes.h`](helpers.md#extra-abstract-unit-types).

Sites: `SyncRandom` `0x407CE7` (64 B), `IsA` `0x44D7FA` (105 B), `DodgeTest` `0x49ACAA` (110 B), `DodgeProtoCheck` `0x49ACE5` (12 B), `DodgeCaller` `0x49AF98` (146 B), `DodgeCall` `0x49B023` (7 B), `DamageTypeLoad` `0x52D454` (81 B), `TechByName` `0x600BE1` (16 B), `DodgeRollPath` `0x6A249C` (437 B), `DodgeTechCheck` `0x6A249C` (10 B), `DodgeSound` `0x6A2628` (8 B), `CriticalSound` `0x6A2A9A` (8 B), `TechActive` `0x94AF27` (51 B).

### src/features/dodge.cpp

```cpp
// dodgeAnyUnit / dodgeChance / dodgeSoundSet / criticalSoundSet.
//
// Stock lets a hit be dodged (no damage, 15 % of the time, while the target's player has the tech
// ypDodge active) only when the target is one of the three ypMonkJapanese protos: FUN_0049ACAA
// compares the proto ID with IDs cached at database+5E88h..5E90h. dodgeAnyUnit adds a marker
// unittype (default AbstractDodge): a unit whose proto has it takes the same stock path, so the
// tech, the roll, the floating text and the sound are unchanged.
//
// The dodge plays the sound set "PowerEvade" and a critical hit "PowerCriticalStrike" (both in
// soundsetsy.xml), whatever the unit. dodgeSoundSet <UnitType> <SoundSet> and criticalSoundSet
// <UnitType> <SoundSet> choose another set per unit type (or proto name): the first matching
// line wins, a unit that matches none keeps the stock set. A dodge sound belongs to the unit
// that dodged; a critical sound to the attacker. The hooks are in hooks/dodge_hooks.asm.
//
// dodgeChance <UnitType> <percent> [tech <TechName> | notech] [ranged | melee | all] [log], one
// rule per line, in cfg order; the first rule whose type the hit unit has, and whose filter the
// hit's damage type passes, decides: the tech (default ypDodge, as stock) must be active for the
// unit's player, then the stock synced roll 0x407CE7 on stream 2, here over [0, 999], dodges when
// it is below percent x 10. A dodge takes the stock path's end (0x6A24FC): the floating text, the
// sound and "true". A rule's units dodge with or without the dodgeAnyUnit marker; a unit no rule
// matches keeps the behaviour of the other keys (the marker's stock path, or the Japanese monks).
// The damage type of the hit is the byte +5 of the action's damage info ([action+24h]), the
// caller's EDI (FUN_0048649F, 0x49AF98..0x49B023): its index in damagetypes.xml. Tech and damage
// type names are resolved on the first test after each data load, so every machine resolves the
// same names from the same data; an unknown name is logged and disables its rule.
//
// The proto tags <CanDodgeAttacks>1</CanDodgeAttacks> and <DodgeChance>percent</DodgeChance> (the
// names another edition of the game uses) mark a proto in the data instead of the cfg: with the
// first, the unit dodges every hit type with the percent of the second (15 if absent), no tech
// needed; they are read with dodgeAnyUnit on and come before the cfg rules. Two tech effects of
// type="Data" change that for one player's copy of the proto: subtype="EnableDodge" (0 off, else on;
// base: the tag) and subtype="DodgeChance" (the percent; base: the tag's, or 15).
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../prototags.h"
#include "../techsubtypes.h"
#include "../unittypes.h"

#include <unordered_map>

namespace {

using ProtoIsTypeFn = bool(__thiscall*)(const char* proto, std::int32_t typeId);
using TechByNameFn = std::int32_t(__thiscall*)(const char* database, const char* name);
using TechActiveFn = bool(__thiscall*)(const char* techStatus, std::int32_t playerId, std::int32_t techId);
using SyncRandomFn = std::int32_t(__thiscall*)(void* rng, std::int32_t stream, std::int32_t max);
const auto kProtoIsType = reinterpret_cast<ProtoIsTypeFn>(0x0044D7FA);
const auto kTechByName = reinterpret_cast<TechByNameFn>(0x00600BE1);
const auto kTechActive = reinterpret_cast<TechActiveFn>(0x0094AF27);
const auto kSyncRandom = reinterpret_cast<SyncRandomFn>(0x00407CE7);
void* const kSyncRng = reinterpret_cast<void*>(0x00C66588);  // the stock dodge rolls stream 2 of it
using EffectValueFn = void(__cdecl*)(std::uint8_t relativity, float* target, float base, float amount, bool unapply);
const auto kEffectValue = reinterpret_cast<EffectValueFn>(0x007F892A);
constexpr std::uint32_t kGameGlobal = 0x00C66234;             // game; +13Ch world, +140h database

// What UhcDodgeDecide tells the hook at 0x49ACE5 (hooks/dodge_hooks.asm).
enum Decision : std::int32_t {
  kStockCompares = 0,  // stock: only the three ypMonkJapanese protos go on
  kStockPath = 1,      // the dodgeAnyUnit marker: the stock path (ypDodge, 15 %)
  kDodged = 2,         // the end of the stock path: floating text, sound, true
  kNotDodged = 3,      // false
};

// The stock sound set names the two pushes replace (0xBD74E0, 0xBD7518).
const char* const kStockDodgeSound = reinterpret_cast<const char*>(0x00BD74E0);
const char* const kStockCriticalSound = reinterpret_cast<const char*>(0x00BD7518);

struct SoundRule {
  std::string type;   // unittype or proto name, as written in uhc.cfg
  std::string sound;  // sound set name
  std::int32_t id = -1;
};

struct ChanceRule {
  std::string type;              // unittype or proto name, as written in uhc.cfg
  std::int32_t permille = 0;     // the percent x 10, 0..1000
  std::string tech = "ypDodge";  // empty with notech
  std::string damage;            // "Hand" (melee), "Ranged" (ranged) or empty (all)
  std::int32_t typeId = -1;      // set on each data load
  // Resolved on the first test after each data load (g_generation).
  std::uint32_t generation = 0;
  std::int32_t techId = -1;
  std::int32_t damageType = -1;
  bool disabled = false;
};

struct ProtoDodge {
  bool enabled = false;         // <CanDodgeAttacks>
  std::int32_t permille = 150;  // <DodgeChance>, percent x 10
};
std::unordered_map<std::int32_t, ProtoDodge> g_protoDodge;  // by proto ID; the load writes it

struct TechDodge {
  std::int32_t id = -1;   // the proto ID the copy had: a reused pointer with another ID is ignored
  float enabled = -1.0f;  // -1: no tech touched it
  float percent = -1.0f;
};
std::unordered_map<const char*, TechDodge> g_techDodge;  // by the player's copy of the proto

// Never resized after the features are applied: the hooks read them from the game thread.
std::vector<SoundRule> g_dodgeSounds;
std::vector<SoundRule> g_criticalSounds;
std::vector<ChanceRule> g_chanceRules;
std::uint32_t g_generation = 1;  // raised on each data load
bool g_log = false;        // "dodgeAnyUnit ... log": also log which sound set each dodge or critical plays
bool g_chanceLog = false;  // "dodgeChance ... log": every roll

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

const char* ProtoName(const char* unit) {
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name == nullptr ? "?" : name;
}

const char* PickSound(const std::vector<SoundRule>& rules, const char* unit, const char* stock, const wchar_t* what) {
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  const char* sound = stock;
  if (proto != nullptr) {
    for (const SoundRule& rule : rules) {
      if (rule.id >= 0 && kProtoIsType(proto, rule.id)) {
        sound = rule.sound.c_str();
        break;
      }
    }
  }
  if (g_log) {
    uhc::Log(L"%ls: unit %d (%hs) plays sound set %hs", what, unit == nullptr ? -1 : Field<std::int32_t>(unit, 0x10),
             ProtoName(unit), sound);
  }
  return sound;
}

// Reads every "<key> <UnitType> <SoundSet>" line; false if a line is malformed.
bool ParseSoundRules(const uhc::Config& config, const char* key, std::vector<SoundRule>* rules) {
  const auto* lines = config.All(key);
  if (lines == nullptr) {
    return true;
  }
  for (const uhc::Config::Args& args : *lines) {
    if (args.size() != 2) {
      uhc::Log(L"%hs: expected \"%hs <UnitType> <SoundSet>\", got %u argument(s); feature not applied", key, key,
               static_cast<unsigned>(args.size()));
      return false;
    }
    rules->push_back({args[0], args[1]});
  }
  return true;
}

// "15", "2.5", "0", "100": a percent with at most one decimal.
bool ParsePercent(const std::string& text, std::int32_t* permille) {
  char* end = nullptr;
  const double value = std::strtod(text.c_str(), &end);
  if (text.empty() || end != text.c_str() + text.size() || !(value >= 0.0) || value > 100.0) {
    return false;
  }
  const double tenths = value * 10.0;
  if (std::fabs(tenths - std::floor(tenths + 0.5)) > 1e-6) {
    return false;
  }
  *permille = static_cast<std::int32_t>(std::floor(tenths + 0.5));
  return true;
}

// Reads every "dodgeChance <UnitType> <percent> [tech <TechName> | notech] [ranged | melee | all]
// [log]" line; false (logged) if one is malformed.
bool ParseChanceRules(const uhc::Config& config) {
  const auto* lines = config.All("dodgeChance");
  if (lines == nullptr) {
    return true;
  }
  for (const uhc::Config::Args& args : *lines) {
    ChanceRule rule;
    if (args.size() < 2 || !ParsePercent(args[1], &rule.permille)) {
      const std::string why = args.empty() ? "no argument" : args.size() < 2 ? "no percent" : "bad percent " + args[1];
      uhc::Log(L"dodgeChance: expected \"dodgeChance <UnitType> <percent 0-100> [tech <TechName> | notech] [ranged | "
               L"melee | all] [log]\" (%hs); feature not applied",
               why.c_str());
      return false;
    }
    rule.type = args[0];
    bool techGiven = false;
    bool filterGiven = false;
    for (std::size_t i = 2; i < args.size(); ++i) {
      const char* arg = args[i].c_str();
      if (_stricmp(arg, "log") == 0) {
        g_chanceLog = true;
      } else if (!techGiven && _stricmp(arg, "notech") == 0) {
        rule.tech.clear();
        techGiven = true;
      } else if (!techGiven && _stricmp(arg, "tech") == 0 && i + 1 < args.size()) {
        rule.tech = args[++i];
        techGiven = true;
      } else if (!filterGiven && (_stricmp(arg, "ranged") == 0 || _stricmp(arg, "melee") == 0 ||
                                  _stricmp(arg, "all") == 0)) {
        rule.damage = _stricmp(arg, "ranged") == 0 ? "Ranged" : _stricmp(arg, "melee") == 0 ? "Hand" : "";
        filterGiven = true;
      } else {
        uhc::Log(L"dodgeChance %hs: unexpected argument %hs (expected: [tech <TechName> | notech] [ranged | melee | "
                 L"all] [log]); feature not applied",
                 rule.type.c_str(), arg);
        return false;
      }
    }
    g_chanceRules.push_back(rule);
  }
  return true;
}

void NewDatabase(char*) { ++g_generation; }

const char* Database() {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  return game == nullptr ? nullptr : Field<const char*>(game, 0x140);
}

// The index of a damage type in the database's list [db+44h] (count [db+48h]; entries of 10h bytes,
// the name at +4, from damagetypes.xml), -1 if absent.
std::int32_t DamageTypeIndex(const char* database, const char* name) {
  const auto* entries = Field<const char* const*>(database, 0x44);
  const std::int32_t count = Field<std::int32_t>(database, 0x48);
  for (std::int32_t i = 0; entries != nullptr && i < count; ++i) {
    const char* entry = entries[i];
    const char* entryName = entry == nullptr ? nullptr : Field<const char*>(entry, 4);
    if (entryName != nullptr && _stricmp(entryName, name) == 0) {
      return i;
    }
  }
  return -1;
}

// On the first test after a data load: the rule's tech and damage type IDs; an unknown name is
// logged and disables the rule until the next load.
void Resolve(ChanceRule& rule, std::size_t index) {
  rule.generation = g_generation;
  rule.disabled = false;
  rule.techId = -1;
  rule.damageType = -1;
  const char* database = Database();
  if (database == nullptr) {
    rule.disabled = true;
    return;
  }
  if (!rule.tech.empty()) {
    rule.techId = kTechByName(database, rule.tech.c_str());
    if (rule.techId < 0) {
      uhc::Log(L"dodgeChance: rule %u (%hs): no tech named %hs; rule disabled", static_cast<unsigned>(index + 1),
               rule.type.c_str(), rule.tech.c_str());
      rule.disabled = true;
    }
  }
  if (!rule.damage.empty()) {
    rule.damageType = DamageTypeIndex(database, rule.damage.c_str());
    if (rule.damageType < 0) {
      uhc::Log(L"dodgeChance: rule %u (%hs): no damage type %hs in damagetypes.xml; rule disabled",
               static_cast<unsigned>(index + 1), rule.type.c_str(), rule.damage.c_str());
      rule.disabled = true;
    }
  }
  if (g_chanceLog && !rule.disabled) {
    uhc::Log(L"dodgeChance: rule %u (%hs): %.1f %%, tech %hs (ID %d), damage type %hs (index %d)",
             static_cast<unsigned>(index + 1), rule.type.c_str(), rule.permille / 10.0,
             rule.tech.empty() ? "none" : rule.tech.c_str(), rule.techId,
             rule.damage.empty() ? "any" : rule.damage.c_str(), rule.damageType);
  }
}

// The synced roll over [0, 999], below permille: dodged. 0 % and 100 % roll nothing.
std::int32_t Roll(const char* unit, std::int32_t permille, const wchar_t* label, bool log) {
  std::int32_t roll = -1;
  bool dodged = permille >= 1000;
  if (permille > 0 && permille < 1000) {
    roll = kSyncRandom(kSyncRng, 2, 999);
    dodged = roll < permille;
  }
  if (log) {
    uhc::Log(L"dodgeChance: unit %d (%hs), %ls (%.1f %%): roll %d -> %ls", Field<std::int32_t>(unit, 0x10),
             ProtoName(unit), label, permille / 10.0, roll, dodged ? L"dodged" : L"hit");
  }
  return dodged ? kDodged : kNotDodged;
}

bool __cdecl ReadCanDodgeAttacks(void*, const char* node, char* proto) {
  const wchar_t* text = *reinterpret_cast<const wchar_t* const*>(node + 0x14);
  const std::int32_t id = Field<std::int32_t>(proto, 8);
  g_protoDodge[id].enabled = text == nullptr || text[0] == L'\0' || _wtoi(text) != 0;
  if (g_log) {
    uhc::Log(L"dodgeAnyUnit: proto %d %ls (CanDodgeAttacks)", id, g_protoDodge[id].enabled ? L"can dodge" : L"cannot dodge");
  }
  return true;
}

bool __cdecl ReadDodgeChance(void*, const char* node, char* proto) {
  const wchar_t* text = *reinterpret_cast<const wchar_t* const*>(node + 0x14);
  const std::int32_t id = Field<std::int32_t>(proto, 8);
  wchar_t* end = nullptr;
  const double percent = text == nullptr ? -1.0 : std::wcstod(text, &end);
  if (text == nullptr || end == text || !(percent >= 0.0) || !(percent <= 100.0)) {
    uhc::Log(L"dodgeAnyUnit: proto %d: <DodgeChance> needs a percent from 0 to 100, ignored", id);
    return true;
  }
  g_protoDodge[id].permille = static_cast<std::int32_t>(std::lround(percent * 10.0));
  if (g_log) {
    uhc::Log(L"dodgeAnyUnit: proto %d dodges %.1f %% (DodgeChance)", id, percent);
  }
  return true;
}

// The tag's values for a proto ID, as the base of the tech subtypes.
ProtoDodge TagOf(const char* proto) {
  const auto found = g_protoDodge.find(Field<std::int32_t>(proto, 8));
  return found == g_protoDodge.end() ? ProtoDodge{} : found->second;
}

void ChangeDodgeTech(char* proto, float* field, float base, float amount, std::uint8_t relativity, bool unapply,
                     const wchar_t* name) {
  if (*field < 0.0f) {
    *field = base;
  }
  const float before = *field;
  kEffectValue(relativity, field, base, amount, unapply);
  if (g_log || g_chanceLog) {
    uhc::Log(L"dodgeAnyUnit: proto %d, tech subtype %ls, relativity %u, amount %g%ls: %g -> %g",
             Field<std::int32_t>(proto, 8), name, relativity, static_cast<double>(amount),
             unapply ? L" (removed)" : L"", static_cast<double>(before), static_cast<double>(*field));
  }
}

TechDodge& TechSlot(char* proto) {
  TechDodge& slot = g_techDodge[proto];
  const std::int32_t id = Field<std::int32_t>(proto, 8);
  if (slot.id != id) {
    slot = TechDodge{};
    slot.id = id;
  }
  return slot;
}

void ChangeEnableDodge(char* proto, const char* base, float amount, std::uint8_t relativity, bool unapply) {
  ChangeDodgeTech(proto, &TechSlot(proto).enabled, TagOf(base).enabled ? 1.0f : 0.0f, amount, relativity, unapply,
                  L"EnableDodge");
}

void ChangeDodgeChance(char* proto, const char* base, float amount, std::uint8_t relativity, bool unapply) {
  ChangeDodgeTech(proto, &TechSlot(proto).percent, static_cast<float>(TagOf(base).permille) / 10.0f, amount,
                  relativity, unapply, L"DodgeChance");
}

void ForgetTechDodge(char*) { g_techDodge.clear(); }

// The matched rule decides: its tech, then the synced roll over [0, 999]. 0 % and 100 % roll
// nothing.
std::int32_t RollRule(const char* unit, const ChanceRule& rule, std::size_t index) {
  if (rule.techId >= 0) {
    const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
    const char* world = game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
    const char* techStatus = world == nullptr ? nullptr : Field<const char*>(world, 0x7C);
    const char* player = Field<const char*>(unit, 0x44);
    if (techStatus == nullptr || player == nullptr ||
        !kTechActive(techStatus, Field<std::int32_t>(player, 0), rule.techId)) {
      if (g_chanceLog) {
        uhc::Log(L"dodgeChance: unit %d (%hs), rule %u: tech %hs not active -> hit", Field<std::int32_t>(unit, 0x10),
                 ProtoName(unit), static_cast<unsigned>(index + 1), rule.tech.c_str());
      }
      return kNotDodged;
    }
  }
  wchar_t label[24];
  swprintf_s(label, L"rule %u", static_cast<unsigned>(index + 1));
  return Roll(unit, rule.permille, label, g_chanceLog);
}

bool RequestRuleTypes(std::vector<SoundRule>* rules) {
  for (SoundRule& rule : *rules) {
    if (!uhc::RequestAbstractUnitType(rule.type.c_str(), &rule.id)) {
      return false;
    }
  }
  return true;
}

}  // namespace

extern "C" {
std::int32_t g_uhcDodgeType = -1;

void UhcDodgeProtoHook();
void UhcDodgeCallHook();
void UhcDodgeSoundHook();
void UhcCriticalSoundHook();

// From the hook at 0x49ACE5, for every hit that reaches the proto test of FUN_0049ACAA (database,
// player and world present). damageInfo: the caller's [action+24h], or null.
std::int32_t __stdcall UhcDodgeDecide(const char* unit, const char* damageInfo) {
  const char* proto = Field<const char*>(unit, 0x5C);
  if (proto == nullptr) {
    return kStockCompares;
  }
  const std::int32_t damageType = damageInfo == nullptr ? -1 : Field<std::uint8_t>(damageInfo, 5);
  if (!g_protoDodge.empty() || !g_techDodge.empty()) {
    const auto tagged = g_protoDodge.find(Field<std::int32_t>(proto, 8));
    bool enabled = tagged != g_protoDodge.end() && tagged->second.enabled;
    std::int32_t permille = tagged != g_protoDodge.end() ? tagged->second.permille : 150;
    auto tech = g_techDodge.find(proto);  // the copy of this player
    if (tech != g_techDodge.end() && tech->second.id != Field<std::int32_t>(proto, 8)) {
      tech = g_techDodge.end();  // the pointer was another proto's copy
    }
    if (tech != g_techDodge.end()) {
      if (tech->second.enabled >= 0.0f) {
        enabled = tech->second.enabled != 0.0f;
      }
      if (tech->second.percent >= 0.0f) {
        const long value = std::lround(tech->second.percent * 10.0f);
        permille = value < 0 ? 0 : value > 1000 ? 1000 : static_cast<std::int32_t>(value);
      }
    }
    if (enabled) {
      return Roll(unit, permille, tech != g_techDodge.end() ? L"CanDodgeAttacks, by tech" : L"CanDodgeAttacks",
                  g_chanceLog || g_log);
    }
  }
  for (std::size_t i = 0; i < g_chanceRules.size(); ++i) {
    ChanceRule& rule = g_chanceRules[i];
    if (rule.generation != g_generation) {
      Resolve(rule, i);
    }
    if (rule.disabled || rule.typeId < 0 || !kProtoIsType(proto, rule.typeId)) {
      continue;
    }
    if (rule.damageType >= 0 && damageType != rule.damageType) {
      continue;
    }
    return RollRule(unit, rule, i);
  }
  if (g_uhcDodgeType >= 0 && kProtoIsType(proto, g_uhcDodgeType)) {
    return kStockPath;
  }
  return kStockCompares;
}

void __stdcall UhcDodgeLogHit(const char* unit) {
  uhc::Log(L"dodgeAnyUnit: unit %d (%hs) dodged a hit", Field<std::int32_t>(unit, 0x10), ProtoName(unit));
}

const char* __stdcall UhcDodgeSoundFor(const char* unit) {
  return PickSound(g_dodgeSounds, unit, kStockDodgeSound, L"dodgeSoundSet");
}

const char* __stdcall UhcCriticalSoundFor(const char* unit) {
  return PickSound(g_criticalSounds, unit, kStockCriticalSound, L"criticalSoundSet");
}
}

namespace uhc {

Outcome ApplyDodge(const Config& config) {
  const Config::Args* dodge = config.First("dodgeAnyUnit");
  const bool sounds = config.Has("dodgeSoundSet") || config.Has("criticalSoundSet");
  const bool chance = config.Has("dodgeChance");
  if (dodge == nullptr && !sounds && !chance) {
    return Outcome::kNotConfigured;
  }

  std::string typeName = "AbstractDodge";
  bool typeGiven = false;
  bool log = false;
  if (dodge != nullptr) {
    for (const std::string& arg : *dodge) {
      if (_stricmp(arg.c_str(), "log") == 0) {
        log = true;
      } else if (!typeGiven) {
        typeName = arg;
        typeGiven = true;
      } else {
        Log(L"dodgeAnyUnit: unexpected argument %hs (expected: [UnitType] [log]); feature not applied", arg.c_str());
        return Outcome::kFailed;
      }
    }
  }
  g_log = log;
  if (!ParseSoundRules(config, "dodgeSoundSet", &g_dodgeSounds) ||
      !ParseSoundRules(config, "criticalSoundSet", &g_criticalSounds) || !ParseChanceRules(config)) {
    return Outcome::kFailed;
  }

  if (!VerifyAll("dodgeAnyUnit", {&sites::kDodgeProtoCheck, &sites::kDodgeTechCheck, &sites::kDodgeCall,
                                  &sites::kDodgeSound, &sites::kCriticalSound})) {
    return Outcome::kFailed;
  }
  // The cfg rules and the proto tags both roll: the roll's sites are checked for either.
  if ((chance || dodge != nullptr) &&
      !VerifyAll("dodgeChance", {&sites::kDodgeTest, &sites::kDodgeRollPath, &sites::kDodgeCaller,
                                 &sites::kSyncRandom, &sites::kTechActive, &sites::kTechByName,
                                 &sites::kDamageTypeLoad, &sites::kIsA})) {
    return Outcome::kFailed;
  }
  if (dodge != nullptr && (!AddProtoTagHandler("CanDodgeAttacks", &ReadCanDodgeAttacks) ||
                           !AddProtoTagHandler("DodgeChance", &ReadDodgeChance) ||
                           !AddTechSubtype("EnableDodge", &ChangeEnableDodge) ||
                           !AddTechSubtype("DodgeChance", &ChangeDodgeChance) || !OnDatabaseLoad(&ForgetTechDodge))) {
    return Outcome::kFailed;
  }

  // The proto test hook serves dodgeAnyUnit and dodgeChance.
  if ((dodge != nullptr || chance) &&
      !WriteJmp(sites::kDodgeProtoCheck.va, reinterpret_cast<const void*>(&UhcDodgeProtoHook), 6)) {
    return Outcome::kFailed;
  }
  if (chance) {
    for (ChanceRule& rule : g_chanceRules) {
      if (!RequestAbstractUnitType(rule.type.c_str(), &rule.typeId)) {
        return Outcome::kFailed;
      }
    }
    if (!OnDatabaseLoad(&NewDatabase)) {
      return Outcome::kFailed;
    }
    for (std::size_t i = 0; i < g_chanceRules.size(); ++i) {
      const ChanceRule& rule = g_chanceRules[i];
      Log(L"dodgeChance: rule %u: units of %hs dodge %.1f %% of %hs hits%hs%hs (multiplayer unverified)",
          static_cast<unsigned>(i + 1), rule.type.c_str(), rule.permille / 10.0,
          rule.damage.empty() ? "all" : rule.damage == "Hand" ? "melee" : "ranged",
          rule.tech.empty() ? ", no tech needed" : ", with tech ", rule.tech.c_str());
    }
    if (g_chanceLog) {
      Log(L"dodgeChance: every roll logged");
    }
  }

  if (dodge != nullptr) {
    if (!RequestAbstractUnitType(typeName.c_str(), &g_uhcDodgeType)) {
      return Outcome::kFailed;
    }
    if (log && !WriteCall(sites::kDodgeCall.va, reinterpret_cast<const void*>(&UhcDodgeCallHook))) {
      return Outcome::kFailed;
    }
    Log(L"dodgeAnyUnit: units of unittype %hs can dodge like ypMonkJapanese (tech ypDodge, 15 %%)%ls "
        L"(multiplayer unverified)",
        typeName.c_str(), log ? L", every dodge logged" : L"");
  }
  if (!g_dodgeSounds.empty()) {
    if (!RequestRuleTypes(&g_dodgeSounds) ||
        !WriteJmp(sites::kDodgeSound.va, reinterpret_cast<const void*>(&UhcDodgeSoundHook), 5)) {
      return Outcome::kFailed;
    }
    for (const SoundRule& rule : g_dodgeSounds) {
      Log(L"dodgeSoundSet: units of %hs play sound set %hs when they dodge", rule.type.c_str(), rule.sound.c_str());
    }
  }
  if (!g_criticalSounds.empty()) {
    if (!RequestRuleTypes(&g_criticalSounds) ||
        !WriteJmp(sites::kCriticalSound.va, reinterpret_cast<const void*>(&UhcCriticalSoundHook), 5)) {
      return Outcome::kFailed;
    }
    for (const SoundRule& rule : g_criticalSounds) {
      Log(L"criticalSoundSet: units of %hs play sound set %hs when they land a critical hit", rule.type.c_str(),
          rule.sound.c_str());
    }
  }
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/dodge_hooks.asm

```asm
; Hooks for dodgeAnyUnit, dodgeChance, dodgeSoundSet and criticalSoundSet. Entered through a jmp (or, for the
; log wrapper, a call) written over the stock code; each leaves through an explicit jmp to a
; verified continuation (docs/engine-symbols.md, "Dodge and critical hits").
.686
.model flat, c
option casemap :none

include common.inc

EXTERNDEF g_uhcDodgeType:SDWORD      ; marker unittype ID, set on each database load; -1 before

UhcDodgeLogHit PROTO STDCALL unit:DWORD
UhcDodgeDecide PROTO STDCALL unit:DWORD, damageInfo:DWORD   ; EAX: DECIDE_*
UhcDodgeSoundFor PROTO STDCALL unit:DWORD
UhcCriticalSoundFor PROTO STDCALL unit:DWORD

.data
dodgePath       dd 006A249Ch    ; the dodge: push "ypDodge" / tech lookup / 15 % roll
protoCompares   dd 0049ACEBh    ; stock: cmp eax,[ecx+5E88h] ... the three Japanese monk IDs
dodgeStock      dd 0049ACAAh    ; bool thiscall(unit): the dodge test the damage function calls
dodgeShown      dd 006A24FCh    ; after the stock roll: floating text, sound set, mov al,1 / ret
dodgeNone       dd 0049AD0Fh    ; pop edi / pop ebx / xor al,al / pop esi / add esp,78h / ret

DECIDE_STOCK_COMPARES EQU 0     ; UhcDodgeDecide's answers (dodge.cpp, Decision)
DECIDE_STOCK_PATH     EQU 1
DECIDE_DODGED         EQU 2
DECIDE_NOT_DODGED     EQU 3
dodgeSoundNext  dd 006A262Dh    ; add esi,14h / push esi / call 4AA24Ch (play sound set)
critSoundNext   dd 006A2A9Fh    ; lea eax,[ebx+14h] / push eax / call 4AA24Ch (play sound set)

.code

; Replaces 0x49ACE5..0x49ACEA (mov eax,[esi+5Ch] / mov eax,[eax+4]) in FUN_0049ACAA, where only
; the three ypMonkJapanese protos may dodge. ESI = the unit being hit, ECX = database, EBX = its
; player, EDI = [world+7Ch]; [esp] = the caller's EDI, saved at 0x49ACDD: the hit's damage info
; [action+24h] at the only call, 0x49B023 (dodge.cpp). The frame is the stock one and the FPU stack
; is empty. UhcDodgeDecide (dodgeChance's rules, then dodgeAnyUnit's marker) picks the way out:
; the stock compares (the stolen loads redone), the stock dodge path (tech ypDodge, 15 % roll; ECX
; = database and EDI = [world+7Ch] as it expects), the end of that path after its roll (0x6A24FC:
; ESI and EBX are all it reads), or the stock "not dodged" exit. EAX and EDX are written there
; before they are read.
UhcDodgeProtoHook PROC
    TRACE_ONCE "dodge test (0x49ACE5)"
    push ecx                        ; the database
    push dword ptr [esp+4]          ; the damage info (the caller's EDI)
    push esi                        ; the unit being hit
    call UhcDodgeDecide
    pop ecx
    cmp eax, DECIDE_DODGED
    je dodged
    cmp eax, DECIDE_NOT_DODGED
    je notDodged
    cmp eax, DECIDE_STOCK_PATH
    je stockPath
    mov eax, dword ptr [esi+5Ch]    ; stolen 0x49ACE5
    mov eax, dword ptr [eax+4]      ; stolen 0x49ACE8
    jmp protoCompares
stockPath:
    jmp dodgePath
dodged:
    jmp dodgeShown
notDodged:
    jmp dodgeNone
UhcDodgeProtoHook ENDP

; Called instead of 0x49ACAA by the call at 0x49B023 (only with "dodgeAnyUnit … log"), so it
; returns to 0x49B028 (test al,al). ECX = the unit being hit. Logs every dodge; EAX, ECX and EDX
; are not preserved by a call in the stock code either.
UhcDodgeCallHook PROC
    TRACE_ONCE "dodgeAnyUnit log (0x49B023)"
    push ecx
    call dodgeStock
    pop ecx
    test al, al
    je done
    push eax
    push ecx
    call UhcDodgeLogHit
    pop eax
done:
    ret
UhcDodgeCallHook ENDP

; Replaces 0x6A2628 (push "PowerEvade") in FUN_0049ACAA, the sound set a dodge plays. ESI = the
; unit that dodged, ECX = game (used by the call that follows), EAX already pushed.
UhcDodgeSoundHook PROC
    TRACE_ONCE "dodgeSoundSet (0x6A2628)"
    push ecx
    push esi
    call UhcDodgeSoundFor           ; -> the configured sound set, or "PowerEvade"
    pop ecx
    push eax
    jmp dodgeSoundNext
UhcDodgeSoundHook ENDP

; Replaces 0x6A2A9A (push "PowerCriticalStrike") in the damage function's critical-hit path.
; EBX = the attacking unit (non-null here), ECX = game, EDX already pushed.
UhcCriticalSoundHook PROC
    TRACE_ONCE "criticalSoundSet (0x6A2A9A)"
    push ecx
    push ebx
    call UhcCriticalSoundFor        ; -> the configured sound set, or "PowerCriticalStrike"
    pop ecx
    push eax
    jmp critSoundNext
UhcCriticalSoundHook ENDP

END
```

## damageOverTime

Contract: [damageOverTime](../porting-to-another-dll.md#damageovertime).

Besides the core helpers, it needs: [`actiontags.h`](helpers.md#action-tags), [`floatingtext.h`](helpers.md#floating-text), [`savedmarkers.h`](helpers.md#state-kept-for-a-saved-game), [`unitinfo.h`](helpers.md#unit-info-for-the-panels), [`unitmodels.h`](helpers.md#models-on-a-unit), [`unittypes.h`](helpers.md#extra-abstract-unit-types), [`worldtick.h`](helpers.md#world-tick).

Sites: `TakeDamageEntry` `0x49B3D9` (14 B), `SnareTargetCheck` `0x4DD1DE` (35 B), `SnareCreate` `0x4DD201` (44 B), `SnareApply` `0x4DD22D` (130 B).

### src/takedamage.h

```cpp
// One wrapper around TakeDamage FUN_0049B3D9 (float thiscall(unit, 13 arguments), ret 34h), shared by every key
// that acts on a hit (damageOverTime, damagePropagation, kothBaseProtection): a single jmp at its entry, whichever of
// those keys are on.
#pragma once

#include <cstdint>

namespace uhc {

// The stock arguments (docs/engine-symbols.md, "Damage and poison" and "Damage propagation survey"). p8, p9, p10,
// p11 and p13 are chars pushed as dwords: only their low byte means something (Flag()).
struct TakeDamageArgs {
  std::int32_t player;    // attacking player ID (-1: none)
  std::int32_t proto;     // attacker's proto ID
  char* action;           // attacker's action, or null
  std::int32_t attacker;  // attacker's unit ID
  float multiplier;       // used when damage <= 0: the damage is computed from the action, times this
  float damage;           // > 0: the damage as given, no armor
  float cap;              // > 1e-6: the damage is capped to it
  std::int32_t p8;        // 1: no notification block (alerts, sounds, the stock wall levelling)
  std::int32_t p9;        // 1: no hit sounds
  std::int32_t p10;       // the unit's own reaction 0x484C72
  std::int32_t p11;       // 1: flinch, HP bar flash, retaliation
  std::int32_t p12;       // -2: no impact drawn
  std::int32_t p13;       // 1: the invulnerability tests
  static bool Flag(std::int32_t value) { return (value & 0xFF) != 0; }
};

// The stock TakeDamage, below the wrapper: no handler or observer sees this call, only the guards. Returns the damage
// dealt.
float TakeDamageStock(char* unit, const TakeDamageArgs& args);

// Asked in the order the keys added them (their kFeatures order); the first that returns true has dealt the hit
// itself (through TakeDamageStock) and put the damage dealt in *dealt, and the stock call is skipped.
using TakeDamageHandler = bool (*)(char* unit, const TakeDamageArgs& args, float* dealt);
// Called after the hit (stock or a handler's) with the original arguments and the damage dealt.
using TakeDamageObserver = void (*)(char* unit, const TakeDamageArgs& args, float dealt);

// Asked by TakeDamageStock before the stock call, so it sees every hit: the game's, a handler's shares and the ticks a
// key deals. The first that returns true cancels that hit: 0 damage, and none of its effects on the unit. It runs at
// every hit of the game: cheapest test first.
using TakeDamageGuard = bool (*)(const char* unit, const TakeDamageArgs& args);

// Each writes the wrapper's jmp the first time (after checking the site's stock bytes) and adds its callback.
bool AddTakeDamageHandler(TakeDamageHandler handler);
bool AddTakeDamageObserver(TakeDamageObserver observer);
bool AddTakeDamageGuard(TakeDamageGuard guard);

}  // namespace uhc
```

### src/takedamage.cpp

```cpp
#include "takedamage.h"

#include <cstddef>

#include "generated/sites.h"
#include "log.h"
#include "patch.h"

namespace {

constexpr std::size_t kMax = 8;

using StockFn = float(__fastcall*)(char* unit, void* unused, std::int32_t player, std::int32_t proto, char* action,
                                   std::int32_t attacker, float multiplier, float damage, float cap, std::int32_t p8,
                                   std::int32_t p9, std::int32_t p10, std::int32_t p11, std::int32_t p12,
                                   std::int32_t p13);

uhc::TakeDamageHandler g_handlers[kMax] = {};
std::size_t g_handlerCount = 0;
uhc::TakeDamageObserver g_observers[kMax] = {};
std::size_t g_observerCount = 0;
uhc::TakeDamageGuard g_guards[kMax] = {};
std::size_t g_guardCount = 0;
bool g_installed = false;

}  // namespace

extern "C" {
void UhcTakeDamageStock();  // hooks/takedamage_hooks.asm: the stolen sub esp,8Ch, then the stock body
void UhcTakeDamageHook();

// Same frame as the stock thiscall: ECX = the unit hit, the 13 stack arguments, ret 34h.
float __fastcall UhcTakeDamage(char* unit, void*, std::int32_t player, std::int32_t proto, char* action,
                               std::int32_t attacker, float multiplier, float damage, float cap, std::int32_t p8,
                               std::int32_t p9, std::int32_t p10, std::int32_t p11, std::int32_t p12,
                               std::int32_t p13) {
  const uhc::TakeDamageArgs args{player, proto, action, attacker, multiplier, damage, cap,
                                 p8,     p9,    p10,    p11,      p12,        p13};
  float dealt = 0.0f;
  bool handled = false;
  for (std::size_t i = 0; i < g_handlerCount && !handled; ++i) {
    handled = g_handlers[i](unit, args, &dealt);
  }
  if (!handled) {
    dealt = uhc::TakeDamageStock(unit, args);
  }
  for (std::size_t i = 0; i < g_observerCount; ++i) {
    g_observers[i](unit, args, dealt);
  }
  return dealt;
}

void* g_uhcTakeDamage = reinterpret_cast<void*>(&UhcTakeDamage);
}

namespace {

bool Install() {
  if (g_installed) {
    return true;
  }
  // sub esp,8Ch at 0x49B3D9; the trampoline re-executes it and goes on at 0x49B3DF.
  if (!uhc::VerifyAll("TakeDamage", {&uhc::sites::kTakeDamageEntry}) ||
      !uhc::WriteJmp(uhc::sites::kTakeDamageEntry.va, reinterpret_cast<const void*>(&UhcTakeDamageHook), 6)) {
    return false;
  }
  g_installed = true;
  return true;
}

}  // namespace

namespace uhc {

float TakeDamageStock(char* unit, const TakeDamageArgs& a) {
  for (std::size_t i = 0; i < g_guardCount; ++i) {
    if (g_guards[i](unit, a)) {
      return 0.0f;
    }
  }
  return reinterpret_cast<StockFn>(&UhcTakeDamageStock)(unit, nullptr, a.player, a.proto, a.action, a.attacker,
                                                         a.multiplier, a.damage, a.cap, a.p8, a.p9, a.p10, a.p11,
                                                         a.p12, a.p13);
}

bool AddTakeDamageHandler(TakeDamageHandler handler) {
  if (g_handlerCount == kMax) {
    Log(L"TakeDamage: more than %u handlers", static_cast<unsigned>(kMax));
    return false;
  }
  if (!Install()) {
    return false;
  }
  g_handlers[g_handlerCount++] = handler;
  return true;
}

bool AddTakeDamageObserver(TakeDamageObserver observer) {
  if (g_observerCount == kMax) {
    Log(L"TakeDamage: more than %u observers", static_cast<unsigned>(kMax));
    return false;
  }
  if (!Install()) {
    return false;
  }
  g_observers[g_observerCount++] = observer;
  return true;
}

bool AddTakeDamageGuard(TakeDamageGuard guard) {
  if (g_guardCount == kMax) {
    Log(L"TakeDamage: more than %u guards", static_cast<unsigned>(kMax));
    return false;
  }
  if (!Install()) {
    return false;
  }
  g_guards[g_guardCount++] = guard;
  return true;
}

}  // namespace uhc
```

### src/hooks/takedamage_hooks.asm

```asm
; The TakeDamage wrapper's entry and trampoline (takedamage.cpp), shared by every key that acts on a hit
; (damageOverTime, damagePropagation). Entered through a jmp written over the stock code at 0x49B3D9.
.686
.model flat, c
option casemap :none

include common.inc

EXTERNDEF g_uhcTakeDamage:DWORD         ; float fastcall(unit, -, the 13 stock arguments)

.data
takeDamageBody      dd 0049B3DFh    ; cmp byte ptr [esp+0C0h],1, after the stolen sub esp,8Ch

.code

; Replaces sub esp,8Ch (6 bytes) at 0x49B3D9, the entry of TakeDamage FUN_0049B3D9 (float thiscall(unit,
; 13 arguments), ret 34h). The frame is unchanged, so the fastcall wrapper receives it as its own: ECX = the
; unit hit, the stack arguments in place.
UhcTakeDamageHook PROC
    TRACE_ONCE "TakeDamage (0x49B3D9)"
    jmp g_uhcTakeDamage
UhcTakeDamageHook ENDP

; The stock TakeDamage for the wrapper and for keys that deal damage of their own: the stolen instruction, then
; the rest of the function.
UhcTakeDamageStock PROC
    sub esp, 8Ch
    jmp takeDamageBody
UhcTakeDamageStock ENDP

END
```

### src/features/damageovertime.cpp

```cpp
// damageOverTime: poison. A <ProtoAction> in protoy.xml that lists
// <AttachProtoUnit>X</AttachProtoUnit> attaches proto unit X to every unit it damages. For X's
// <Lifespan> seconds the damaged unit then takes, every ROF seconds, the damage of X's
// ProtoAction "Attaching", computed by the stock TakeDamage (damage type, damage bonuses,
// armor) and credited to the attacker's player. X is a data definition only: it is never
// created in the world. The hit goes through the shared TakeDamage wrapper (takedamage.h); the tags are read through the shared
// action tag hook (actiontags.h) and the tick through the shared world update wrapper (worldtick.h).
//
// Optional tags next to <AttachProtoUnit>, in the same attacker <ProtoAction>:
// - <AttachMaxStacks>N</AttachMaxStacks>: each hit adds a stack, up to N; a tick deals the damage
//   times the stacks alive at its time (TakeDamage's multiplier). Each stack expires Lifespan
//   after its own hit; a hit at N stacks renews the oldest. N = 1 (no tag) is the single poison.
// - <AttachSnare>F</AttachSnare>: while poisoned, a unit that can move is slowed to F times its
//   speed, by the stock snare's call (0x4DD22D, the <TargetSpeedBoost> modifier, F instead of
//   0.65), renewed at each tick for one interval and a quarter second.
// - <AttachTickText>RRGGBB</AttachTickText>: each tick shows the damage dealt over the unit in
//   that colour, for the local player only (floatingtext.h); "damageOverTime noticktext" in
//   uhc.cfg turns it off on that machine.
// - <AttachModel>path.xml</AttachModel>: the unit carries that model while poisoned, as an aura's
//   <modelattachment> (unitmodels.h). A visual: nothing reaches the simulation.
//
// Saved games: a copy of each running poison lives on the poisoned unit, in markers (savedmarkers.h): a
// header of stat 63h and the stacks' ends in markers of stat 64h. They are written at each change, in the
// simulation, so on every machine, and the table is rebuilt from them when another game is running (SyncWorld).
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <compare>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "../actiontags.h"
#include "../features.h"
#include "../unitinfo.h"
#include "../floatingtext.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../savedmarkers.h"
#include "../takedamage.h"
#include "../unitmodels.h"
#include "../unittypes.h"
#include "../worldtick.h"

extern "C" bool __stdcall UhcCantBeSlowed(const char* unit);  // cantslow.cpp; false when that key is off

namespace {

// Engine layout (docs/engine-symbols.md, "Damage and poison").
constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +140h database
constexpr std::int32_t kUnresolved = -2;

using PlayerProtoFn = char*(__thiscall*)(char* player, std::int32_t protoId);
using ProtoIdByNameFn = std::int32_t(__thiscall*)(char* database, const char* name);
using IsAliveFn = bool(__thiscall*)(char* unit);
using SnareFn = std::int32_t(__thiscall*)(char* unit, std::int32_t stat, float value, float, float, std::int32_t,
                                          std::int32_t operation, std::int32_t ms, std::int32_t, std::int32_t,
                                          std::int32_t exclusive);

const auto kPlayerProto = reinterpret_cast<PlayerProtoFn>(0x0045311B);
const auto kProtoIdByName = reinterpret_cast<ProtoIdByNameFn>(0x005A2346);
const auto kSnare = reinterpret_cast<SnareFn>(0x004DD22D);

constexpr std::int32_t kMaxStacks = 100;
constexpr std::uint32_t kSnareSlackMs = 250;  // the snare outlasts the next tick by this much
constexpr std::uint32_t kDefaultTickColour = 0xFF40FF40;
constexpr std::int32_t kStatDot = 0x63;       // words: tag, next tick, attacker, source (proto << 16 | action name)
constexpr std::int32_t kStatDotStacks = 0x64; // words: tag, three stacks' ends, 0 when unused

template <typename T>
T& Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<T*>(const_cast<char*>(base) + offset);
}

char* Game() { return *reinterpret_cast<char**>(kGameGlobal); }
char* MainWorld() { return Game() == nullptr ? nullptr : Field<char*>(Game(), 0x13C); }
char* Database() { return Game() == nullptr ? nullptr : Field<char*>(Game(), 0x140); }

// Units by ID: [world+0Ch] array, [world+10h] count; the low 18 bits index the array and
// [unit+10h] must equal the full ID.
char* UnitById(const char* world, std::int32_t id) {
  if (id < 0 || (id & 0x3FFFF) >= Field<std::int32_t>(world, 0x10)) {
    return nullptr;
  }
  char* unit = Field<char**>(world, 0x0C)[id & 0x3FFFF];
  return unit != nullptr && Field<std::int32_t>(unit, 0x10) == id ? unit : nullptr;
}

char* PlayerById(const char* world, std::int32_t id) {
  if (id < 0 || id >= Field<std::int32_t>(world, 0x5C)) {
    return nullptr;
  }
  return Field<char**>(world, 0x58)[id];
}

// A unit's proto is at [unit+5Ch]; its name, for the log, at [proto+10h].
const char* UnitProtoName(const char* unit) {
  const char* proto = Field<const char*>(unit, 0x5C);
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name != nullptr ? name : "?";
}

// Unit vtable slot 0A4h (0x44D019 for units): alive and damageable, as the stock code tests
// before applying special damage.
bool IsAlive(char* unit) {
  return (*reinterpret_cast<IsAliveFn**>(unit))[0xA4 / 4](unit);
}

// Unit vtable slot 90h (0x45EE55): true for a unit that can move, the stock snare's test (0x4DD1EE).
bool CanMove(char* unit) {
  return (*reinterpret_cast<IsAliveFn**>(unit))[0x90 / 4](unit);
}

// Unit vtable slot 34h (0x487E27): the unit's current max velocity, modifiers (the snare) included.
// For the log only.
float Speed(char* unit) {
  using SpeedFn = float(__thiscall*)(char* unit);
  return (*reinterpret_cast<SpeedFn**>(unit))[0x34 / 4](unit);
}

// Unit flag 37h (bit 7 of [[unit+4]+6], bit count [unit+8]): the unit is in an army (AI armies;
// engine-symbols.md). For the log only.
bool InArmy(const char* unit) {
  const auto* bits = Field<const std::uint8_t*>(unit, 0x04);
  return bits != nullptr && Field<std::int32_t>(unit, 0x08) > 0x37 && (bits[6] & 0x80) != 0;
}

// ProtoAction names: [database+1FD8h] holds one UTF-16 string per name index, [+1FDCh] the
// count. An action keeps its name index at +4.
const wchar_t* ActionName(std::int32_t index) {
  const char* database = Database();
  if (database == nullptr || index < 0 || index >= Field<std::int32_t>(database, 0x1FDC)) {
    return L"?";
  }
  const wchar_t* name = Field<const wchar_t**>(database, 0x1FD8)[index];
  return name != nullptr ? name : L"?";
}

std::int32_t ActionNameIndex(const wchar_t* wanted) {
  const char* database = Database();
  if (database == nullptr) {
    return -1;
  }
  const auto names = Field<const wchar_t**>(database, 0x1FD8);
  for (std::int32_t i = 0; i < Field<std::int32_t>(database, 0x1FDC); ++i) {
    if (names[i] != nullptr && _wcsicmp(names[i], wanted) == 0) {
      return i;
    }
  }
  return -1;
}

// A proto's actions: tactics object at [proto+44h], actions at [tactics+1Ch], count [+20h].
char* FindAction(const char* proto, std::int32_t nameIndex) {
  const char* tactics = proto == nullptr ? nullptr : Field<char*>(proto, 0x44);
  if (tactics == nullptr || nameIndex < 0) {
    return nullptr;
  }
  char** actions = Field<char**>(tactics, 0x1C);
  for (std::int32_t i = 0; i < Field<std::int32_t>(tactics, 0x20); ++i) {
    if (actions[i] != nullptr && Field<std::int32_t>(actions[i], 0x04) == nameIndex) {
      return actions[i];
    }
  }
  return nullptr;
}

std::string Narrow(const wchar_t* text) {
  const int size = WideCharToMultiByte(CP_ACP, 0, text, -1, nullptr, 0, nullptr, nullptr);
  if (size <= 1) {
    return {};
  }
  std::string out(static_cast<std::size_t>(size - 1), '\0');
  WideCharToMultiByte(CP_ACP, 0, text, -1, out.data(), size, nullptr, nullptr);
  return out;
}

// Game time in ms, [world+108h]; compared with wraparound in mind.
bool Reached(std::uint32_t now, std::uint32_t time) {
  return static_cast<std::int32_t>(now - time) >= 0;
}

struct ActionKey {
  std::int32_t proto;  // the attacker's proto ID
  std::int32_t name;   // the ProtoAction's name index
  auto operator<=>(const ActionKey&) const = default;
};

struct Attachment {
  std::string protoName;  // X, as written in protoy.xml; empty: only the optional tags were given
  std::int32_t proto = kUnresolved;
  std::int32_t maxStacks = 1;    // <AttachMaxStacks>
  float snare = -1.0f;           // <AttachSnare>: the speed factor while poisoned; < 0 none
  std::uint32_t tickColour = 0;  // <AttachTickText>: ARGB of the tick text; 0 none
  std::wstring modelPath;        // <AttachModel>; empty none
  std::int32_t model = kUnresolved;
};

// Filled while protoy.xml is parsed, keyed by proto ID and action name, since every player's
// copy of a proto keeps both.
std::map<ActionKey, Attachment> g_attachments;
// With "log": the (proto, action) pairs already reported as dealing damage without a record.
std::map<ActionKey, bool> g_loggedUntagged;
std::int32_t g_attachingName = kUnresolved;

struct DotKey {
  std::int32_t target;
  std::int32_t attachment;  // X's proto ID
  std::int32_t player;      // the attacker's player, who owns the damage
  auto operator<=>(const DotKey&) const = default;
};

struct Dot {
  std::int32_t attacker = -1;  // unit ID, -1 once it is gone
  std::uint32_t nextTick = 0;
  std::uint32_t end = 0;                 // the last stack's end
  std::vector<std::uint32_t> stacks;     // each stack's end, in game time order of expiry
  // From the latest hit's action.
  ActionKey source = {-1, -1};
  std::int32_t maxStacks = 1;
  float snare = -1.0f;
  std::uint32_t tickColour = 0;
  std::int32_t model = -1;  // <AttachModel> of the first hit, -1 none
  bool hung = false;        // this poison counts in g_modelUsers
};

// Ordered by key, so every machine applies the ticks in the same order.
std::map<DotKey, Dot> g_dots;
const char* g_dotWorld = nullptr;
std::uint32_t g_lastTime = 0;
std::uint32_t g_lastStep = 0;
std::map<std::pair<std::int32_t, std::int32_t>, std::int32_t> g_modelUsers;  // {unit, model}: the poisons showing it
std::int32_t g_noBone = -1;
bool g_models = false;  // the sites of unitmodels.h are as in stock
bool g_loggedNoModel = false;

// Resolves X's proto ID and the "Attaching" name index once, logging what a modder needs to
// fix. False if this attachment cannot work.
bool Resolve(Attachment& attachment) {
  if (attachment.proto == kUnresolved && attachment.protoName.empty()) {
    uhc::Log(L"damageOverTime: an attack has <AttachMaxStacks>, <AttachSnare> or <AttachTickText> but no "
             L"<AttachProtoUnit>; ignored");
    attachment.proto = -1;
  }
  if (attachment.proto == kUnresolved) {
    char* database = Database();
    attachment.proto = database == nullptr ? -1 : kProtoIdByName(database, attachment.protoName.c_str());
    if (g_attachingName == kUnresolved) {
      g_attachingName = ActionNameIndex(L"Attaching");
    }
    // Base protos: [database+54h] array, [database+58h] count.
    const char* proto = attachment.proto < 0 || attachment.proto >= Field<std::int32_t>(database, 0x58)
                            ? nullptr
                            : Field<char**>(database, 0x54)[attachment.proto];
    const char* attaching = FindAction(proto, g_attachingName);
    if (proto == nullptr) {
      uhc::Log(L"damageOverTime: %hs is not a proto unit; its attachments are ignored",
               attachment.protoName.c_str());
      attachment.proto = -1;
    } else if (attaching == nullptr) {
      uhc::Log(L"damageOverTime: %hs has no ProtoAction named Attaching (its tactics file must "
               L"define the action); its attachments are ignored",
               attachment.protoName.c_str());
      attachment.proto = -1;
    } else {
      uhc::Log(L"damageOverTime: %hs -> proto %d: Lifespan %.2f s, Attaching every %d ms",
               attachment.protoName.c_str(), attachment.proto, Field<float>(proto, 0xAC),
               Field<std::int32_t>(attaching, 0x34));
    }
  }
  return attachment.proto >= 0;
}

// X's Attaching action in the player's copy of X, so techs that change X apply.
char* PlayerAttaching(const char* world, std::int32_t player, std::int32_t attachment, const char** proto) {
  char* owner = PlayerById(world, player);
  *proto = owner == nullptr ? nullptr : kPlayerProto(owner, attachment);
  return FindAction(*proto, g_attachingName);
}

// The engine's diplomacy filter (FUN_0049AEE0) for a tick whose attacking unit is gone: without
// an attacking unit the engine lets every unit through, so the poison applies it with the
// attacker's player instead. DamageFlags are at [[action+24h]+4] (GAIA 1, Self 2, Ally 4,
// Enemy 8; FFh when the data sets none); a player's relations at [player+1D4h + 4*id], 2 = enemy.
bool DamageAllowed(const char* world, const char* attaching, std::int32_t player, const char* unit) {
  const char* info = Field<const char*>(attaching, 0x24);
  const char* owner = Field<const char*>(unit, 0x44);
  const char* attackerPlayer = PlayerById(world, player);
  if (info == nullptr || owner == nullptr || attackerPlayer == nullptr) {
    return true;
  }
  const std::uint8_t flags = Field<std::uint8_t>(info, 0x04);
  const std::int32_t unitPlayer = Field<std::int32_t>(owner, 0x00);
  if ((unitPlayer == 0 && !(flags & 1)) || (unitPlayer == player && !(flags & 2))) {
    return false;
  }
  const bool enemy = unitPlayer >= 0 && unitPlayer <= 15 &&
                     Field<std::int32_t>(attackerPlayer, 0x1D4 + 4 * static_cast<std::uint32_t>(unitPlayer)) == 2;
  return (flags & (enemy ? 8 : 4)) != 0;
}

// The Attaching ROF, stored in ms at [action+34h]; one second if it is missing.
std::uint32_t TickInterval(const char* attaching) {
  const std::int32_t rof = Field<std::int32_t>(attaching, 0x34);
  return static_cast<std::uint32_t>(rof > 0 ? rof : 1000);
}

// The stock snare's modifier (snareOnlyHitUnit in how-it-works.md): stat 0 (velocity), operation 2
// (multiply), timed, exclusive, with the data's factor instead of 0.65 and the given duration. A target
// with cantBeSlowed's CantBeSlowed is not snared.
void Snare(char* unit, float factor, std::uint32_t ms) {
  if (factor >= 0.0f && CanMove(unit) && !UhcCantBeSlowed(unit)) {
    kSnare(unit, 0, factor, -1.0f, -1.0f, 0, 2, static_cast<std::int32_t>(ms), -1, -1, 1);
  }
}

// "damageOverTime noticktext" in uhc.cfg: no tick text on this machine.
bool g_noTickText = false;

// The damage of a tick over the unit, for the local player (interface only).
void ShowTick(const char* unit, float dealt, std::uint32_t colour) {
  if (colour == 0 || g_noTickText || !(dealt > 0.0f) || !uhc::CanShowUnitText(unit)) {
    return;
  }
  wchar_t text[16];
  swprintf_s(text, L"-%ld", std::lround(dealt));
  uhc::ShowUnitText(unit, text, -1, colour);
}

// Drops the stacks whose end is before time (a tick at time counts the stacks with end >= time).
void DropExpired(Dot& dot, std::uint32_t time) {
  const auto alive = std::find_if(dot.stacks.begin(), dot.stacks.end(),
                                  [time](std::uint32_t end) { return Reached(end, time); });
  dot.stacks.erase(dot.stacks.begin(), alive);
}

// From the database load hook (unittypes.h), before the protos' contents are read: the data
// is loaded at startup and again when a skirmish starts (not when a scenario loads). Each load
// reads the tags again, and running poisons belong to the previous game.
void ResetForDataLoad(char*) {
  if (!g_dots.empty()) {
    uhc::Log(L"damageOverTime: the data was reloaded; %u running poison(s) dropped",
             static_cast<unsigned>(g_dots.size()));
  }
  g_attachments.clear();
  g_loggedUntagged.clear();
  g_attachingName = kUnresolved;
  g_dots.clear();
  g_modelUsers.clear();
  g_dotWorld = nullptr;
}

std::uint32_t Tag(const DotKey& key) {
  return static_cast<std::uint32_t>(key.attachment) << 8 | static_cast<std::uint32_t>(key.player);
}

// The model of <AttachModel>, -1 for none. The path table exists once a game runs.
std::int32_t ModelOf(Attachment& attachment) {
  if (!g_models || attachment.modelPath.empty()) {
    return -1;
  }
  if (attachment.model == kUnresolved) {
    attachment.model = uhc::ModelOfPath(attachment.modelPath.c_str());
    if (attachment.model < 0) {
      uhc::Log(L"damageOverTime: <AttachModel>%ls is not in the game; no model shown", attachment.modelPath.c_str());
    }
  }
  return attachment.model;
}

// The copy of a poison on its unit. Only words change in place; a marker is made only when the unit lacks one.
void SaveDot(char* unit, const DotKey& key, const Dot& dot) {
  namespace markers = uhc::markers;
  const std::uint32_t tag = Tag(key);
  char* header = markers::Find(unit, kStatDot, tag);
  if (header == nullptr) {
    header = markers::Take(unit, kStatDot);
  }
  if (header == nullptr) {
    return;
  }
  markers::Word(header, 0) = tag;
  markers::Word(header, 1) = dot.nextTick;
  markers::Word(header, 2) = static_cast<std::uint32_t>(dot.attacker);
  markers::Word(header, 3) =
      static_cast<std::uint32_t>(dot.source.proto) << 16 | (static_cast<std::uint32_t>(dot.source.name) & 0xFFFF);
  std::size_t next = 0;
  auto fill = [&](char* marker) {
    for (int word = 1; word < markers::kWords; ++word) {
      markers::Word(marker, word) = next < dot.stacks.size() ? dot.stacks[next++] : 0;
    }
  };
  markers::ForEach(unit, kStatDotStacks, [&](char* marker) {
    if (markers::Word(marker, 0) == tag) {
      if (next < dot.stacks.size()) {
        fill(marker);
      } else {
        markers::Free(marker);
      }
    }
    return true;
  });
  while (next < dot.stacks.size()) {
    char* marker = markers::Take(unit, kStatDotStacks);
    if (marker == nullptr) {
      return;
    }
    markers::Word(marker, 0) = tag;
    fill(marker);
  }
}

// The poison ended on a unit that is still there.
void ClearSavedDot(char* unit, const DotKey& key) {
  namespace markers = uhc::markers;
  const std::uint32_t tag = Tag(key);
  auto freeOwn = [tag](char* marker) {
    if (markers::Word(marker, 0) == tag) {
      markers::Free(marker);
    }
    return true;
  };
  markers::ForEach(unit, kStatDot, freeOwn);
  markers::ForEach(unit, kStatDotStacks, freeOwn);
}

// The table from the markers of a game that just started or loaded: the walk over the world's units runs once.
void Rebuild(const char* world) {
  namespace markers = uhc::markers;
  g_dots.clear();
  g_modelUsers.clear();
  if (g_attachingName == kUnresolved) {
    g_attachingName = ActionNameIndex(L"Attaching");
  }
  const std::int32_t count = Field<std::int32_t>(world, 0x10);
  char* const* units = Field<char* const*>(world, 0x0C);
  for (std::int32_t i = 0; i < count; ++i) {
    const char* unit = units[i];
    if (unit == nullptr) {
      continue;
    }
    markers::ForEach(unit, kStatDot, [&](char* header) {
      const std::uint32_t tag = markers::Word(header, 0);
      if (tag == markers::kFree) {
        return true;
      }
      Dot dot;
      dot.nextTick = markers::Word(header, 1);
      dot.attacker = static_cast<std::int32_t>(markers::Word(header, 2));
      const std::uint32_t source = markers::Word(header, 3);
      dot.source = {static_cast<std::int32_t>(source >> 16), static_cast<std::int32_t>(source & 0xFFFF)};
      markers::ForEach(unit, kStatDotStacks, [&](char* marker) {
        if (markers::Word(marker, 0) == tag) {
          for (int word = 1; word < markers::kWords; ++word) {
            if (markers::Word(marker, word) != 0) {
              dot.stacks.push_back(markers::Word(marker, word));
            }
          }
        }
        return true;
      });
      if (dot.stacks.empty()) {
        return true;
      }
      std::sort(dot.stacks.begin(), dot.stacks.end(),
                [](std::uint32_t a, std::uint32_t b) { return static_cast<std::int32_t>(a - b) < 0; });
      dot.end = dot.stacks.back();
      const auto found = g_attachments.find(dot.source);
      if (found != g_attachments.end()) {
        dot.maxStacks = found->second.maxStacks;
        dot.snare = found->second.snare;
        dot.tickColour = found->second.tickColour;
        dot.model = ModelOf(found->second);
      }
      g_dots[DotKey{Field<std::int32_t>(unit, 0x10), static_cast<std::int32_t>(tag >> 8),
                    static_cast<std::int32_t>(tag & 0xFF)}] = std::move(dot);
      return true;
    });
  }
  if (!g_dots.empty()) {
    uhc::Log(L"damageOverTime: %u running poison(s) found in the saved game", static_cast<unsigned>(g_dots.size()));
  }
}

// Another game is running: a new or loaded game can reuse the old world's address, so the test is
// the world's step count [world+F8h], which the world update raises by exactly 1 per step (0x481A87), and
// the game time going back. The world tick sees every step of the main world.
void SyncWorld(const char* world, std::uint32_t now) {
  const std::uint32_t step = Field<std::uint32_t>(world, 0xF8);
  if (world != g_dotWorld || !Reached(now, g_lastTime) || step - g_lastStep > 1) {
    g_dotWorld = world;
    Rebuild(world);
  }
  g_lastTime = now;
  g_lastStep = step;
}

// Hangs the poison's model, from the world tick: a unit can have no visual yet, so it tries again.
void ShowModel(char* target, std::int32_t targetId, Dot& dot) {
  if (dot.model < 0 || dot.hung) {
    return;
  }
  if (g_noBone < 0) {
    g_noBone = uhc::NoBone();
  }
  const uhc::ModelHang hang = uhc::HangUnitModel(target, dot.model, g_noBone);
  if (hang == uhc::ModelHang::kRetry) {
    return;
  }
  if (hang == uhc::ModelHang::kNotInGame) {
    uhc::RemoveUnitModel(target, dot.model);
    if (!g_loggedNoModel) {
      g_loggedNoModel = true;
      uhc::Log(L"damageOverTime: an <AttachModel> is not in the game; no model shown");
    }
    dot.model = -1;
    return;
  }
  dot.hung = true;
  ++g_modelUsers[{targetId, dot.model}];
}

// The poison ends. target is null when the unit is gone.
void ReleaseModel(char* target, std::int32_t targetId, const Dot& dot) {
  if (!dot.hung) {
    return;
  }
  const auto users = g_modelUsers.find({targetId, dot.model});
  if (users != g_modelUsers.end() && --users->second > 0) {
    return;
  }
  if (users != g_modelUsers.end()) {
    g_modelUsers.erase(users);
  }
  if (target != nullptr) {
    uhc::RemoveUnitModel(target, dot.model);  // the corpse does not keep it
  }
}

// One-time diagnostics: each reason is logged the first time it happens, so a modder can see
// why a poison did not start or did no damage without the log growing in long games.
bool g_loggedNoAttaching = false;
bool g_loggedNotAlive = false;
bool g_loggedNoLifespan = false;
bool g_loggedFirstPoison = false;
bool g_loggedFirstTick = false;
// "damageOverTime log" in uhc.cfg: every poison start, refresh, tick and end, for tuning data.
bool g_logEvery = false;

void Attach(char* target, std::int32_t player, std::int32_t attacker, const ActionKey& sourceKey,
            Attachment& source) {
  const std::int32_t attachment = source.proto;
  const char* world = MainWorld();
  const char* proto = nullptr;
  const char* attaching = world == nullptr ? nullptr : PlayerAttaching(world, player, attachment, &proto);
  const std::int32_t targetId = Field<std::int32_t>(target, 0x10);
  if (attaching == nullptr) {
    if (!g_loggedNoAttaching) {
      g_loggedNoAttaching = true;
      uhc::Log(L"damageOverTime: player %d's copy of proto %d has no Attaching action; unit %d not poisoned", player,
               attachment, targetId);
    }
    return;
  }
  if (!IsAlive(target)) {
    if (!g_loggedNotAlive) {
      g_loggedNotAlive = true;
      uhc::Log(L"damageOverTime: unit %d is no longer alive and damageable; not poisoned", targetId);
    }
    return;
  }
  const float lifespan = Field<float>(proto, 0xAC);
  if (!(lifespan > 0.0f)) {
    if (!g_loggedNoLifespan) {
      g_loggedNoLifespan = true;
      uhc::Log(L"damageOverTime: player %d's copy of proto %d has Lifespan %.2f; unit %d not poisoned", player,
               attachment, lifespan, targetId);
    }
    return;
  }
  const std::uint32_t now = Field<std::uint32_t>(world, 0x108);
  SyncWorld(world, now);
  const DotKey key{targetId, attachment, player};
  const auto [it, added] = g_dots.try_emplace(key);
  Dot& dot = it->second;
  if (added) {
    dot.nextTick = now + TickInterval(attaching);
    dot.model = ModelOf(source);
  }
  // A new hit by the player's units makes that unit the attacker and takes its action's options.
  // It adds a stack that ends Lifespan (the current one) from now; at the stack limit it renews the
  // oldest stack instead. With one stack this restarts the duration. The tick timer keeps running.
  // Capped so the end stays within the 2^31 ms window that Reached() compares.
  dot.attacker = attacker;
  dot.source = sourceKey;
  dot.maxStacks = source.maxStacks;
  dot.snare = source.snare;
  dot.tickColour = source.tickColour;
  const std::uint32_t stackEnd =
      now + static_cast<std::uint32_t>(
                std::min(static_cast<double>(lifespan) * 1000.0, 2147483647.0 - TickInterval(attaching)));
  DropExpired(dot, now);
  while (static_cast<std::int32_t>(dot.stacks.size()) >= dot.maxStacks) {
    dot.stacks.erase(dot.stacks.begin());  // the oldest, the first to expire
  }
  const auto before = [](std::uint32_t a, std::uint32_t b) { return static_cast<std::int32_t>(a - b) < 0; };
  dot.stacks.insert(std::upper_bound(dot.stacks.begin(), dot.stacks.end(), stackEnd, before), stackEnd);
  dot.end = dot.stacks.back();
  if (added) {
    Snare(target, dot.snare, TickInterval(attaching) + kSnareSlackMs);
  }
  SaveDot(target, key, dot);
  if (!g_loggedFirstPoison || g_logEvery) {
    g_loggedFirstPoison = true;
    uhc::Log(L"damageOverTime: %ls: unit %d (%hs) by player %d, proto %d, stack %u/%d, every %u ms until game time "
             L"%u (now %u, %u active)",
             added ? L"poison" : L"poison renewed", targetId, UnitProtoName(target), player, attachment,
             static_cast<unsigned>(dot.stacks.size()), dot.maxStacks, TickInterval(attaching), dot.end, now,
             static_cast<unsigned>(g_dots.size()));
  }
}

// One tick: the stock TakeDamage with X's Attaching action, called the way the stock
// special-damage callers call it (0x986237 and others): multiplier = the live stacks (1 without
// <AttachMaxStacks>), damage computed from the action, no stats slot. Returns the damage dealt.
// The 11th argument turns on the hit notifications (retaliation, attack alerts, the army's
// attacker list). The army code (0x6A3253) reads the attacking unit without a null check, so an
// army unit (AI armies) poisoned by a unit that is gone would crash the game: with no attacking
// unit the tick passes 0 and skips them (the jne at 0x49B929).
float ApplyTick(char* target, char* attaching, const DotKey& key, const Dot& dot) {
  const std::int32_t notify = dot.attacker >= 0 ? 1 : 0;
  const float multiplier = static_cast<float>(dot.stacks.size());
  return uhc::TakeDamageStock(target, {key.player, key.attachment, attaching, dot.attacker, multiplier, 0.0f, 0.0f,
                                               0, 0, 1, notify, -2, 1});
}

void Tick(char* world, std::uint32_t now) {
  for (auto it = g_dots.begin(); it != g_dots.end();) {
    const DotKey& key = it->first;
    Dot& dot = it->second;
    char* target = UnitById(world, key.target);
    bool alive = target != nullptr && IsAlive(target);
    if (alive) {
      ShowModel(target, key.target, dot);
    }
    bool ticked = false;
    while (alive && Reached(now, dot.nextTick) && Reached(dot.end, dot.nextTick)) {
      ticked = true;
      const char* proto = nullptr;
      char* attaching = PlayerAttaching(world, key.player, key.attachment, &proto);
      if (attaching == nullptr) {
        alive = false;  // cannot happen once resolved; drop the poison rather than loop
        break;
      }
      if (UnitById(world, dot.attacker) == nullptr) {
        dot.attacker = -1;
      }
      DropExpired(dot, dot.nextTick);
      const float dealt =
          dot.attacker >= 0 || DamageAllowed(world, attaching, key.player, target) ? ApplyTick(target, attaching, key, dot)
                                                                                   : 0.0f;
      if (!g_loggedFirstTick || g_logEvery) {
        g_loggedFirstTick = true;
        wchar_t speed[32] = L"";
        if (dot.snare >= 0.0f) {
          swprintf_s(speed, L", speed %.2f", static_cast<double>(Speed(target)));
        }
        uhc::Log(L"damageOverTime: tick: unit %d (%hs) took %.2f damage (x%u), %.1f hitpoints left (tick due %u, game "
                 L"time %u)%ls%ls%ls",
                 key.target, UnitProtoName(target), dealt, static_cast<unsigned>(dot.stacks.size()),
                 Field<float>(target, 0x64), dot.nextTick, now, dot.attacker < 0 ? L", attacker gone" : L"",
                 dot.attacker < 0 && InArmy(target) ? L", army unit" : L"", speed);
      }
      dot.nextTick += TickInterval(attaching);
      alive = IsAlive(target);
      ShowTick(target, dealt, dot.tickColour);
      if (alive && Reached(dot.end, dot.nextTick)) {
        Snare(target, dot.snare, TickInterval(attaching) + kSnareSlackMs);
      }
    }
    if (!alive || Reached(now, dot.end)) {
      if (g_logEvery) {
        uhc::Log(L"damageOverTime: poison on unit %d ended at game time %u: %ls", key.target, now,
                 !alive ? (target == nullptr ? L"unit gone" : L"unit dead or not damageable") : L"expired");
      }
      ReleaseModel(target, key.target, dot);
      if (target != nullptr) {
        ClearSavedDot(target, key);
      }
      it = g_dots.erase(it);
    } else {
      if (ticked) {
        SaveDot(target, key, dot);
      }
      ++it;
    }
  }
}

// From the shared action tag hook (actiontags.h), for each child of an action the stock parser does
// not know; only those of a protoy.xml <ProtoAction> are read. [proto+4] is the proto ID,
// [proto+10h] its name.
void DotActionTag(const uhc::ActionTag& tag) {
  if (tag.source != uhc::ActionSource::kProtoAction) {
    return;
  }
  const wchar_t* name = tag.name;
  const char* proto = tag.proto;
  const char* action = tag.action;
  const bool attach = _wcsicmp(name, L"AttachProtoUnit") == 0;
  const bool stacks = _wcsicmp(name, L"AttachMaxStacks") == 0;
  const bool snare = _wcsicmp(name, L"AttachSnare") == 0;
  const bool tickText = _wcsicmp(name, L"AttachTickText") == 0;
  const bool model = _wcsicmp(name, L"AttachModel") == 0;
  if (!attach && !stacks && !snare && !tickText && !model) {
    return;
  }
  const char* protoName = Field<const char*>(proto, 0x10);
  const ActionKey key{Field<std::int32_t>(proto, 0x04), Field<std::int32_t>(action, 0x04)};
  const wchar_t* text = tag.text;
  if (attach) {
    if (text == nullptr || *text == L'\0') {
      uhc::Log(L"damageOverTime: %hs/%ls: empty <AttachProtoUnit>; ignored", protoName, ActionName(key.name));
      return;
    }
    g_attachments[key].protoName = Narrow(text);
    uhc::Log(L"damageOverTime: %hs/%ls attaches %ls", protoName, ActionName(key.name), text);
    return;
  }
  if (model) {
    if (text == nullptr || *text == L'\0') {
      uhc::Log(L"damageOverTime: %hs/%ls: empty <AttachModel>; ignored", protoName, ActionName(key.name));
      return;
    }
    g_attachments[key].modelPath = text;
    uhc::Log(L"damageOverTime: %hs/%ls: poisoned units carry %ls", protoName, ActionName(key.name), text);
    return;
  }
  wchar_t* end = nullptr;
  if (stacks) {
    const long value = text == nullptr ? 0 : std::wcstol(text, &end, 10);
    if (text == nullptr || end == text || *end != L'\0' || value < 1 || value > kMaxStacks) {
      uhc::Log(L"damageOverTime: %hs/%ls: <AttachMaxStacks>%ls</AttachMaxStacks> is not a whole number from 1 to %d; "
               L"ignored",
               protoName, ActionName(key.name), text == nullptr ? L"" : text, kMaxStacks);
      return;
    }
    g_attachments[key].maxStacks = static_cast<std::int32_t>(value);
    uhc::Log(L"damageOverTime: %hs/%ls: up to %ld stacks", protoName, ActionName(key.name), value);
  } else if (snare) {
    const float value = text == nullptr ? -1.0f : std::wcstof(text, &end);
    if (text == nullptr || end == text || *end != L'\0' || !(value >= 0.0f) || value > 10.0f) {
      uhc::Log(L"damageOverTime: %hs/%ls: <AttachSnare>%ls</AttachSnare> is not a speed factor from 0 to 10; ignored",
               protoName, ActionName(key.name), text == nullptr ? L"" : text);
      return;
    }
    g_attachments[key].snare = value;
    uhc::Log(L"damageOverTime: %hs/%ls: poisoned units move at %.2f times their speed", protoName,
             ActionName(key.name), static_cast<double>(value));
  } else {
    unsigned long rgb = kDefaultTickColour & 0xFFFFFFu;
    if (text != nullptr && *text != L'\0') {
      rgb = std::wcstoul(text, &end, 16);
      if (end == text || *end != L'\0' || end - text != 6) {
        uhc::Log(L"damageOverTime: %hs/%ls: <AttachTickText>%ls</AttachTickText> is not a colour RRGGBB; ignored",
                 protoName, ActionName(key.name), text);
        return;
      }
    }
    g_attachments[key].tickColour = 0xFF000000u | static_cast<std::uint32_t>(rgb);
    uhc::Log(L"damageOverTime: %hs/%ls: ticks shown in colour %06lX", protoName, ActionName(key.name), rgb);
  }
}

}  // namespace

extern "C" {

// After every hit (the shared TakeDamage wrapper, takedamage.h): the same test the key's own wrapper made after
// the stock call before 2026-12-02.
void DotOnHit(char* unit, const uhc::TakeDamageArgs& args, float dealt) {
  const std::int32_t player = args.player;
  const std::int32_t proto = args.proto;
  char* const action = args.action;
  const std::int32_t attacker = args.attacker;
  if (dealt > 0.0f && action != nullptr && !g_attachments.empty()) {
    const ActionKey key{proto, Field<std::int32_t>(action, 0x04)};
    const auto it = g_attachments.find(key);
    if (it != g_attachments.end() && Resolve(it->second)) {
      Attach(unit, player, attacker, key, it->second);
    } else if (g_logEvery && it == g_attachments.end() && g_loggedUntagged.size() < 200 &&
               g_loggedUntagged.try_emplace(key, true).second) {
      const char* database = Database();
      const char* attackerProto = database == nullptr || proto < 0 || proto >= Field<std::int32_t>(database, 0x58)
                                      ? nullptr
                                      : Field<char**>(database, 0x54)[proto];
      uhc::Log(L"damageOverTime: damage by proto %d (%hs), action %ls, attacker unit %d: no <AttachProtoUnit> there",
               proto, attackerProto == nullptr ? "?" : Field<const char*>(attackerProto, 0x10), ActionName(key.name),
               attacker);
    }
  }
}

// After each world update (the shared wrapper of worldtick.cpp).
void DotWorldTick(char* world, std::int32_t) {
  if (world != MainWorld()) {
    return;  // other worlds run the same update; the function itself compares this with [game+13Ch]
  }
  const std::uint32_t now = Field<std::uint32_t>(world, 0x108);
  SyncWorld(world, now);
  if (!g_dots.empty()) {
    Tick(world, now);
  }
}

}

namespace {
bool g_unitInfoOn = false;  // the key applied: unitinfo.h answers
}  // namespace

namespace uhc {

Outcome ApplyDamageOverTime(const Config& config) {
  const Config::Args* args = config.First("damageOverTime");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_logEvery = true;
    } else if (_stricmp(arg.c_str(), "noticktext") == 0) {
      g_noTickText = true;
    } else {
      Log(L"damageOverTime: unknown argument %hs (expected: log, noticktext)", arg.c_str());
      return Outcome::kFailed;
    }
  }
  // The snare and the tick text sites are checked here too, though data decides whether they run.
  if (!VerifyAll("damageOverTime", {&sites::kSnareTargetCheck, &sites::kSnareCreate,
                                    &sites::kSnareApply}) ||
      !uhc::VerifyFloatingText("damageOverTime") || !OnDatabaseLoad(&ResetForDataLoad)) {
    return Outcome::kFailed;
  }
  g_models = VerifyUnitModels("damageOverTime models");
  if (!g_models) {
    Log(L"damageOverTime: <AttachModel> shows nothing: its sites are not stock");
  }
  if (!AddActionTagHandler(&DotActionTag) ||
      !AddTakeDamageObserver(&DotOnHit) ||
      !uhc::AddWorldTick(&DotWorldTick)) {
    return Outcome::kFailed;
  }
  Log(L"damageOverTime: <AttachProtoUnit> in protoy.xml ProtoActions attaches damage over time, with "
      L"<AttachMaxStacks>, <AttachSnare>, <AttachTickText> and <AttachModel>%ls (multiplayer unverified)",
      g_noTickText ? L"; tick texts off on this machine" : L"");
  g_unitInfoOn = true;
  return Outcome::kApplied;
}

}  // namespace uhc

namespace uhc::unitinfo {

bool Poison(const char* unit, std::wstring* out) {
  if (!g_unitInfoOn || unit == nullptr || g_dots.empty()) {
    return false;
  }
  const char* game = *reinterpret_cast<const char* const*>(0x00C66234);
  const char* world = game == nullptr ? nullptr : *reinterpret_cast<const char* const*>(game + 0x13C);
  if (world == nullptr || world != g_dotWorld) {
    return false;
  }
  const std::uint32_t now = *reinterpret_cast<const std::uint32_t*>(world + 0x108);
  const std::int32_t id = *reinterpret_cast<const std::int32_t*>(unit + 0x10);
  std::size_t stacks = 0;
  std::uint32_t end = now;
  for (const auto& [key, dot] : g_dots) {
    if (key.target == id) {
      stacks += dot.stacks.size();
      end = dot.end > end ? dot.end : end;
    }
  }
  if (stacks == 0) {
    return false;
  }
  wchar_t text[48];
  swprintf_s(text, L"%u x %.0fs", static_cast<unsigned>(stacks), static_cast<double>(end - now) / 1000.0);
  *out = text;
  return true;
}

}  // namespace uhc::unitinfo
```

## shieldAuras

Contract: [shieldAuras](../porting-to-another-dll.md#shieldauras).

Besides the core helpers, it needs: [`modifiers.h`](helpers.md#modifier-walk), [`modifytypes.h`](helpers.md#modify-types), [`unitinfo.h`](helpers.md#unit-info-for-the-panels).

Sites: `UnitById` `0x44CC6D` (58 B), `UnitIsDead` `0x4802C6` (16 B), `PlayerIsEnemy` `0x484D2D` (32 B), `SnareCollector` `0x49F34B` (121 B), `ShieldAuraVtable` `0x9CFF87` (6 B), `ShieldAuraTargets` `0x9D069F` (10 B).

### src/features/shieldauras.cpp

```cpp
// shieldAuras: an AutoRangedModify action with <ModifyType>Shield</ModifyType>: the aura's carrier takes a share
// (<ModifyMultiplier>) of the damage that the units it reaches receive from an enemy.
//
// Stock: the name is unknown, so the aura gives its targets a modifier of stat -1 and nothing happens. The key adds the
// name as stat 49h (modifytypes.h). The aura itself is the stock one: range, types, allies, the model on its targets
// and <ModifyExclusive> work as for any other, and the modifier is saved with the game.
//
// A hit (takedamage.h, as a handler): the unit's stat-49h modifiers say what share is taken. A modifier does not name
// its carrier, but the carrier's action holds {unit ID, modifier ID} for each of its targets ([action+68h], count
// [+6Ch], written at 0x9D069F / 0x9D06A5): that pair is looked up once, with a sweep of the units, and then checked at
// every hit. So nothing of the key's own is saved, and what it remembers never changes a result: a pair belongs to one
// carrier.
//
// The unit takes (1 - share) of the hit through the stock function, with its armor. The carrier takes what that kept
// away: the damage dealt x share / (1 - share), as it is, or with "armor" the share of the hit as a hit of its own,
// with its own armor and bonuses. Of several carriers only the one with the largest share pays (the one with the most
// HP when they tie); with "stack" each pays its share of what the others left.
#include <algorithm>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../modifiers.h"
#include "../modifytypes.h"
#include "../patch.h"
#include "../takedamage.h"
#include "../unitinfo.h"

namespace {

constexpr std::int32_t kStatShield = 0x49;         // the ModifyType stat; no stock stat or other key uses it
constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world
constexpr std::uint32_t kAuraVtable = 0x00B97168;  // the AutoRangedModify unit action (ctor 0x9CFF89)
constexpr float kMaxShare = 0.95f;                 // the unit hit always takes a part: the carrier's is derived from it
constexpr std::size_t kMaxRemembered = 8192;
constexpr int kMaxLogLines = 400;

using UnitByIdFn = char*(__thiscall*)(const char* world, std::int32_t id);
using IsEnemyFn = bool(__thiscall*)(const char* player, std::int32_t id);
using UnitBoolFn = bool(__thiscall*)(const char* unit);

const auto kUnitById = reinterpret_cast<UnitByIdFn>(0x0044CC6D);
const auto kIsEnemy = reinterpret_cast<IsEnemyFn>(0x00484D2D);
const auto kIsDead = reinterpret_cast<UnitBoolFn>(0x004802C6);

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

struct Target {  // one entry of an aura action's list
  std::int32_t unit;
  std::int32_t modifier;
};

struct Shield {
  std::int32_t modifier;
  float share;
  char* carrier;
};

bool g_applied = false;
bool g_stack = false;
bool g_armor = false;
bool g_log = false;
bool g_busy = false;  // inside a shared hit: what it sets off (a blast at a kill) is not shared again
bool g_firstLogged = false;
int g_logLines = 0;
std::vector<Shield> g_shields;  // reused by every hit; only the simulation touches it
// (unit ID, modifier ID) -> the carrier's unit ID, for g_world. Checked at each use.
std::unordered_map<std::uint64_t, std::int32_t> g_carriers;
const char* g_world = nullptr;

const char* World() {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  return game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
}

std::int32_t UnitId(const char* unit) { return Field<std::int32_t>(unit, 0x10); }
float Hitpoints(const char* unit) { return Field<float>(unit, 0x64); }

const char* ProtoName(const char* unit) {
  const char* proto = Field<const char*>(unit, 0x5C);
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name == nullptr ? "?" : name;
}

// True if one of the actions in the list, or of their children, is a Shield aura that gave `modifier` to the unit.
bool ListHolds(const char* list, std::int32_t unit, std::int32_t modifier, int depth) {
  if (depth > uhc::modifiers::kMaxDepth) {
    return false;
  }
  const std::int32_t count = Field<std::int32_t>(list, 0);
  const char* const* actions = Field<const char* const*>(list, 8);
  for (std::int32_t i = 0; i < count; ++i) {
    const char* action = actions[i];
    if (action == nullptr) {
      continue;
    }
    if (Field<std::uint32_t>(action, 0) == kAuraVtable) {
      const char* tactics = Field<const char*>(action, 0x04);
      if (tactics != nullptr && Field<std::int8_t>(tactics, 0xB8) == kStatShield) {
        const Target* targets = Field<const Target*>(action, 0x68);
        const std::int32_t n = Field<std::int32_t>(action, 0x6C);
        for (std::int32_t t = 0; targets != nullptr && t < n; ++t) {
          if (targets[t].unit == unit && targets[t].modifier == modifier) {
            return true;
          }
        }
      }
    }
    if (ListHolds(action + 0x40, unit, modifier, depth + 1)) {
      return true;
    }
  }
  return false;
}

bool Carries(const char* carrier, std::int32_t unit, std::int32_t modifier) {
  const char* list = uhc::modifiers::ModifierList(carrier);
  return list != nullptr && ListHolds(list, unit, modifier, 0);
}

char* CarrierOf(const char* world, const char* unit, std::int32_t modifier) {
  if (world != g_world || g_carriers.size() > kMaxRemembered) {
    g_world = world;
    g_carriers.clear();
  }
  const std::int32_t id = UnitId(unit);
  const std::uint64_t key =
      (static_cast<std::uint64_t>(static_cast<std::uint32_t>(id)) << 32) | static_cast<std::uint32_t>(modifier);
  if (const auto found = g_carriers.find(key); found != g_carriers.end()) {
    char* carrier = kUnitById(world, found->second);
    if (carrier != nullptr && Carries(carrier, id, modifier)) {
      return carrier;
    }
    g_carriers.erase(found);
  }
  const std::int32_t count = Field<std::int32_t>(world, 0x10);
  char* const* table = Field<char* const*>(world, 0x0C);
  for (std::int32_t i = 0; table != nullptr && i < count; ++i) {
    if (table[i] != nullptr && Carries(table[i], id, modifier)) {
      g_carriers[key] = UnitId(table[i]);
      return table[i];
    }
  }
  return nullptr;
}

// A carrier that can pay for the unit: alive, on the map, and not an enemy (an aura keeps a unit that was converted).
bool CanPay(const char* carrier, const char* unit) {
  const char* owner = Field<const char*>(unit, 0x44);
  const char* other = Field<const char*>(carrier, 0x44);
  return owner != nullptr && other != nullptr && Field<std::int32_t>(carrier, 0x6C) == -1 &&
         Hitpoints(carrier) > 0.0f && !kIsDead(carrier) &&
         (other == owner || !kIsEnemy(other, Field<std::int32_t>(owner, 0)));
}

// Fills g_shields with the carriers that pay for a hit on the unit, the largest share first.
void FindShields(const char* world, const char* unit) {
  g_shields.clear();
  const char* sub = Field<const char*>(unit, 0xB4);
  const char* list = uhc::modifiers::ModifierList(unit);
  if (sub == nullptr || Field<const char*>(sub, 0xC8) == nullptr || list == nullptr) {
    return;  // it never had a stat modifier
  }
  auto visit = [](const char* action) {
    if (Field<std::int32_t>(action, 0x64) == kStatShield) {
      const float share = Field<float>(action, 0x68);
      if (share > 0.0f) {
        g_shields.push_back({Field<std::int32_t>(action, 0x08), (std::min)(share, kMaxShare), nullptr});
      }
    }
    return true;
  };
  uhc::modifiers::WalkModifiers(list, visit, 0);
  if (g_shields.empty()) {
    return;
  }
  for (Shield& shield : g_shields) {
    shield.carrier = CarrierOf(world, unit, shield.modifier);
  }
  std::erase_if(g_shields, [unit](const Shield& shield) {
    return shield.carrier == nullptr || !CanPay(shield.carrier, unit);
  });
  std::sort(g_shields.begin(), g_shields.end(), [](const Shield& a, const Shield& b) {
    if (a.share != b.share) {
      return a.share > b.share;
    }
    const float ha = Hitpoints(a.carrier);
    const float hb = Hitpoints(b.carrier);
    return ha != hb ? ha > hb : UnitId(a.carrier) < UnitId(b.carrier);
  });
  // Two auras of one carrier on the same unit count once, the larger.
  for (std::size_t i = 0; i < g_shields.size(); ++i) {
    const char* carrier = g_shields[i].carrier;
    g_shields.erase(std::remove_if(g_shields.begin() + static_cast<std::ptrdiff_t>(i) + 1, g_shields.end(),
                                   [carrier](const Shield& shield) { return shield.carrier == carrier; }),
                    g_shields.end());
  }
  if (!g_stack && g_shields.size() > 1) {
    g_shields.resize(1);
  }
}

// The part of a hit the unit itself takes, from g_shields.
float Kept() {
  float kept = 1.0f;
  for (const Shield& shield : g_shields) {
    kept *= 1.0f - shield.share;
  }
  return (std::max)(kept, 1.0f - kMaxShare);
}

uhc::TakeDamageArgs Scaled(const uhc::TakeDamageArgs& args, float weight) {
  uhc::TakeDamageArgs out = args;
  if (out.damage > 0.0f) {
    out.damage *= weight;
  } else {
    out.multiplier *= weight;
  }
  if (out.cap > 1e-6f) {
    out.cap *= weight;
  }
  return out;
}

bool OnHit(char* unit, const uhc::TakeDamageArgs& args, float* dealt) {
  if (g_busy || unit == nullptr || uhc::TakeDamageArgs::Flag(args.p8) || args.player < 0) {
    return false;
  }
  const char* sub = Field<const char*>(unit, 0xB4);
  if (sub == nullptr || Field<const char*>(sub, 0xC8) == nullptr) {
    return false;
  }
  const char* world = World();
  const char* owner = Field<const char*>(unit, 0x44);
  if (world == nullptr || owner == nullptr || args.player >= Field<std::int32_t>(world, 0x5C)) {
    return false;
  }
  const std::int32_t ownerId = Field<std::int32_t>(owner, 0);
  if (args.player == ownerId) {
    return false;
  }
  const char* attacker = Field<char* const*>(world, 0x58)[args.player];
  if (args.player != 0 && (attacker == nullptr || !kIsEnemy(attacker, ownerId))) {
    return false;  // player 0 (treasure guardians) has no stance to ask for
  }
  FindShields(world, unit);
  if (g_shields.empty()) {
    return false;
  }
  struct Payment {
    std::int32_t carrier;
    float part;  // of the whole hit
  };
  std::vector<Payment> payments;
  const float kept = Kept();
  float left = 1.0f;
  for (const Shield& shield : g_shields) {
    const float part = (std::min)(left * shield.share, left - kept);
    payments.push_back({UnitId(shield.carrier), part});
    left -= part;
  }
  g_busy = true;
  const std::int32_t unitId = UnitId(unit);
  const float own = uhc::TakeDamageStock(unit, Scaled(args, kept));
  float total = own;
  for (const Payment& payment : payments) {
    char* carrier = kUnitById(world, payment.carrier);
    if (carrier == nullptr || Hitpoints(carrier) <= 0.0f || !(payment.part > 0.0f)) {
      continue;  // gone meanwhile (a blast at the unit's death)
    }
    uhc::TakeDamageArgs part = args;
    if (g_armor) {
      part = Scaled(args, payment.part);
    } else {
      const float amount = own * payment.part / kept;
      if (!(amount > 0.0f)) {
        continue;
      }
      part.damage = amount;
      part.cap = 0.0f;
    }
    part.p8 = 1;    // no second alert, sound or wall levelling
    part.p11 = 0;   // no flinch, and it does not turn on the attacker
    part.p12 = -2;  // no impact drawn
    const float paid = uhc::TakeDamageStock(carrier, part);
    total += paid;
    if (!g_firstLogged) {
      g_firstLogged = true;
      uhc::Log(L"shieldAuras: first shared hit: unit %d took %.1f and its carrier %d %.1f", unitId,
               static_cast<double>(own), payment.carrier, static_cast<double>(paid));
    }
    if (g_log && g_logLines < kMaxLogLines) {
      ++g_logLines;
      uhc::Log(L"shieldAuras: unit %d (%hs) hit by player %d (unit %d): %.2f to it, %.2f to carrier %d (%hs), share "
               L"%.3f of %d aura(s)",
               unitId, ProtoName(unit), args.player, args.attacker, static_cast<double>(own),
               static_cast<double>(paid), payment.carrier, ProtoName(carrier), static_cast<double>(payment.part),
               static_cast<int>(payments.size()));
    }
  }
  g_busy = false;
  *dealt = total;
  return true;
}

}  // namespace

namespace uhc {

Outcome ApplyShieldAuras(const Config& config) {
  const Config::Args* args = config.First("shieldAuras");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "stack") == 0) {
      g_stack = true;
    } else if (_stricmp(arg.c_str(), "armor") == 0) {
      g_armor = true;
    } else if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else {
      Log(L"shieldAuras: unknown option %hs (expected: [stack] [armor] [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll("shieldAuras", {&sites::kShieldAuraVtable, &sites::kShieldAuraTargets, &sites::kSnareCollector,
                                 &sites::kUnitById, &sites::kUnitIsDead, &sites::kPlayerIsEnemy}) ||
      !AddModifyType(L"Shield", kStatShield) || !AddTakeDamageHandler(&OnHit)) {
    return Outcome::kFailed;
  }
  Log(L"shieldAuras: auras with ModifyType Shield move a share of the damage their targets take to their carrier; %ls, "
      L"%ls%ls",
      g_stack ? L"every carrier pays" : L"one carrier pays", g_armor ? L"with its own armor" : L"as dealt",
      g_log ? L", shared hits logged" : L"");
  g_applied = true;
  return Outcome::kApplied;
}

}  // namespace uhc

namespace uhc::unitinfo {

// The part of the damage this unit's carriers would take now. Read from the interface, between simulation updates, so
// it may use the same scratch list.
bool ShieldAura(const char* unit, std::wstring* out) {
  const char* world = g_applied && unit != nullptr ? World() : nullptr;
  if (world == nullptr) {
    return false;
  }
  FindShields(world, unit);
  if (g_shields.empty()) {
    return false;
  }
  wchar_t text[48];
  swprintf_s(text, L"%d%% shielded", static_cast<int>((1.0f - Kept()) * 100.0f + 0.5f));
  *out = text;
  return true;
}

}  // namespace uhc::unitinfo
```

## damagePropagation

Contract: [damagePropagation](../porting-to-another-dll.md#damagepropagation).

Besides the core helpers, it needs: [`prototags.h`](helpers.md#proto-tags), [`unittypes.h`](helpers.md#extra-abstract-unit-types).

Sites: `ArrayResize` `0x401113` (24 B), `UnitById` `0x44CC6D` (58 B), `IsBuilt` `0x44DDB4` (31 B), `ProtoFlag` `0x45EE02` (53 B), `PlayerIsEnemy` `0x484D2D` (32 B), `DamagePropagationLevelTest` `0x49BC00` (10 B), `DamagePropagationLevelSkip` `0x49BC4B` (7 B), `UnitsNearPoint` `0x4A1C55` (248 B), `CivIdByName` `0x58E71F` (16 B), `XmlAttribute` `0x598F37` (16 B).

### src/features/damagepropagation.cpp

```cpp
// damagePropagation: a hit on a building of a connected chain is shared by the whole chain.
//
//   <DamagePropagation civ="Spanish">1</DamagePropagation>            in a building's <Unit> of protoy.xml
//   <DamagePropagation civ="Swedish" range="1">0.5</DamagePropagation>
//   <DamagePropagation mode="copy">1</DamagePropagation>              no civ: every civ
//
// A chain is the built, living buildings of one player whose protos have the tag for that player's civ (a line
// with the civ, else the line without one) and whose footprints touch: the gap between two footprints (each its
// centre +- its right axis [unit+38h] x ObstructionRadiusX +- its forward [unit+20h] x ObstructionRadiusZ, the
// world axes for a DontRotateObstruction proto, as the engine's placement test builds them) is at most the larger
// `range` of the two (metres, default 0.25: wall posts overlap their pieces by 0.2 to 0.6 m, docs/engine-symbols.md,
// "Damage propagation survey"). The chain is followed from piece to piece, up to 256 pieces.
//
// The value S (0 to 1) is the share of each hit spread over the chain's N pieces:
// - split (the default): the piece hit takes (1 - S) + S/N of the hit and every other piece S/N; the total is
//   the stock hit's (S = 1: an equal split). S = 0 turns the tag off for that civ.
// - mode="copy": the piece hit takes the whole hit and every other piece S times it (S = 1: every piece loses
//   the full hit, the stock wall levelling extended to the whole chain).
// Each piece takes its part through its own stock TakeDamage (takedamage.h), with the hit's attacker, so its own
// armor and bonus apply, and its kill, bounty, XP and death are as for a direct hit. The piece hit keeps the hit's
// flags (alerts, sounds, impact once); the others get p8 = 1 and p12 = -2, as the engine's own wall levelling
// calls them (no notification block, no impact drawn). Only a hit from an enemy of the owner with p8 = 0 is shared
// (the engine's nested hits use p8 = 1), never a hit inside a share. The stock wall levelling (0x6A3290) is skipped
// for the piece hit of a shared hit, as it would add damage on top of the shares (hooks/dmgprop_hooks.asm).
//
// Chains are kept in the DLL, keyed by unit ID (IDs carry a serial): at each hit every member is checked (in the
// unit table, alive, built, the same owner, tagged) and the chain is followed again when one fails or when it is
// older than 2 s of game time (new pieces). Nothing is saved: a loaded game rebuilds them at the first hit. Game
// state and game time only, and the pieces in unit ID order, so every machine shares a hit the same way.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdlib>
#include <cwchar>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../prototags.h"
#include "../takedamage.h"
#include "../unittypes.h"

extern "C" {
void UhcDmgPropLevelHook();       // hooks/dmgprop_hooks.asm
char* g_uhcDmgPropSkipUnit = nullptr;  // the piece hit of a shared hit: the stock wall levelling is skipped for it
}

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +140h database
constexpr std::uint32_t kProtoTable = 0x54;         // in the database: the proto array (new for each data load)
constexpr std::uint32_t kGameTime = 0x108;          // world: the game time in ms
constexpr std::uint32_t kAliveSlot = 0xA4;          // unit vtable: bool thiscall(unit)
constexpr std::int32_t kRotateFlag = 0x1B;          // proto flag 27: the footprint turns with the unit
constexpr std::uint32_t kRefreshMs = 2000;          // a chain older than this is followed again at its next hit
constexpr std::size_t kMaxPieces = 256;
constexpr float kDefaultRange = 0.25f;
constexpr float kMaxRange = 50.0f;
constexpr int kMaxLogLines = 400;

struct IdList {  // the engine's dynamic array FUN_004A1C55 fills (resize 0x401113)
  std::int32_t* data;
  std::int32_t count;
  std::int32_t capacity;
};

using UnitsNearFn = std::int32_t(__thiscall*)(char* world, const float* point, float radius, char precise, IdList* out);
using UnitByIdFn = char*(__thiscall*)(char* world, std::int32_t id);
using IsBuiltFn = bool(__thiscall*)(const char* unit);
using IsEnemyFn = bool(__thiscall*)(const char* player, std::int32_t id);
using ProtoFlagFn = bool(__thiscall*)(const char* proto, std::int32_t flag);
using CivIdByNameFn = std::int32_t(__thiscall*)(const char* database, const char* name);
using XmlAttributeFn = bool(__thiscall*)(const void* node, const char* name, const void** out);
using XmlTextFn = const char*(__thiscall*)(const void* text);
using AliveFn = bool(__thiscall*)(const char* unit);

const auto kUnitsNear = reinterpret_cast<UnitsNearFn>(0x004A1C55);
const auto kUnitById = reinterpret_cast<UnitByIdFn>(0x0044CC6D);
const auto kIsBuilt = reinterpret_cast<IsBuiltFn>(0x0044DDB4);
const auto kIsEnemy = reinterpret_cast<IsEnemyFn>(0x00484D2D);
const auto kProtoFlag = reinterpret_cast<ProtoFlagFn>(0x0045EE02);
const auto kCivIdByName = reinterpret_cast<CivIdByNameFn>(0x0058E71F);
const auto kXmlAttribute = reinterpret_cast<XmlAttributeFn>(0x00598F37);
const auto kXmlText = reinterpret_cast<XmlTextFn>(0x00402733);

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

const char* GameField(std::uint32_t offset) {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  return game == nullptr ? nullptr : Field<const char*>(game, offset);
}
char* MainWorld() { return const_cast<char*>(GameField(0x13C)); }
const char* Database() { return GameField(0x140); }

std::int32_t ProtoId(const char* proto) { return proto == nullptr ? -1 : Field<std::int32_t>(proto, 8); }
const char* ProtoName(const char* proto) {
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name == nullptr ? "?" : name;
}
std::int32_t UnitId(const char* unit) { return Field<std::int32_t>(unit, 0x10); }
const char* UnitProto(const char* unit) { return Field<const char*>(unit, 0x5C); }
const char* UnitOwner(const char* unit) { return Field<const char*>(unit, 0x44); }
// A player's civ ID (0x4539D3): [[player+20h]] when [player+24h] > 0, else -1.
std::int32_t CivIdOf(const char* player) {
  return Field<std::int32_t>(player, 0x24) > 0 ? *Field<const std::int32_t*>(player, 0x20) : -1;
}

std::string Trim(const std::string& text) {
  const auto first = text.find_first_not_of(" \t\r\n");
  if (first == std::string::npos) {
    return {};
  }
  return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

std::string NarrowWide(const wchar_t* text) {
  std::string out;
  for (; text != nullptr && *text != L'\0'; ++text) {
    out += *text < 0x80 ? static_cast<char>(*text) : '?';
  }
  return Trim(out);
}

bool Attribute(const char* node, const char* name, std::string* out) {
  const void* value = nullptr;
  out->clear();
  if (node == nullptr || !kXmlAttribute(node, name, &value) || value == nullptr) {
    return false;
  }
  const char* text = kXmlText(value);
  *out = Trim(text == nullptr ? std::string() : std::string(text));
  return true;
}

bool ParseNumber(const std::string& text, double low, double high, double* out) {
  char* end = nullptr;
  const double value = std::strtod(text.c_str(), &end);
  if (text.empty() || *end != '\0' || !(value >= low) || !(value <= high)) {
    return false;
  }
  *out = value;
  return true;
}

bool g_log = false;
int g_logLines = 0;

void LogLine(const wchar_t* format, ...) {
  if (!g_log || g_logLines >= kMaxLogLines) {
    return;
  }
  if (++g_logLines == kMaxLogLines) {
    uhc::Log(L"damagePropagation: %d lines logged; no more", kMaxLogLines);
    return;
  }
  wchar_t text[512];
  va_list args;
  va_start(args, format);
  _vsnwprintf_s(text, _TRUNCATE, format, args);
  va_end(args);
  uhc::Log(L"%ls", text);
}

// --- The tags -------------------------------------------------------------------------------------------------

struct Line {
  std::string civ;          // empty: every civ
  std::int32_t civId = -1;  // resolved for the current data
  float share = 1.0f;
  float range = kDefaultRange;
  bool copy = false;
};

struct ProtoTag {
  std::vector<Line> lines;
  const char* table = nullptr;  // the proto array the civ IDs were resolved for
};

std::unordered_map<std::int32_t, ProtoTag> g_tags;  // by proto ID
float g_largestRange = kDefaultRange;

bool __cdecl ReadTag(void*, const char* node, char* proto) {
  const std::int32_t id = ProtoId(proto);
  Line line;
  Attribute(node, "civ", &line.civ);
  const std::string value = NarrowWide(*reinterpret_cast<const wchar_t* const*>(node + 0x14));
  double number = 0.0;
  if (!ParseNumber(value, 0.0, 1.0, &number)) {
    uhc::Log(L"damagePropagation: proto %d (%hs): <DamagePropagation%hs%hs%hs> \"%hs\" is not a share from 0 to 1; "
             L"ignored",
             id, ProtoName(proto), line.civ.empty() ? "" : " civ=\"", line.civ.c_str(), line.civ.empty() ? "" : "\"",
             value.c_str());
    return true;
  }
  line.share = static_cast<float>(number);
  std::string text;
  if (Attribute(node, "range", &text)) {
    if (!ParseNumber(text, 0.0, kMaxRange, &number)) {
      uhc::Log(L"damagePropagation: proto %d (%hs): range=\"%hs\" is not a distance from 0 to %g m; %g m is used", id,
               ProtoName(proto), text.c_str(), static_cast<double>(kMaxRange), static_cast<double>(kDefaultRange));
    } else {
      line.range = static_cast<float>(number);
    }
  }
  if (Attribute(node, "mode", &text)) {
    if (_stricmp(text.c_str(), "copy") == 0) {
      line.copy = true;
    } else if (_stricmp(text.c_str(), "split") != 0) {
      uhc::Log(L"damagePropagation: proto %d (%hs): mode=\"%hs\" is not split or copy; split is used", id,
               ProtoName(proto), text.c_str());
    }
  }
  g_largestRange = std::max(g_largestRange, line.range);
  const std::string who = line.civ.empty() ? std::string("every civ") : "civ " + line.civ;
  ProtoTag& tag = g_tags[id];
  tag.table = nullptr;
  for (Line& old : tag.lines) {
    if (_stricmp(old.civ.c_str(), line.civ.c_str()) == 0) {
      uhc::Log(L"damagePropagation: proto %d (%hs): a second line for %hs; it replaces the first", id,
               ProtoName(proto), who.c_str());
      old = line;
      return true;
    }
  }
  tag.lines.push_back(line);
  uhc::Log(L"damagePropagation: proto %d (%hs): %hs, %hs %g, range %g m", id, ProtoName(proto), who.c_str(),
           line.copy ? "copy" : "split", static_cast<double>(line.share), static_cast<double>(line.range));
  return true;
}

void ForgetOnDataLoad(char*) {
  g_tags.clear();
  g_largestRange = kDefaultRange;
}

// The line for this unit's owner, or null: none, S = 0, or a civ name the data does not have.
const Line* LineOf(const char* unit) {
  const char* proto = UnitProto(unit);
  const char* owner = UnitOwner(unit);
  if (proto == nullptr || owner == nullptr || g_tags.empty()) {
    return nullptr;
  }
  const auto found = g_tags.find(Field<std::int32_t>(proto, 4));
  if (found == g_tags.end()) {
    return nullptr;
  }
  ProtoTag& tag = found->second;
  const char* database = Database();
  if (database == nullptr) {
    return nullptr;
  }
  const char* table = Field<const char*>(database, kProtoTable);
  if (tag.table != table) {
    tag.table = table;
    for (Line& line : tag.lines) {
      line.civId = line.civ.empty() ? -1 : kCivIdByName(database, line.civ.c_str());
      if (!line.civ.empty() && line.civId < 0) {
        uhc::Log(L"damagePropagation: proto %d (%hs): civ=\"%hs\" names no civ; that line is ignored",
                 found->first, ProtoName(proto), line.civ.c_str());
      }
    }
  }
  const std::int32_t civ = CivIdOf(owner);
  const Line* any = nullptr;
  for (const Line& line : tag.lines) {
    if (line.civ.empty()) {
      any = &line;
    } else if (line.civId >= 0 && line.civId == civ) {
      return line.share > 0.0f ? &line : nullptr;
    }
  }
  return any != nullptr && any->share > 0.0f ? any : nullptr;
}

// --- Footprints and chains ------------------------------------------------------------------------------------

struct Box {
  float cx, cz;
  float ax[2][2];  // the two unit axes in x, z: [0] right (X radius), [1] forward (Z radius)
  float half[2];
};

Box BoxOf(const char* unit) {
  const char* proto = UnitProto(unit);
  Box box{};
  box.cx = Field<float>(unit, 0x14);
  box.cz = Field<float>(unit, 0x1C);
  box.half[0] = Field<float>(proto, 0x88);
  box.half[1] = Field<float>(proto, 0x8C);
  if (kProtoFlag(proto, kRotateFlag)) {
    const float rx = Field<float>(unit, 0x38), rz = Field<float>(unit, 0x40);
    const float fx = Field<float>(unit, 0x20), fz = Field<float>(unit, 0x28);
    const float rn = std::sqrt(rx * rx + rz * rz), fn = std::sqrt(fx * fx + fz * fz);
    if (rn > 1e-6f && fn > 1e-6f) {
      box.ax[0][0] = rx / rn;
      box.ax[0][1] = rz / rn;
      box.ax[1][0] = fx / fn;
      box.ax[1][1] = fz / fn;
      return box;
    }
  }
  box.ax[0][0] = 1.0f;
  box.ax[0][1] = 0.0f;
  box.ax[1][0] = 0.0f;
  box.ax[1][1] = 1.0f;
  return box;
}

// The separating-axis gap between two footprints, in metres (negative: they overlap).
float Gap(const Box& a, const Box& b) {
  float gap = -1e30f;
  const float dx = b.cx - a.cx, dz = b.cz - a.cz;
  for (const Box* owner : {&a, &b}) {
    for (int i = 0; i < 2; ++i) {
      const float nx = owner->ax[i][0], nz = owner->ax[i][1];
      const float d = std::fabs(dx * nx + dz * nz);
      float pa = 0.0f, pb = 0.0f;
      for (int k = 0; k < 2; ++k) {
        pa += std::fabs(a.ax[k][0] * nx + a.ax[k][1] * nz) * a.half[k];
        pb += std::fabs(b.ax[k][0] * nx + b.ax[k][1] * nz) * b.half[k];
      }
      gap = std::max(gap, d - pa - pb);
    }
  }
  return gap;
}

bool Alive(const char* unit) {
  return reinterpret_cast<bool(__thiscall*)(const char*)>(Field<void* const*>(unit, 0)[kAliveSlot / 4])(unit);
}

// A unit that can be a piece of a chain owned by `owner`: built, alive, HP > 0, that owner, tagged.
const Line* PieceLine(const char* unit, const char* owner) {
  if (unit == nullptr || UnitOwner(unit) != owner || Field<float>(unit, 0x64) <= 0.0f || !Alive(unit) ||
      !kIsBuilt(unit)) {
    return nullptr;
  }
  return LineOf(unit);
}

struct Chain {
  std::vector<std::int32_t> ids;  // ascending
  std::uint32_t built = 0;        // game time it was followed
};

std::unordered_map<std::int32_t, std::shared_ptr<Chain>> g_chainOf;
char* g_world = nullptr;
IdList g_found = {nullptr, 0, 0};

// Follows the chain from `start`; logs it (with `log`) when its size is not `previous`.
std::shared_ptr<Chain> Follow(char* world, char* start, std::uint32_t now, std::size_t previous) {
  auto chain = std::make_shared<Chain>();
  chain->built = now;
  const char* owner = UnitOwner(start);
  std::vector<char*> queue{start};
  std::vector<std::int32_t> seen{UnitId(start)};
  bool capped = false;
  for (std::size_t next = 0; next < queue.size(); ++next) {
    char* node = queue[next];
    const Line* nodeLine = LineOf(node);
    const Box nodeBox = BoxOf(node);
    const float reach =
        std::sqrt(nodeBox.half[0] * nodeBox.half[0] + nodeBox.half[1] * nodeBox.half[1]) + g_largestRange + 0.5f;
    const float point[3] = {nodeBox.cx, Field<float>(node, 0x18), nodeBox.cz};
    kUnitsNear(world, point, reach, 1, &g_found);
    for (std::int32_t i = 0; i < g_found.count; ++i) {
      const std::int32_t id = g_found.data[i];
      if (std::find(seen.begin(), seen.end(), id) != seen.end()) {
        continue;
      }
      char* other = kUnitById(world, id);
      const Line* otherLine = PieceLine(other, owner);
      if (otherLine == nullptr) {
        continue;
      }
      const float range = std::max(nodeLine == nullptr ? kDefaultRange : nodeLine->range, otherLine->range);
      if (Gap(nodeBox, BoxOf(other)) > range) {
        continue;
      }
      if (queue.size() == kMaxPieces) {
        capped = true;
        break;
      }
      seen.push_back(id);
      queue.push_back(other);
    }
  }
  chain->ids = seen;
  std::sort(chain->ids.begin(), chain->ids.end());
  for (const std::int32_t id : chain->ids) {
    g_chainOf[id] = chain;
  }
  if (capped) {
    uhc::Log(L"damagePropagation: unit %d: the chain has more than %u pieces; the rest are left out", UnitId(start),
             static_cast<unsigned>(kMaxPieces));
  }
  if (chain->ids.size() != previous) {
    LogLine(L"damagePropagation: chain of unit %d (%hs) at %u ms: %u pieces", UnitId(start),
            ProtoName(UnitProto(start)), now, static_cast<unsigned>(chain->ids.size()));
  }
  return chain;
}

// The chain of this unit, checked; followed again when a member changed or it is old.
std::shared_ptr<Chain> ChainOf(char* world, char* unit, std::uint32_t now) {
  if (world != g_world) {
    g_world = world;
    g_chainOf.clear();
  }
  const auto found = g_chainOf.find(UnitId(unit));
  std::size_t previous = 0;
  if (found != g_chainOf.end()) {
    previous = found->second->ids.size();
    std::shared_ptr<Chain> chain = found->second;
    bool good = now - chain->built <= kRefreshMs && now >= chain->built;
    const char* owner = UnitOwner(unit);
    for (std::size_t i = 0; good && i < chain->ids.size(); ++i) {
      good = PieceLine(kUnitById(world, chain->ids[i]), owner) != nullptr;
    }
    if (good) {
      return chain;
    }
  }
  return Follow(world, unit, now, previous);
}

// --- The hit --------------------------------------------------------------------------------------------------

bool g_busy = false;  // a shared hit is being dealt: hits inside it are not shared

// With `log`: the time the shared hits take, logged every 200 hits (the real time of the whole share, the stock
// TakeDamage calls included).
struct Timing {
  std::uint64_t ticks = 0;
  std::uint64_t pieces = 0;
  std::uint32_t hits = 0;
} g_timing;

uhc::TakeDamageArgs Scaled(const uhc::TakeDamageArgs& args, float weight) {
  uhc::TakeDamageArgs out = args;
  if (out.damage > 0.0f) {
    out.damage *= weight;
  } else {
    out.multiplier *= weight;
  }
  if (out.cap > 1e-6f) {
    out.cap *= weight;
  }
  return out;
}

bool OnHit(char* unit, const uhc::TakeDamageArgs& args, float* dealt) {
  if (g_busy || uhc::TakeDamageArgs::Flag(args.p8) || unit == nullptr) {
    return false;
  }
  char* world = MainWorld();
  const char* owner = UnitOwner(unit);
  if (world == nullptr || owner == nullptr || args.player < 0 || args.player >= Field<std::int32_t>(world, 0x5C)) {
    return false;
  }
  const char* attacker = Field<char* const*>(world, 0x58)[args.player];
  if (attacker == nullptr || !kIsEnemy(attacker, Field<std::int32_t>(owner, 0))) {
    return false;
  }
  const Line* line = PieceLine(unit, owner);
  if (line == nullptr) {
    return false;
  }
  const std::uint32_t now = Field<std::uint32_t>(world, kGameTime);
  const std::shared_ptr<Chain> chain = ChainOf(world, unit, now);
  const std::size_t n = chain->ids.size();
  if (n < 2) {
    return false;
  }
  const float s = line->share;
  const float hitWeight = line->copy ? 1.0f : (1.0f - s) + s / static_cast<float>(n);
  const float otherWeight = line->copy ? s : s / static_cast<float>(n);
  LARGE_INTEGER start{};
  if (g_log) {
    QueryPerformanceCounter(&start);
  }
  g_busy = true;
  g_uhcDmgPropSkipUnit = unit;
  float total = uhc::TakeDamageStock(unit, Scaled(args, hitWeight));
  g_uhcDmgPropSkipUnit = nullptr;
  const std::int32_t hitId = UnitId(unit);
  uhc::TakeDamageArgs others = Scaled(args, otherWeight);
  others.p8 = 1;
  others.p12 = -2;
  for (const std::int32_t id : chain->ids) {
    if (id == hitId) {
      continue;
    }
    char* piece = kUnitById(world, id);
    if (piece == nullptr || Field<float>(piece, 0x64) <= 0.0f || !Alive(piece)) {
      continue;  // died meanwhile (a kill observer's blast)
    }
    total += uhc::TakeDamageStock(piece, others);
  }
  g_busy = false;
  if (g_log) {
    LARGE_INTEGER end{}, frequency{};
    QueryPerformanceCounter(&end);
    QueryPerformanceFrequency(&frequency);
    g_timing.ticks += static_cast<std::uint64_t>(end.QuadPart - start.QuadPart);
    g_timing.pieces += n;
    if (++g_timing.hits == 200) {
      const double us = static_cast<double>(g_timing.ticks) * 1e6 / static_cast<double>(frequency.QuadPart);
      uhc::Log(L"damagePropagation: 200 shared hits took %.0f us in all, %.1f us a hit, %.2f us a piece (%.1f pieces "
               L"a hit)",
               us, us / 200.0, us / static_cast<double>(g_timing.pieces),
               static_cast<double>(g_timing.pieces) / 200.0);
      g_timing = {};
    }
  }
  LogLine(L"damagePropagation: unit %d (%hs) hit by player %d: %hs over %u pieces, %g to it and %g to each other, "
          L"%.1f dealt in all",
          hitId, ProtoName(UnitProto(unit)), args.player, line->copy ? "copied" : "split", static_cast<unsigned>(n),
          static_cast<double>(hitWeight), static_cast<double>(otherWeight), static_cast<double>(total));
  *dealt = total;
  return true;
}

}  // namespace

namespace uhc {

Outcome ApplyDamagePropagation(const Config& config) {
  const Config::Args* args = config.First("damagePropagation");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") != 0) {
      Log(L"damagePropagation: unknown option %hs (expected: [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
    g_log = true;
  }
  if (!VerifyAll("damagePropagation",
                 {&sites::kDamagePropagationLevelTest, &sites::kDamagePropagationLevelSkip, &sites::kUnitsNearPoint,
                  &sites::kUnitById, &sites::kIsBuilt, &sites::kPlayerIsEnemy, &sites::kProtoFlag,
                  &sites::kCivIdByName, &sites::kArrayResize, &sites::kXmlAttribute}) ||
      !AddProtoTagHandler("DamagePropagation", &ReadTag) || !OnDatabaseLoad(&ForgetOnDataLoad) ||
      !AddTakeDamageHandler(&OnHit) ||
      !WriteJmp(sites::kDamagePropagationLevelTest.va, reinterpret_cast<const void*>(&UhcDmgPropLevelHook),
                sites::kDamagePropagationLevelTest.size)) {
    return Outcome::kFailed;
  }
  Log(L"damagePropagation: the proto tag DamagePropagation shares the hits on connected buildings%ls",
      g_log ? L", chains and hits logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/dmgprop_hooks.asm

```asm
; damagePropagation (features/damagepropagation.cpp): the stock wall levelling is skipped for the piece hit of a
; shared hit. Entered through a jmp written over the stock code; leaves through an explicit jmp.
.686
.model flat, c
option casemap :none

include common.inc

EXTERNDEF g_uhcDmgPropSkipUnit:DWORD    ; the piece hit of the hit being shared, or 0

.data
levelTestNext       dd 0049BC0Ah    ; test edx,edx, after the four replaced instructions
levelTestSkip       dd 0049BC4Bh    ; mov eax,[esp+0CCh]: where TakeDamage goes on when the flag is off

.code

; Replaces push 3Ah / mov ecx,esi / sub esp,4 / mov edx,[ecx+5Ch] (10 bytes) at 0x49BC00, in TakeDamage's
; notification block: the test of proto flag 3Ah (wallBuild) that sends the unit hit (ESI) to the levelling
; 0x6A3290. For the piece hit of a shared hit it goes on as when the flag is off (the stack is as at 0x49BC00 on
; both paths); otherwise it re-executes the four instructions.
UhcDmgPropLevelHook PROC
    TRACE_ONCE "damagePropagation wall levelling test (0x49BC00)"
    cmp esi, g_uhcDmgPropSkipUnit
    je skip
    push 3Ah
    mov ecx, esi
    sub esp, 4
    mov edx, [ecx+5Ch]
    jmp levelTestNext
skip:
    jmp levelTestSkip
UhcDmgPropLevelHook ENDP

END
```

## spreadAnyAccuracy

Contract: [spreadAnyAccuracy](../porting-to-another-dll.md#spreadanyaccuracy).

Besides the core helpers, it needs: [`actiontags.h`](helpers.md#action-tags), [`unittypes.h`](helpers.md#extra-abstract-unit-types), [`worldtick.h`](helpers.md#world-tick).

Sites: `UnitById` `0x44CC6D` (58 B), `IsA` `0x44D7FA` (105 B), `ProtoFlag` `0x45EE02` (53 B), `SpreadPrecalcGate` `0x4997AE` (8 B), `SpreadHitRoll` `0x499890` (23 B), `SpreadApplierHead` `0x49BE95` (12 B), `SpreadInstantArrival` `0x49C151` (40 B), `UnitsNearPoint` `0x4A1C55` (248 B), `SpreadInstantMode` `0x4A9455` (12 B), `SpreadInstantLaunch` `0x4A958F` (22 B), `SpreadGroundStore` `0x4C4DEC` (12 B), `SpreadMissStub` `0x4CEF7B` (17 B), `SpreadRadius` `0x4CF00B` (44 B), `SpreadDraws` `0x4CF037` (64 B).

### src/features/spread.cpp

```cpp
// spreadAnyAccuracy: per-action <MaxSpread> and <SpreadFactor>, and shots that scatter whatever the
// accuracy.
//
// Stock TAD scatters a projectile only when its precalculated accuracy roll misses: FUN_004CEF8C
// moves the impact point by uniform(-r, r) on x and z with a hardcoded r = min(0.25 * d, 5.0), d being
// the 2D distance from the projectile to the impact point. The <MaxSpread> and <SpreadFactor> tags of
// the tactics files (Age of Mythology leftovers) are not read at all. With this key:
// - every action (a .tactics <action> or a protoy.xml <ProtoAction>) accepts <MaxSpread> and
//   <SpreadFactor>, floats from 0 (no tag: the stock 5.0 and 0.25);
// - every miss uses the shooting action's values: r = min(SpreadFactor * d, MaxSpread), with the
//   stock random draws;
// - a unit whose proto has the marker type (default AbstractSpreadAnyAccuracy) scatters every shot
//   that goes through the precalculated roll, PerfectAccuracy and accuracy 1 included: the projectile
//   lands at the offset point as a ground shot (the TargetGround mode, 3), which deals the attack's
//   area damage where it lands. A stock miss (mode 2) deals no damage at all, area included.
// - a marked unit's TargetGround shot, which never rolls, lands at such an offset point too, and a marked
//   unit goes through the roll even with the cfg var ballisticPrecalcHits off.
// - a marked unit's InstantBallistics shot (a sure hit that skips the roll) is aimed at such an offset
//   point too. At its arrival, in the attack applier: a point inside the target's obstruction hits the
//   target as in stock; otherwise the attack's area damage lands at the point (with <DamageArea>), or
//   the shot hits the unit whose obstruction holds the point, or nothing.
// - a marked unit's ground shot without <DamageArea>, which stock lands with nothing to hit, hits the
//   unit whose obstruction holds the point where it lands, if any.
// Shots with no target unit never reach that code (docs/how-it-works.md). The hooks are in
// hooks/spread_hooks.asm; the tags come through the shared action tag hook (actiontags.h).
#include <windows.h>

#include <cmath>
#include <compare>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <map>
#include <set>
#include <string>

#include "../actiontags.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../unittypes.h"
#include "../worldtick.h"

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +140h database
constexpr float kStockFactor = 0.25f;              // [0xBA0AEC], read at 0x4CF00B
constexpr float kStockMax = 5.0f;                  // [0xBA0AF8] and the clamp at 0x4E2CE3
// Upper limits of the tags: a bigger offset could send a shot far off the map.
constexpr float kMaxFactor = 10.0f;
constexpr float kMaxSpread = 100.0f;
// Log limits.
constexpr unsigned kMaxValueLines = 200;     // "log": parsed values other than the stock ones
constexpr unsigned kMaxInvalidLines = 50;    // invalid values (always logged)
constexpr unsigned kShotLinesPerAction = 5;  // "log": offset shots per (proto, action)
constexpr unsigned kMaxShotLines = 100;

constexpr unsigned kStrayLinesPerAction = 5;  // "log": stray shots per (proto, action)
constexpr unsigned kMaxStrayLines = 100;

// The list FUN_004A1C55 fills (the engine's dynamic array: data, count, capacity).
struct IdList {
  std::int32_t* data;
  std::int32_t count;
  std::int32_t capacity;
};

using ProtoIsTypeFn = bool(__thiscall*)(const char* proto, std::int32_t typeId);
using ProtoFlagFn = bool(__thiscall*)(const char* proto, std::int32_t flag);
using UnitByIdFn = char*(__thiscall*)(const char* world, std::int32_t id);
using UnitsNearFn = std::int32_t(__thiscall*)(const char* world, const float* point, float radius, char precise,
                                              IdList* out);
using UnitTestFn = bool(__thiscall*)(const char* unit);
using DistanceFn = float(__thiscall*)(const char* unit, const float* point);
const auto kProtoIsType = reinterpret_cast<ProtoIsTypeFn>(0x0044D7FA);
const auto kProtoFlag = reinterpret_cast<ProtoFlagFn>(0x0045EE02);
const auto kUnitById = reinterpret_cast<UnitByIdFn>(0x0044CC6D);
const auto kUnitsNear = reinterpret_cast<UnitsNearFn>(0x004A1C55);

constexpr std::int32_t kFlagProjectile = 0x0A;  // proto flag "Projectile": the area damage skips these
constexpr std::int32_t kInstantBallistics = 22;  // action flag bit (0x5F8D2E)
// The box around the point for the spatial query; a unit is kept only when its obstruction holds
// the point (distance 0, vtable slot B8h).
constexpr float kQueryRadius = 0.01f;
constexpr std::size_t kMaxPendingInstant = 512;

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

const char* Database() {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  return game == nullptr ? nullptr : Field<const char*>(game, 0x140);
}

const char* World() {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  return game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
}

bool IsAlive(const char* unit) { return (*reinterpret_cast<UnitTestFn const* const*>(unit))[0xA4 / 4](unit); }

// The distance from a point to the unit's obstruction, 0 inside it (vtable slot B8h).
float ObstructionDistance(const char* unit, const float* point) {
  return (*reinterpret_cast<DistanceFn const* const*>(unit))[0xB8 / 4](unit, point);
}

// A bit of an action's flag bitset ([action+64h], its size in bits at [action+68h]), as the launch
// reads InstantBallistics at 0x4997BE.
bool ActionFlag(const char* action, std::int32_t bit) {
  if (Field<std::uint32_t>(action, 0x68) <= static_cast<std::uint32_t>(bit)) {
    return false;
  }
  return (Field<const std::uint8_t*>(action, 0x64)[bit >> 3] & (1u << (bit & 7))) != 0;
}

// The applier's area test (0x49BF92): the byte [[action+24h]+6] above 0.
bool HasDamageArea(const char* action) {
  const char* damage = Field<const char*>(action, 0x24);
  return damage != nullptr && Field<std::uint8_t>(damage, 6) > 0;
}

// ProtoAction names: [database+1FD8h] holds one UTF-16 string per name index, [+1FDCh] the count.
const wchar_t* ActionName(std::int32_t index) {
  const char* database = Database();
  if (database == nullptr || index < 0 || index >= Field<std::int32_t>(database, 0x1FDC)) {
    return L"?";
  }
  const wchar_t* name = Field<const wchar_t* const*>(database, 0x1FD8)[index];
  return name != nullptr ? name : L"?";
}

const char* ProtoName(const char* proto) {
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name != nullptr ? name : "?";
}

// Every player's copy of a proto and of its actions keeps the proto ID [proto+4] and the action's
// name index [action+4], so this key finds the values from the copy a unit shoots with.
struct ActionKey {
  std::int32_t proto;
  std::int32_t name;
  auto operator<=>(const ActionKey&) const = default;
};

struct Spread {
  float factor = kStockFactor;
  float max = kStockMax;
};

// Filled while the data loads, read on the game thread at each miss; cleared on every data load.
std::map<ActionKey, Spread> g_spreads;
std::map<ActionKey, unsigned> g_shotLines;
std::string g_markerName = "AbstractSpreadAnyAccuracy";
std::int32_t g_markerType = -1;
bool g_log = false;
unsigned g_valueLines = 0;
unsigned g_valuesNotLogged = 0;
unsigned g_invalidLines = 0;
unsigned g_shotLinesTotal = 0;
bool g_loadReported = false;

// The projectile's hit result [projectile+20h] (written at 0x499899): 1 a sure hit on the target, 2 a
// miss (no damage at all), 3 a ground shot (the TargetGround mode: the attack is applied where the
// projectile lands, FUN_0049BE95 with no target).
constexpr std::int32_t kMiss = 2;
constexpr std::int32_t kGroundShot = 3;

// The shot being offset, between the hit hook or UhcSpreadSelect and UhcSpreadDone.
bool g_forced = false;  // a hit (the roll, or PerfectAccuracy without one); the shooter is marked
bool g_marked = false;  // the shooter is marked
bool g_ground = false;  // a TargetGround shot of a marked unit
bool g_tagged = false;
const char* g_shooter = nullptr;
ActionKey g_shotKey{-1, -1};
bool g_instant = false;          // the shot being offset is an InstantBallistics shot
const float* g_aim = nullptr;    // its offset point, for the log

// InstantBallistics shots of marked units that were offset, by their projectile unit's ID, until
// their arrival reaches the applier. Unit IDs are the same on every machine, and the set is only
// read by key and trimmed from its lowest ID, so it stays in step. A shot whose arrival never comes
// (its target died first) is trimmed once more than kMaxPendingInstant are pending.
std::set<std::int32_t> g_instantShots;
const char* g_tickWorld = nullptr;  // the world tick's last world, step and time
std::uint32_t g_tickStep = 0;
std::uint32_t g_tickTime = 0;
std::int32_t g_resourceType = -1;  // Gaia units of this type (trees, mines, hunts) do not stop a stray shot
IdList g_found = {nullptr, 0, 0};  // FUN_004A1C55's output, reused
float g_point[3] = {};             // the point an instant shot's area damage lands at
std::map<ActionKey, unsigned> g_strayLines;
unsigned g_strayLinesTotal = 0;
// "log": what marked units' shots hit, counted per game and reported at 25, 50, 100, ... shots.
struct StrayCounts {
  unsigned target = 0;  // instant, inside the target's obstruction
  unsigned area = 0;    // instant, area damage at the point
  unsigned unit = 0;    // instant, another unit at the point
  unsigned none = 0;    // instant, nothing at the point
  unsigned groundUnit = 0;
  unsigned groundNone = 0;
  unsigned next = 25;
};
StrayCounts g_counts;

// The shooting unit's proto (the player's copy, [unit+5Ch]) has the marker type.
bool IsMarked(const char* shooter) {
  const char* proto = shooter == nullptr ? nullptr : Field<const char*>(shooter, 0x5C);
  return g_markerType >= 0 && proto != nullptr && kProtoIsType(proto, g_markerType);
}

// A float from 0 to limit, spaces around it allowed.
bool ParseValue(const wchar_t* text, float limit, float* out) {
  if (text == nullptr) {
    return false;
  }
  while (std::iswspace(*text)) {
    ++text;
  }
  wchar_t* end = nullptr;
  const float value = std::wcstof(text, &end);
  if (end == text) {
    return false;
  }
  while (std::iswspace(*end)) {
    ++end;
  }
  if (*end != L'\0' || !std::isfinite(value) || value < 0.0f || value > limit) {
    return false;
  }
  *out = value == 0.0f ? 0.0f : value;  // no -0
  return true;
}

void OnActionTag(const uhc::ActionTag& tag) {
  const bool isMax = _wcsicmp(tag.name, L"MaxSpread") == 0;
  if (!isMax && _wcsicmp(tag.name, L"SpreadFactor") != 0) {
    return;
  }
  const wchar_t* tagName = isMax ? L"MaxSpread" : L"SpreadFactor";
  const wchar_t* source = tag.source == uhc::ActionSource::kTactics ? L"tactics" : L"protoy";
  const ActionKey key{Field<std::int32_t>(tag.proto, 0x04), Field<std::int32_t>(tag.action, 0x04)};
  const wchar_t* text = tag.text == nullptr ? L"" : tag.text;
  if (key.name < 0) {
    // Only possible in a tactics <action> whose <name> comes later; every known file has it
    // first, and the action has no name to key the value by yet.
    if (g_invalidLines < kMaxInvalidLines) {
      ++g_invalidLines;
      uhc::Log(L"spreadAnyAccuracy: %hs (%ls): <%ls> before the action's <name>; ignored (put <name> first)",
               ProtoName(tag.proto), source, tagName);
    }
    return;
  }
  float value = 0.0f;
  if (!ParseValue(tag.text, isMax ? kMaxSpread : kMaxFactor, &value)) {
    if (g_invalidLines < kMaxInvalidLines) {
      ++g_invalidLines;
      uhc::Log(L"spreadAnyAccuracy: %hs/%ls (%ls): <%ls>%ls</%ls> is not a number from 0 to %.0f; ignored",
               ProtoName(tag.proto), ActionName(key.name), source, tagName, text, tagName,
               static_cast<double>(isMax ? kMaxSpread : kMaxFactor));
    }
    return;
  }
  Spread& spread = g_spreads[key];
  (isMax ? spread.max : spread.factor) = value;
  // Most stock tactics files carry the stock values: "log" lists only the others.
  if (g_log && value != (isMax ? kStockMax : kStockFactor)) {
    if (g_valueLines < kMaxValueLines) {
      ++g_valueLines;
      uhc::Log(L"spreadAnyAccuracy: %hs/%ls (%ls): %ls %.2f", ProtoName(tag.proto), ActionName(key.name), source,
               tagName, static_cast<double>(value));
    } else {
      ++g_valuesNotLogged;
    }
  }
}

// From the database load hook (unittypes.h), before the protos' contents (their tactics files and
// <ProtoAction> children) are read: every load reads the tags again.
void ResetForDataLoad(char*) {
  g_spreads.clear();
  g_shotLines.clear();
  g_valueLines = 0;
  g_valuesNotLogged = 0;
  g_invalidLines = 0;
  g_shotLinesTotal = 0;
  g_loadReported = false;
  g_instantShots.clear();
  g_strayLines.clear();
  g_strayLinesTotal = 0;
  g_counts = {};
}

// After each world update: in another game (a new or loaded one can reuse the world's address, so
// the test is the step count [world+F8h] going up by more than 1, or the game time going back, as
// damageOverTime's), the pending instant shots are forgotten (their IDs are not that game's) and the
// "log" counts start again.
void Tick(char* world, std::int32_t) {
  if (world != World()) {
    return;
  }
  const std::uint32_t step = Field<std::uint32_t>(world, 0xF8);
  const std::uint32_t now = Field<std::uint32_t>(world, 0x108);
  if (world != g_tickWorld || step - g_tickStep > 1 || now < g_tickTime) {
    g_instantShots.clear();
    g_counts = {};
  }
  g_tickWorld = world;
  g_tickStep = step;
  g_tickTime = now;
}

// The unit whose obstruction holds the point and that a stray shot hits: any player's, alive, not
// the shooter or the projectile, not a projectile (the area damage skips those too), and not a Gaia
// resource (a tree, a mine, a hunt). Of several, the nearest centre in x and z, then the lowest ID,
// so every machine picks the same one. nullptr if none.
char* UnitAt(const char* world, const float* point, std::int32_t shooterId, std::int32_t projectileUnitId) {
  kUnitsNear(world, point, kQueryRadius, 1, &g_found);
  char* best = nullptr;
  float bestDistance = 0.0f;
  for (std::int32_t i = 0; i < g_found.count; ++i) {
    const std::int32_t id = g_found.data[i];
    if (id == shooterId || id == projectileUnitId) {
      continue;
    }
    char* unit = kUnitById(world, id);
    const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
    if (proto == nullptr || !IsAlive(unit) || kProtoFlag(proto, kFlagProjectile)) {
      continue;
    }
    const char* player = Field<const char*>(unit, 0x44);
    if (player != nullptr && Field<std::int32_t>(player, 0) == 0 && g_resourceType >= 0 &&
        kProtoIsType(proto, g_resourceType)) {
      continue;
    }
    if (ObstructionDistance(unit, point) > 0.0f) {
      continue;
    }
    const float dx = Field<float>(unit, 0x14) - point[0];
    const float dz = Field<float>(unit, 0x1C) - point[2];
    const float distance = dx * dx + dz * dz;
    if (best == nullptr || distance < bestDistance ||
        (distance == bestDistance && id < Field<std::int32_t>(best, 0x10))) {
      best = unit;
      bestDistance = distance;
    }
  }
  return best;
}

enum class Stray { kTarget, kArea, kUnit };

// "log": what a marked unit's stray shot hit. targetDistance < 0: a ground shot (no target).
void LogStray(const char* shooter, const char* action, Stray kind, const char* hit, const float* point,
              float targetDistance) {
  if (!g_log) {
    return;
  }
  const bool ground = targetDistance < 0.0f;
  unsigned& count = kind == Stray::kTarget ? g_counts.target
                    : kind == Stray::kArea ? g_counts.area
                    : ground               ? (hit != nullptr ? g_counts.groundUnit : g_counts.groundNone)
                    : hit != nullptr       ? g_counts.unit
                                           : g_counts.none;
  ++count;
  const unsigned total = g_counts.target + g_counts.area + g_counts.unit + g_counts.none + g_counts.groundUnit +
                         g_counts.groundNone;
  if (total >= g_counts.next) {
    g_counts.next *= 2;
    uhc::Log(L"spreadAnyAccuracy: %u marked shots so far: InstantBallistics %u on the target, %u area damage at "
             L"the point, %u on another unit, %u on nothing; ground shots without DamageArea %u on a unit, %u on "
             L"nothing",
             total, g_counts.target, g_counts.area, g_counts.unit, g_counts.none, g_counts.groundUnit,
             g_counts.groundNone);
  }
  if (g_strayLinesTotal >= kMaxStrayLines) {
    return;
  }
  const char* proto = Field<const char*>(shooter, 0x5C);
  const ActionKey key{proto == nullptr ? -1 : Field<std::int32_t>(proto, 0x04), Field<std::int32_t>(action, 0x04)};
  unsigned& lines = g_strayLines[key];
  if (lines >= kStrayLinesPerAction) {
    return;
  }
  ++lines;
  ++g_strayLinesTotal;
  wchar_t what[144] = L"it hits nothing";
  if (kind == Stray::kTarget) {
    swprintf_s(what, L"inside its target's obstruction, the target takes the hit");
  } else if (kind == Stray::kArea) {
    swprintf_s(what, L"the area damage lands there");
  } else if (hit != nullptr) {
    const char* owner = Field<const char*>(hit, 0x44);
    swprintf_s(what, L"it hits unit %d (%hs, player %d, at %.1f, %.1f)", Field<std::int32_t>(hit, 0x10),
               ProtoName(Field<const char*>(hit, 0x5C)), owner == nullptr ? -1 : Field<std::int32_t>(owner, 0),
               static_cast<double>(Field<float>(hit, 0x14)), static_cast<double>(Field<float>(hit, 0x1C)));
  }
  wchar_t off[56] = L" (a ground shot)";
  if (targetDistance >= 0.0f) {
    swprintf_s(off, L" (instant, %.2f m from its target's obstruction)", static_cast<double>(targetDistance));
  }
  uhc::Log(L"spreadAnyAccuracy: shot by unit %d (%hs/%ls) lands at (%.1f, %.1f)%ls: %ls",
           Field<std::int32_t>(shooter, 0x10), ProtoName(proto), ActionName(key.name),
           static_cast<double>(point[0]), static_cast<double>(point[2]), off, what);
}

// Once per data load, at the first miss: how many actions carry the tags.
void ReportLoad() {
  if (g_loadReported) {
    return;
  }
  g_loadReported = true;
  unsigned changed = 0;
  for (const auto& [key, spread] : g_spreads) {
    changed += spread.factor != kStockFactor || spread.max != kStockMax ? 1 : 0;
  }
  wchar_t more[64] = L"";
  if (g_valuesNotLogged > 0) {
    swprintf_s(more, L"; %u more values not logged", g_valuesNotLogged);
  }
  uhc::Log(L"spreadAnyAccuracy: %u action(s) of this data carry <MaxSpread> or <SpreadFactor>, %u of them with "
           L"values other than the stock 5.0 and 0.25%ls",
           static_cast<unsigned>(g_spreads.size()), changed, more);
}

}  // namespace

extern "C" {
// Read by the radius hook inside FUN_004CEF8C; the stock values except during a miss hook's call.
float g_uhcSpreadFactor = kStockFactor;
float g_uhcSpreadMax = kStockMax;
float g_uhcSpreadRadius = -1.0f;

void UhcSpreadHitHook();
void UhcSpreadMissHook();
void UhcSpreadRadiusHook();
void UhcSpreadGroundHook();
void UhcSpreadPrecalcHook();
void UhcSpreadInstantHook();
void UhcSpreadApplyHook();

// The precalc hook and the ground hook.
bool __stdcall UhcSpreadIsMarked(const char* shooter) { return IsMarked(shooter); }

bool __stdcall UhcSpreadMarkedGround(const char* shooter) {
  g_ground = IsMarked(shooter);
  return g_ground;
}

// The hit hook, for a shot the roll did not make a miss: true if the shooting unit is marked, so
// that the shot takes the miss stub too.
bool __stdcall UhcSpreadForceMiss(const char* shooter, const char*) {
  g_forced = IsMarked(shooter);
  return g_forced;
}

// The miss hook, before the stock offset: the shooting action's values, from the unit action
// [unitAction+4] (the player's copy of the action) and the shooting unit's proto.
void __stdcall UhcSpreadSelect(const char* unitAction, const char* shooter) {
  g_uhcSpreadFactor = kStockFactor;
  g_uhcSpreadMax = kStockMax;
  g_uhcSpreadRadius = -1.0f;
  g_tagged = false;
  g_shooter = shooter;
  g_marked = g_forced || IsMarked(shooter);
  ReportLoad();
  const char* action = unitAction == nullptr ? nullptr : Field<const char*>(unitAction, 0x04);
  const char* proto = shooter == nullptr ? nullptr : Field<const char*>(shooter, 0x5C);
  g_shotKey = {proto == nullptr ? -1 : Field<std::int32_t>(proto, 0x04),
               action == nullptr ? -1 : Field<std::int32_t>(action, 0x04)};
  if (proto == nullptr || action == nullptr || g_spreads.empty()) {
    return;
  }
  const auto it = g_spreads.find(g_shotKey);
  if (it != g_spreads.end()) {
    g_uhcSpreadFactor = it->second.factor;
    g_uhcSpreadMax = it->second.max;
    g_tagged = true;
  }
}

// The miss hook, after the stock offset: the log, then the stock values back. Returns the hit result
// the launch stores in [projectile+20h]: 2, a miss, which deals no damage; 3 for a marked unit, a
// ground shot (the TargetGround mode), which deals the attack where it lands.
std::int32_t __stdcall UhcSpreadDone() {
  if (g_log && g_shotLinesTotal < kMaxShotLines) {
    unsigned& lines = g_shotLines[g_shotKey];
    if (lines < kShotLinesPerAction) {
      ++lines;
      ++g_shotLinesTotal;
      const char* proto = g_shooter == nullptr ? nullptr : Field<const char*>(g_shooter, 0x5C);
      wchar_t radius[80] = L"no offset (FUN_004CEF8C found no target)";
      if (g_uhcSpreadRadius >= 0.0f && g_instant && g_aim != nullptr) {
        swprintf_s(radius, L"at (%.1f, %.1f), r = %.2f m", static_cast<double>(g_aim[0]), static_cast<double>(g_aim[2]),
                   static_cast<double>(g_uhcSpreadRadius));
      } else if (g_uhcSpreadRadius >= 0.0f) {
        swprintf_s(radius, L"r = %.2f m", static_cast<double>(g_uhcSpreadRadius));
      }
      uhc::Log(L"spreadAnyAccuracy: shot by unit %d (%hs/%ls): %ls, %ls (SpreadFactor %.2f, MaxSpread %.2f%ls)",
               g_shooter == nullptr ? -1 : Field<std::int32_t>(g_shooter, 0x10), ProtoName(proto),
               ActionName(g_shotKey.name),
               !g_marked   ? L"a miss"
               : g_instant ? L"marked unit, an InstantBallistics shot aimed at the offset point"
               : g_ground  ? L"marked unit, its shot lands at the offset point"
               : g_forced ? L"marked unit, a hit made a ground shot at the offset point"
                          : L"marked unit, a miss made a ground shot at the offset point",
               radius, static_cast<double>(g_uhcSpreadFactor), static_cast<double>(g_uhcSpreadMax),
               g_tagged ? L"" : L", stock values");
    }
  }
  g_uhcSpreadFactor = kStockFactor;
  g_uhcSpreadMax = kStockMax;
  const bool marked = g_marked;
  g_forced = false;
  g_marked = false;
  g_ground = false;
  g_instant = false;
  g_aim = nullptr;
  return marked ? kGroundShot : kMiss;
}

// The instant hook, before the offset: true for a marked shooter with a target unit and a
// projectile unit (the instant launch flies only with one); the shooting action's values are
// then selected as for a miss.
bool __stdcall UhcSpreadInstantSelect(const char* projectile, const char* unitAction, const char* shooter,
                                      const char* target) {
  if (target == nullptr || Field<const char*>(projectile, 0x00) == nullptr || !IsMarked(shooter)) {
    return false;
  }
  UhcSpreadSelect(unitAction, shooter);
  g_instant = true;
  return true;
}

// The instant hook, after the offset: an offset shot (r above the stock 1e-6, so the draws ran) is
// remembered for its arrival; then the log and the stock values, as for a miss. The hit result
// stays 1.
void __stdcall UhcSpreadInstantDone(const char* projectile, const float* aim) {
  g_aim = aim;
  if (g_uhcSpreadRadius > 1.0e-6f) {
    g_instantShots.insert(Field<std::int32_t>(Field<const char*>(projectile, 0x00), 0x10));
    while (g_instantShots.size() > kMaxPendingInstant) {
      g_instantShots.erase(g_instantShots.begin());
    }
  }
  UhcSpreadDone();
}

// The applier hook, at the head of FUN_0049BE95(projectile, targetId, point), on every hit or
// landing of every projectile. It changes nothing unless the shooter (still alive) is marked:
// - an InstantBallistics shot (mode 1) that the instant hook offset: the point it flew to
//   [projectile+70h] inside the target's obstruction hits the target as in stock; otherwise, with
//   <DamageArea>, the shot becomes a ground shot (mode 3) at that point, which deals the area
//   damage there; without, it hits the unit at that point, or nothing (a mode-1 shot with no live
//   target deals nothing);
// - a ground shot (mode 3, no target unit) without <DamageArea>: it hits the unit at the point where
//   it lands. With <DamageArea> it stays as it is.
void __stdcall UhcSpreadApply(char* projectile, std::int32_t* targetId, const float** point) {
  if (g_markerType < 0) {
    return;
  }
  const char* action = Field<const char*>(projectile, 0x10);
  if (action == nullptr) {
    return;
  }
  const std::int32_t mode = Field<std::int32_t>(projectile, 0x20);
  const bool instant = ActionFlag(action, kInstantBallistics);
  if (instant ? mode != 1 || g_instantShots.empty() : mode != kGroundShot) {
    return;
  }
  const char* world = World();
  if (world == nullptr) {
    return;
  }
  const char* projectileUnit = Field<const char*>(projectile, 0x00);
  const std::int32_t projectileUnitId = projectileUnit == nullptr ? -1 : Field<std::int32_t>(projectileUnit, 0x10);
  if (instant) {
    const auto pending = g_instantShots.find(projectileUnitId);
    if (projectileUnit == nullptr || pending == g_instantShots.end()) {
      return;
    }
    g_instantShots.erase(pending);
  } else if (*targetId >= 0 && kUnitById(world, *targetId) != nullptr) {
    return;  // a ground shot that hits a unit: as in stock
  } else if (HasDamageArea(action)) {
    return;
  }
  const std::int32_t shooterId = Field<std::int32_t>(projectile, 0x04);
  const char* shooter = kUnitById(world, shooterId);
  if (shooter == nullptr || !IsAlive(shooter) || !IsMarked(shooter)) {
    return;
  }
  if (!instant) {
    const float* landing = *point != nullptr ? *point : reinterpret_cast<const float*>(projectile + 0x70);
    char* hit = UnitAt(world, landing, shooterId, projectileUnitId);
    if (hit != nullptr) {
      *targetId = Field<std::int32_t>(hit, 0x10);
    }
    LogStray(shooter, action, Stray::kUnit, hit, landing, -1.0f);
    return;
  }
  const char* target = *targetId >= 0 ? kUnitById(world, *targetId) : nullptr;
  if (target == nullptr || !IsAlive(target)) {
    return;  // stock: no damage
  }
  const float* aim = reinterpret_cast<const float*>(projectile + 0x70);
  const float distance = ObstructionDistance(target, aim);
  if (distance <= 0.0f) {
    LogStray(shooter, action, Stray::kTarget, target, aim, distance);
    return;
  }
  if (HasDamageArea(action)) {
    g_point[0] = aim[0];
    g_point[1] = aim[1];
    g_point[2] = aim[2];
    *reinterpret_cast<std::int32_t*>(projectile + 0x20) = kGroundShot;
    *targetId = -1;
    *point = g_point;
    LogStray(shooter, action, Stray::kArea, nullptr, aim, distance);
    return;
  }
  char* hit = UnitAt(world, aim, shooterId, projectileUnitId);
  *targetId = hit == nullptr ? -1 : Field<std::int32_t>(hit, 0x10);
  LogStray(shooter, action, Stray::kUnit, hit, aim, distance);
}
}

namespace uhc {

Outcome ApplySpreadAnyAccuracy(const Config& config) {
  const Config::Args* args = config.First("spreadAnyAccuracy");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  bool typeGiven = false;
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else if (!typeGiven) {
      g_markerName = arg;
      typeGiven = true;
    } else {
      Log(L"spreadAnyAccuracy: unexpected argument %hs (expected: [UnitType] [log]); feature not applied",
          arg.c_str());
      return Outcome::kFailed;
    }
  }
  // The hit hook jumps straight to the miss hook, and the miss hook relies on the radius hook: all
  // three are written, or none.
  if (!VerifyAll("spreadAnyAccuracy", {&sites::kSpreadHitRoll, &sites::kSpreadMissStub, &sites::kSpreadRadius,
                                       &sites::kSpreadDraws, &sites::kIsA, &sites::kSpreadPrecalcGate,
                                       &sites::kSpreadGroundStore, &sites::kSpreadInstantMode,
                                       &sites::kSpreadInstantLaunch, &sites::kSpreadApplierHead,
                                       &sites::kSpreadInstantArrival, &sites::kUnitsNearPoint, &sites::kUnitById,
                                       &sites::kProtoFlag}) ||
      !RequestAbstractUnitType(g_markerName.c_str(), &g_markerType) ||
      !RequestAbstractUnitType("Resource", &g_resourceType) || !OnDatabaseLoad(&ResetForDataLoad) ||
      !AddActionTagHandler(&OnActionTag) || !AddWorldTick(&Tick)) {
    return Outcome::kFailed;
  }
  if (!WriteJmp(sites::kSpreadRadius.va, reinterpret_cast<const void*>(&UhcSpreadRadiusHook), 27) ||
      !WriteJmp(sites::kSpreadMissStub.va, reinterpret_cast<const void*>(&UhcSpreadMissHook), 7) ||
      !WriteJmp(sites::kSpreadHitRoll.va, reinterpret_cast<const void*>(&UhcSpreadHitHook), 9) ||
      !WriteJmp(sites::kSpreadGroundStore.va, reinterpret_cast<const void*>(&UhcSpreadGroundHook), 7) ||
      !WriteJmp(sites::kSpreadPrecalcGate.va, reinterpret_cast<const void*>(&UhcSpreadPrecalcHook), 8) ||
      !WriteJmp(sites::kSpreadApplierHead.va, reinterpret_cast<const void*>(&UhcSpreadApplyHook), 6) ||
      !WriteJmp(sites::kSpreadInstantMode.va, reinterpret_cast<const void*>(&UhcSpreadInstantHook), 7)) {
    return Outcome::kFailed;
  }
  Log(L"spreadAnyAccuracy: <MaxSpread> and <SpreadFactor> are read per action (stock 5.0 and 0.25) and every "
      L"miss uses them; units of unittype %hs scatter every precalculated and InstantBallistics shot, and a "
      L"stray shot hits what it lands on%ls (multiplayer unverified)",
      g_markerName.c_str(), g_log ? L"; values and shots logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/spread_hooks.asm

```asm
; Hooks for spreadAnyAccuracy (features/spread.cpp). Each is entered through a jmp written over the
; stock code and leaves through an explicit jmp to a verified continuation (docs/engine-symbols.md,
; "Projectile accuracy and spread"). The tags are read through the shared action tag hook
; (actiontag_hooks.asm).
.686
.model flat, c
option casemap :none

include common.inc

UhcSpreadForceMiss PROTO STDCALL :DWORD, :DWORD
UhcSpreadSelect PROTO STDCALL :DWORD, :DWORD
UhcSpreadDone PROTO STDCALL            ; returns the hit result to store: 2 or 3
UhcSpreadIsMarked PROTO STDCALL :DWORD
UhcSpreadMarkedGround PROTO STDCALL :DWORD
UhcSpreadInstantSelect PROTO STDCALL :DWORD, :DWORD, :DWORD, :DWORD
UhcSpreadInstantDone PROTO STDCALL :DWORD, :DWORD
UhcSpreadApply PROTO STDCALL :DWORD, :DWORD, :DWORD

EXTERNDEF g_uhcSpreadFactor:DWORD       ; float: SpreadFactor of the shot being offset (stock 0.25)
EXTERNDEF g_uhcSpreadMax:DWORD          ; float: MaxSpread of the shot being offset (stock 5.0)
EXTERNDEF g_uhcSpreadRadius:DWORD       ; float: the radius the offset used, for the log

.data
afterRoll           dd 00499899h    ; mov [esi+20h],ebx: the projectile's hit result
missOffsetFn        dd 004CEF8Ch    ; FUN_004CEF8C, bool thiscall(projectile, Vector* point), ret 4
radiusCheck         dd 004CF026h    ; fld [esp+0Ch] / fcomp [1e-6]: the stock "r > 0" test
afterGround         dd 004C4DF3h    ; jmp 4998A7h, after the store of the ground shot
precalcGo           dd 004997B6h    ; test edi,edi: the precalculated block's next test
precalcSkip         dd 004998A7h    ; past the block
instantGo           dd 004998A0h    ; mov edi,[esp+0ECh]: the launch after the mode store
applierGo           dd 0049BE9Bh    ; mov edx,[0C66234h]: the applier after its sub esp,1D8h

.code

; Replaces cmp ebx,2 / je 4CEF7Bh (9 bytes) at 0x499890 in the projectile launch, after the
; precalculated roll (EBX = 1 hit, 2 miss) and the target leading 0x4A5B02. ESI = the projectile,
; EDI = the shooting (tactics) action, [esp+18h] = the unit action, [esp+0E8h] = the shooting unit,
; [esp+28h] = the impact point. A miss goes on to the miss stub as in stock; any other result
; (a hit, or PerfectAccuracy's 1) of a unit whose proto has the marker type goes there too with
; EBX = 2, and the miss hook then makes it a ground shot. EAX, ECX, EDX and the flags are free on
; both continuations: 0x499899 stores EBX and overwrites them before reading them
; (mov [esi+20h],ebx / mov ebx,[esp+18h] / mov edi,[esp+0ECh] / mov ecx,[esp+10h] / ... /
; test eax,eax), and the miss stub calls FUN_004CEF8C, which clobbers them.
UhcSpreadHitHook PROC
    TRACE_ONCE "spreadAnyAccuracy hit roll (0x499890)"
    cmp ebx, 2                          ; stolen 0x499890
    je UhcSpreadMissHook                ; stolen 0x499893: je 4CEF7Bh (the stub this file replaces)
    pushad
    push edi                            ; the shooting action
    push dword ptr [esp+24h+0E8h]       ; the shooting unit
    call UhcSpreadForceMiss             ; AL = 1: scatter this shot
    test al, al
    popad                               ; keeps the flags
    jne forced
    jmp afterRoll
forced:
    mov ebx, 2                          ; a miss: [projectile+20h] = 2 at 0x499899
    jmp UhcSpreadMissHook
UhcSpreadHitHook ENDP

; Replaces lea eax,[esp+28h] / push eax / mov ecx,esi (7 bytes) at 0x4CEF7B, the stub every miss
; reaches (from 0x499893, now this file's hit hook, and from the failed lead at 0x6A4BCA, both with
; EBX = 2). The stub's stock code is call 4CEF8Ch / jmp 499899h; the hook makes that call itself,
; with the shooting action's SpreadFactor and MaxSpread in the two globals the radius hook reads,
; then puts the stock values back. For a marked shooter EBX becomes 3, the TargetGround mode, so the
; projectile deals its attack where it lands (a miss, 2, deals none). Same frame as the hit hook.
; FUN_004CEF8C keeps EBX, ESI, EDI and EBP (it saves them), and the stock call already clobbered
; EAX, ECX and EDX.
UhcSpreadMissHook PROC
    TRACE_ONCE "spreadAnyAccuracy miss offset (0x4CEF7B)"
    pushad
    push dword ptr [esp+20h+0E8h]       ; the shooting unit
    push dword ptr [esp+24h+18h]        ; the unit action
    call UhcSpreadSelect
    popad
    lea eax, dword ptr [esp+28h]        ; stolen 0x4CEF7B: the impact point
    push eax
    mov ecx, esi                        ; the projectile
    call missOffsetFn                   ; stock 0x4CEF82
    pushad
    call UhcSpreadDone                  ; the log; the stock values back; EAX = the hit result
    mov dword ptr [esp+10h], eax        ; popad's EBX: 2, or 3 (a ground shot) for a marked unit
    popad
    jmp afterRoll                       ; stock 0x4CEF87: jmp 499899h
UhcSpreadMissHook ENDP

; Replaces mov [esi+20h],3 (7 bytes) at 0x4C4DEC, where a TargetGround shot leaves its ground lead, in
; the launch's frame (see the hit hook): [esp+28h] = the impact point. A marked shooter's point moves
; as a miss's does, by FUN_004CEF8C with the action's values; the shot stays a ground shot. Everything
; is saved around the call, so the continuation sees what it sees in stock.
UhcSpreadGroundHook PROC
    TRACE_ONCE "spreadAnyAccuracy ground shot (0x4C4DEC)"
    mov dword ptr [esi+20h], 3          ; stolen
    pushad
    push dword ptr [esp+20h+0E8h]       ; the shooting unit
    call UhcSpreadMarkedGround
    test al, al
    popad
    je done
    pushad
    push dword ptr [esp+20h+0E8h]       ; the shooting unit
    push dword ptr [esp+24h+18h]        ; the unit action
    call UhcSpreadSelect
    lea eax, dword ptr [esp+20h+28h]    ; the impact point
    push eax
    mov ecx, esi                        ; the projectile
    call missOffsetFn
    call UhcSpreadDone
    popad
done:
    jmp afterGround
UhcSpreadGroundHook ENDP

; Replaces test al,al / je 4998A7h (8 bytes) at 0x4997AE, the test of the cfg var ballisticPrecalcHits,
; with EBX = the unit action and the frame of the hit hook. With the var off, a marked shooter still
; goes through the precalculated block, so its shots scatter. EAX, ECX and EDX are free: the block
; writes them first.
UhcSpreadPrecalcHook PROC
    test al, al                         ; stolen
    jne go
    TRACE_ONCE "spreadAnyAccuracy precalc off (0x4997AE)"
    pushad
    push dword ptr [esp+20h+0E8h]       ; the shooting unit
    call UhcSpreadIsMarked
    test al, al
    popad
    jne go
    jmp precalcSkip
go:
    jmp precalcGo
UhcSpreadPrecalcHook ENDP

; Replaces mov [esi+20h],1 (7 bytes) at 0x4A9455, where an InstantBallistics shot leaves the
; precalculated block (the jne at 0x499801, its only branch) before the stock jmp 4998A0h, in the
; launch's frame (see the hit hook: [esp+18h] the unit action, [esp+0E8h] the shooting unit,
; [esp+0ECh] the target unit, [esp+28h] the impact point). For a marked shooter with a target, the
; point moves as a miss's does, by FUN_004CEF8C with the action's values; the instant launch
; 0x4A958F then copies it to [projectile+70h], where the shot flies. The mode stays 1: the
; applier hook decides at the arrival what the shot hits. Everything is saved around the calls,
; and the continuation 0x4998A0 reads no flag before writing them.
UhcSpreadInstantHook PROC
    TRACE_ONCE "spreadAnyAccuracy instant shot (0x4A9455)"
    mov dword ptr [esi+20h], 1          ; stolen
    pushad
    push dword ptr [esp+20h+0ECh]       ; the target unit (or 0)
    push dword ptr [esp+24h+0E8h]       ; the shooting unit
    push dword ptr [esp+28h+18h]        ; the unit action
    push esi                            ; the projectile
    call UhcSpreadInstantSelect         ; AL = 1: offset this shot (the values are selected)
    test al, al
    popad
    je done
    pushad
    lea eax, dword ptr [esp+20h+28h]    ; the impact point
    push eax
    mov ecx, esi                        ; the projectile
    call missOffsetFn
    lea eax, dword ptr [esp+20h+28h]    ; the impact point, now offset
    push eax
    push esi
    call UhcSpreadInstantDone           ; the log, the shot remembered, the stock values back
    popad
done:
    jmp instantGo
UhcSpreadInstantHook ENDP

; Replaces sub esp,1D8h (6 bytes) at 0x49BE95, the head of the attack applier FUN_0049BE95
; (thiscall(projectile, targetId, point), ret 8; every caller enters at its head). ECX = the
; projectile, [esp+4] the target ID, [esp+8] the point. The C++ call may rewrite those two
; arguments and the projectile's mode [ecx+20h], so that a marked unit's stray shot hits what it
; lands on; the stock body then runs on them. The flags are free at a function's head.
UhcSpreadApplyHook PROC
    TRACE_ONCE "spreadAnyAccuracy attack applier (0x49BE95)"
    pushad
    lea eax, dword ptr [esp+20h+8]      ; the point argument
    push eax
    lea eax, dword ptr [esp+24h+4]      ; the target ID argument
    push eax
    push ecx                            ; the projectile
    call UhcSpreadApply
    popad
    sub esp, 1D8h                       ; stolen
    jmp applierGo
UhcSpreadApplyHook ENDP

; Replaces fmul [0BA0AECh] (0.25) / fst [esp+0Ch] / fcomp [0BA0AF8h] (5.0) / fnstsw ax / test ah,41h /
; je 4E2CE3h (27 bytes) at 0x4CF00B in FUN_004CEF8C, with ST0 = d, the 2D distance from the
; projectile to the impact point (or 1.0 without a projectile unit, from 0x4E2CFD). It computes
; r = min(d * g_uhcSpreadFactor, g_uhcSpreadMax) into [esp+0Ch] as the stock code does with 0.25 and
; 5.0, and continues at the stock "r > 1e-6" test, so the two random draws uniform(-r, r) stay the
; stock code's. The stock clamp at 0x4E2CE3 skipped that test, which only matters for a MaxSpread
; of 0: then nothing is drawn, as for a stock r of 0. The x87 stack is empty on leaving, as after the
; stock fcomp; EAX is free (the test overwrites AX with fnstsw).
UhcSpreadRadiusHook PROC
    fmul dword ptr [g_uhcSpreadFactor]
    fst dword ptr [esp+0Ch]
    fcomp dword ptr [g_uhcSpreadMax]
    fnstsw ax
    TRACE_ONCE "spreadAnyAccuracy miss radius (0x4CF00B)" ; after the fcomp: the x87 stack is empty
    test ah, 41h
    jne notAbove                        ; r <= MaxSpread (or unordered)
    mov eax, g_uhcSpreadMax
    mov dword ptr [esp+0Ch], eax
notAbove:
    mov eax, dword ptr [esp+0Ch]
    mov g_uhcSpreadRadius, eax
    jmp radiusCheck
UhcSpreadRadiusHook ENDP

END
```

## desperateFight

Contract: [desperateFight](../porting-to-another-dll.md#desperatefight).

Besides the core helpers, it needs: [`protoswitch.h`](helpers.md#onoff-switch-of-a-passive-ability), [`prototags.h`](helpers.md#proto-tags), [`rofreads.h`](helpers.md#rof-reads), [`techsubtypes.h`](helpers.md#tech-subtypes), [`unittypes.h`](helpers.md#extra-abstract-unit-types).

Sites: `XmlText` `0x402733` (9 B), `MaxHitpointsGetter` `0x480408` (38 B), `XmlAttribute` `0x598F37` (16 B), `EffectValueApply` `0x7F892A` (16 B).

### src/features/desperatefight.cpp

```cpp
// desperateFight [log]: a unit attacks faster when its hit points are low.
//
// <DesperateFight below="0.5">1.25</DesperateFight> in a proto, one tag per threshold (up to 8): while the unit has
// less than that share of its 100 % hit points, its attacks come that many times as often. With several, the lowest
// threshold it is under decides; the factors do not multiply. An empty <DesperateFight/> takes the two defaults, below
// 0.5 x 1.25 and below 0.3 x 1.5. active="0" on any of them: the proto starts without the ability, for a tech to turn
// it on. The Data tech subtype DesperateFight (1 on, 0 off) does that on the player's copy of the proto; on a proto
// with no tag it uses the defaults.
//
// The interval is the tactics ROF, through the shared reads of rofreads.h, so it covers ranged and melee attacks and
// the rate of their animation. The factor is worked out at each read from the unit's hit points: nothing is kept, and
// a saved game needs nothing. "100 %" is overhealHitpointBars' reference, which is the maximum for a unit it does not
// mark or with that key off.
#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cwchar>
#include <string>
#include <unordered_map>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../protoswitch.h"
#include "../prototags.h"
#include "../rofreads.h"
#include "../techsubtypes.h"
#include "../unittypes.h"

extern "C" float UhcOverhealReferenceOf(const char* unit);  // overheal_hooks.asm, cdecl

namespace {

constexpr std::size_t kMaxSteps = 8;
constexpr unsigned kMaxLogLines = 400;

using XmlAttributeFn = bool(__thiscall*)(const void* node, const char* name, const void** out);
const auto kXmlAttribute = reinterpret_cast<XmlAttributeFn>(0x00598F37);
using XmlTextFn = const char*(__thiscall*)(const void* text);
const auto kXmlText = reinterpret_cast<XmlTextFn>(0x00402733);

struct Step {
  float below;   // share of the 100 % hit points
  float factor;  // attacks this many times as often
};

struct Ability {
  std::vector<Step> steps;  // lowest threshold first
  bool active = true;
};

const std::vector<Step> kDefaultSteps = {{0.3f, 1.5f}, {0.5f, 1.25f}};

std::unordered_map<std::int32_t, Ability> g_tags;  // by proto ID; cleared at each data load
uhc::ProtoSwitch g_techs;
bool g_log = false;
unsigned g_logLines = 0;
std::unordered_map<std::int32_t, float> g_lastFactor;  // "log" only: by unit ID

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

const char* ProtoName(const char* proto) {
  const char* name = Field<const char*>(proto, 0x10);
  return name == nullptr ? "?" : name;
}

const char* Attribute(const char* node, const char* name) {
  const void* text = nullptr;
  return kXmlAttribute(node, name, &text) && text != nullptr ? kXmlText(text) : nullptr;
}

const std::vector<Step>& StepsOf(const Ability* tag) {
  return tag == nullptr || tag->steps.empty() ? kDefaultSteps : tag->steps;
}

void LogChange(const char* unit, const char* proto, float share, float factor, std::int32_t rof, std::int32_t interval) {
  auto [last, added] = g_lastFactor.try_emplace(Field<std::int32_t>(unit, 0x10), 1.0f);
  if (last->second == factor || g_logLines >= kMaxLogLines) {
    return;
  }
  last->second = factor;
  ++g_logLines;
  uhc::Log(L"desperateFight: unit %d (%hs) of player %d at %.0f %% of its hit points attacks x%g: every %d ms, not %d",
           Field<std::int32_t>(unit, 0x10), ProtoName(proto), Field<std::int32_t>(Field<const char*>(unit, 0x44), 0),
           static_cast<double>(share * 100.0f), static_cast<double>(factor), interval, rof);
}

// From the five ROF reads (rofreads.h): the interval in ms, divided by the factor of the unit's hit points.
std::int32_t __stdcall DesperateRof(const char* unitAction, std::int32_t rof, uhc::RofRead) {
  const char* unit = Field<const char*>(unitAction, 0x10);
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  if (proto == nullptr) {
    return rof;
  }
  const auto found = g_tags.find(Field<std::int32_t>(proto, 8));
  const Ability* tag = found == g_tags.end() ? nullptr : &found->second;
  if (!g_techs.On(proto, tag != nullptr && tag->active)) {
    return rof;
  }
  const float full = UhcOverhealReferenceOf(unit);
  if (!(full > 0.0f)) {
    return rof;
  }
  const float share = Field<float>(unit, 0x64) / full;
  float factor = 1.0f;
  for (const Step& step : StepsOf(tag)) {
    if (share < step.below) {
      factor = step.factor;
      break;
    }
  }
  const double scaled = static_cast<double>(rof) / static_cast<double>(factor);
  const std::int32_t interval = factor == 1.0f ? rof : scaled > 2.0e9 ? 2000000000 : scaled < 1.0 ? 1 : static_cast<std::int32_t>(scaled);
  if (g_log) {
    LogChange(unit, proto, share, factor, rof, interval);
  }
  return interval;
}

void SyncGate() { uhc::SetRofGate(&DesperateRof, !g_tags.empty() || !g_techs.Empty()); }

void Reset(char*) {
  g_tags.clear();
  g_techs.Clear();
  g_lastFactor.clear();
  g_logLines = 0;
  SyncGate();
}

bool ParseNumber(const std::wstring& text, double low, double high, float* out) {
  wchar_t* end = nullptr;
  const double value = std::wcstod(text.c_str(), &end);
  while (end != nullptr && *end == L' ') {
    ++end;
  }
  if (text.empty() || end == text.c_str() || *end != L'\0' || !(value > low) || value > high) {
    return false;
  }
  *out = static_cast<float>(value);
  return true;
}

bool __cdecl ReadTag(void*, const char* node, char* proto) {
  const wchar_t* text = Field<const wchar_t*>(node, 0x14);
  const std::wstring value = text == nullptr ? L"" : text;
  const char* below = Attribute(node, "below");
  const char* active = Attribute(node, "active");
  const std::int32_t id = Field<std::int32_t>(proto, 8);
  const auto found = g_tags.find(id);
  Ability ability = found == g_tags.end() ? Ability{} : found->second;
  if (active != nullptr && std::string(active) == "0") {
    ability.active = false;
  }
  if (below == nullptr && value.find_first_not_of(L" \t\r\n") == std::wstring::npos) {
    g_tags[id] = ability;
    SyncGate();
    if (g_log) {
      uhc::Log(L"desperateFight: proto %hs: the default thresholds%ls", ProtoName(proto),
               ability.active ? L"" : L", off until a tech turns it on");
    }
    return true;
  }
  Step step{};
  if (below == nullptr || !ParseNumber(std::wstring(below, below + std::char_traits<char>::length(below)), 0.0, 1.0, &step.below) ||
      !ParseNumber(value, 0.0, 100.0, &step.factor) || ability.steps.size() == kMaxSteps) {
    uhc::Log(L"desperateFight: proto %hs: expected <DesperateFight below=\"share\">factor</DesperateFight>, a share above 0 "
             L"and up to 1, a factor above 0 and up to 100, at most %u of them; this one is ignored",
             ProtoName(proto), static_cast<unsigned>(kMaxSteps));
    return true;
  }
  ability.steps.push_back(step);
  std::stable_sort(ability.steps.begin(), ability.steps.end(), [](const Step& a, const Step& b) { return a.below < b.below; });
  g_tags[id] = ability;
  SyncGate();
  if (g_log) {
    uhc::Log(L"desperateFight: proto %hs attacks x%g below %g %% of its hit points%ls", ProtoName(proto),
             static_cast<double>(step.factor), static_cast<double>(step.below * 100.0f),
             ability.active ? L"" : L", off until a tech turns it on");
  }
  return true;
}

void ChangeByTech(char* proto, const char* base, float amount, std::uint8_t relativity, bool unapply) {
  const auto tag = g_tags.find(Field<std::int32_t>(base, 8));
  const bool on = g_techs.Change(proto, tag != g_tags.end() && tag->second.active, amount, relativity, unapply);
  SyncGate();
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    uhc::Log(L"desperateFight: a tech turns it %ls for a player's %hs", on ? L"on" : L"off", ProtoName(proto));
  }
}

}  // namespace

namespace uhc {

Outcome ApplyDesperateFight(const Config& config) {
  const Config::Args* args = config.First("desperateFight");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") != 0) {
      Log(L"desperateFight: unexpected argument %hs (only \"log\"); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
    g_log = true;
  }
  if (!VerifyAll("desperateFight", {&sites::kXmlAttribute, &sites::kXmlText, &sites::kMaxHitpointsGetter,
                                    &sites::kEffectValueApply}) ||
      !OnDatabaseLoad(&Reset) || !AddProtoTagHandler("DesperateFight", &ReadTag) ||
      !AddTechSubtype("DesperateFight", &ChangeByTech) || !AddRofFilter(&DesperateRof, "desperateFight")) {
    return Outcome::kFailed;
  }
  Log(L"desperateFight: units with <DesperateFight> attack faster under its shares of their hit points (Data subtype "
      L"DesperateFight; multiplayer unverified)");
  return Outcome::kApplied;
}

}  // namespace uhc
```

## containedUnitsROF

Contract: [containedUnitsROF](../porting-to-another-dll.md#containedunitsrof).

Besides the core helpers, it needs: [`rofreads.h`](helpers.md#rof-reads), [`unittypes.h`](helpers.md#extra-abstract-unit-types).

Sites: `XmlText` `0x402733` (9 B), `XmlAttribute` `0x598F37` (16 B), `RofNextChild` `0x5FA126` (4 B), `DotProtoActionCall` `0x5FA20E` (5 B), `TacticsActionCall` `0x5FA60A` (25 B), `RofScaleTag` `0x5FEDFC` (39 B).

### src/features/containedrof.cpp

```cpp
// containedUnitsROF: <ScaleByContainedUnits target="ROF"> makes an attack fire faster with the units inside.
//
// Stock: the tactics tag ScaleByContainedUnits (handler 0x5FEDFC, bit 18 of the action's flag bytes) multiplies
// an attack's DAMAGE by the unit's contained count [unit+74h], at most DamageFactorCap [action+48h] when that is
// above 0 (the projectile launch, 0x4996C7). Its text is read as an integer and only 1 sets the bit: an empty tag
// clears it. The XML attribute "target" is not read.
//
// With this key, the handler reads the attribute. target="ROF" (any case): the action's interval is divided by
// the units inside, at most DamageFactorCap when the action has one; the damage is the stock one (bit 18 is
// cleared), and the action is active only with someone inside (bit 17, ActiveIfContainsUnits, is set), so an
// empty building does not fire. An empty tag with the attribute turns it on; a text of 0 turns it off. No
// attribute, or target="Damage": stock. Gather actions are autoGatherScaleByContained's.
//
// The interval: every attack action (HandAttack, RangedAttack and the other types of the class, vtable 0xB96278)
// waits through 0x48FA69(action manager, ms), which also applies ROF modifiers. Five reads of the tactics ROF
// [action+34h] feed it or the attack's animation rate; the shared hooks of rofreads.h pass each one through
// ContainedRofScale. An override ROF ([unitAction+6Ch]+28h, set by something other than the tactics)
// is not scaled.
#include <windows.h>

#include <compare>
#include <cstdint>
#include <cstring>
#include <cwctype>
#include <map>
#include <string>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../rofreads.h"
#include "../unittypes.h"

extern "C" {
void UhcContainedRofTagHook();
}

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +140h database
constexpr std::uint32_t kFromProtoAction = 0x005FA213;
constexpr unsigned kMaxTagLines = 200;
constexpr unsigned kMaxInvalidLines = 50;
constexpr unsigned kMaxIntervalLines = 100;

// Flag bits of an action, in its bytes [+64h] (count of bits [+68h]).
constexpr std::int32_t kActiveIfContains = 17;  // <ActiveIfContainsUnits>, set at 0x5FEDD3
constexpr std::int32_t kScaleByContained = 18;  // <ScaleByContainedUnits>, set at 0x5FEE1A

using XmlAttributeFn = bool(__thiscall*)(const void* node, const char* name, const void** out);
const auto kXmlAttribute = reinterpret_cast<XmlAttributeFn>(0x00598F37);
using XmlTextFn = const char*(__thiscall*)(const void* text);
const auto kXmlText = reinterpret_cast<XmlTextFn>(0x00402733);

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

const char* Database() {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  return game == nullptr ? nullptr : Field<const char*>(game, 0x140);
}

// ProtoAction names: [database+1FD8h] holds one UTF-16 string per name index, [+1FDCh] the count.
const wchar_t* ActionName(std::int32_t index) {
  const char* database = Database();
  if (database == nullptr || index < 0 || index >= Field<std::int32_t>(database, 0x1FDC)) {
    return L"?";
  }
  const wchar_t* name = Field<const wchar_t* const*>(database, 0x1FD8)[index];
  return name != nullptr ? name : L"?";
}

const char* ProtoName(const char* proto) {
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name != nullptr ? name : "?";
}

bool FlagBit(const char* action, std::int32_t bit) {
  if (Field<std::int32_t>(action, 0x68) <= bit) {
    return false;
  }
  const auto* bytes = Field<const std::uint8_t*>(action, 0x64);
  return (bytes[bit >> 3] & (1u << (bit & 7))) != 0;
}

void SetFlagBit(const char* action, std::int32_t bit, bool on) {
  auto* bytes = Field<std::uint8_t*>(action, 0x64);
  if (on) {
    bytes[bit >> 3] = static_cast<std::uint8_t>(bytes[bit >> 3] | (1u << (bit & 7)));
  } else {
    bytes[bit >> 3] = static_cast<std::uint8_t>(bytes[bit >> 3] & ~(1u << (bit & 7)));
  }
}

// Every player's copy of a proto and of its actions keeps the proto ID [proto+4] and the action's name index
// [action+4] (as for spreadAnyAccuracy), so the key finds the entry from the copy a unit attacks with.
struct ActionKey {
  std::int32_t proto;
  std::int32_t name;
  auto operator<=>(const ActionKey&) const = default;
};

struct Entry {
  bool setActive = false;  // bit 17 was clear and this key set it
  std::int32_t lastInterval = -1;  // "log": the last interval logged; only a change is logged
};

// Filled while the data loads and read on the game thread at each attack; cleared on every data load.
std::map<ActionKey, Entry> g_entries;
bool g_log = false;
unsigned g_tagLines = 0;
unsigned g_invalidLines = 0;
unsigned g_intervalLines = 0;

std::int32_t __stdcall ContainedRofScale(const char* unitAction, std::int32_t rof, uhc::RofRead read);

// The shared ROF hooks call this key only while the table has an entry.
void SyncCount() { uhc::SetRofGate(&ContainedRofScale, !g_entries.empty()); }

// A ROF entry of this action is dropped by a later tag of the same action (a protoy <ProtoAction> after its
// tactics <action>): the last tag wins, as for the stock bit.
void Drop(const ActionKey& key, const char* action) {
  const auto found = g_entries.find(key);
  if (found == g_entries.end()) {
    return;
  }
  if (found->second.setActive) {
    SetFlagBit(action, kActiveIfContains, false);
  }
  g_entries.erase(found);
  SyncCount();
}

bool IsBlank(const wchar_t* text) {
  if (text == nullptr) {
    return true;
  }
  while (*text != L'\0') {
    if (!std::iswspace(*text)) {
      return false;
    }
    ++text;
  }
  return true;
}

// The attribute's value, or nullptr without one. The name is tried as written in the request and capitalised.
const char* TargetAttribute(const char* node) {
  for (const char* name : {"target", "Target", "TARGET"}) {
    const void* text = nullptr;
    if (kXmlAttribute(node, name, &text) && text != nullptr) {
      const char* value = kXmlText(text);
      return value != nullptr ? value : "";
    }
  }
  return nullptr;
}

void ResetForDataLoad(char*) {
  g_entries.clear();
  SyncCount();
  g_tagLines = 0;
  g_invalidLines = 0;
  g_intervalLines = 0;
}

}  // namespace

extern "C" {

// From the hook in the ScaleByContainedUnits handler (0x5FEE0C), after the stock read of the text into value
// (0 when it is not a number). node is the tag, proto and action the parser's arguments, returnAddress the
// parser's caller. Returns 1 when the tag is handled here (the hook goes on to the next child), 0 for the stock
// code (bit 18 from value).
std::int32_t __stdcall UhcContainedRofTag(const char* node, const char* proto, char* action, std::int32_t value,
                                          std::uint32_t returnAddress) {
  if (node == nullptr || proto == nullptr || action == nullptr) {
    return 0;
  }
  const ActionKey key{Field<std::int32_t>(proto, 0x04), Field<std::int32_t>(action, 0x04)};
  const wchar_t* source = returnAddress == kFromProtoAction ? L"protoy" : L"tactics";
  const char* target = TargetAttribute(node);
  if (target == nullptr || _stricmp(target, "Damage") == 0) {
    Drop(key, action);
    return 0;
  }
  if (_stricmp(target, "ROF") != 0) {
    Drop(key, action);
    if (g_invalidLines < kMaxInvalidLines) {
      ++g_invalidLines;
      uhc::Log(L"containedUnitsROF: %hs/%ls (%ls): target=\"%hs\" is neither ROF nor Damage; the stock tag",
               ProtoName(proto), ActionName(key.name), source, target);
    }
    return 0;
  }
  if (Field<std::int32_t>(action, 0x68) <= kScaleByContained) {
    return 0;  // not an action's flag set: never seen
  }
  const wchar_t* text = Field<const wchar_t*>(node, 0x14);
  const bool on = IsBlank(text) || value == 1;
  if (!on) {
    Drop(key, action);
    SetFlagBit(action, kScaleByContained, false);
    return 1;
  }
  if (key.name < 0) {
    // Only possible in a tactics <action> whose <name> comes later.
    if (g_invalidLines < kMaxInvalidLines) {
      ++g_invalidLines;
      uhc::Log(L"containedUnitsROF: %hs (%ls): <ScaleByContainedUnits target=\"ROF\"> before the action's <name>; "
               L"the stock tag (put <name> first)",
               ProtoName(proto), source);
    }
    return 0;
  }
  SetFlagBit(action, kScaleByContained, false);
  auto [entry, added] = g_entries.try_emplace(key);
  if (added) {
    entry->second.setActive = !FlagBit(action, kActiveIfContains);
    SyncCount();
  }
  SetFlagBit(action, kActiveIfContains, true);
  if (g_log && g_tagLines < kMaxTagLines) {
    ++g_tagLines;
    uhc::Log(L"containedUnitsROF: %hs/%ls (%ls): the interval is divided by the units inside", ProtoName(proto),
             ActionName(key.name), source);
  }
  return 1;
}

}  // extern "C"

namespace {

// From the five ROF reads (rofreads.h), all treated alike: unitAction is the attack's unit action ([+4] its
// tactics action, [+10h] its unit), rof the tactics ROF in ms (above 0). Returns the interval to use.
std::int32_t __stdcall ContainedRofScale(const char* unitAction, std::int32_t rof, uhc::RofRead) {
  if (unitAction == nullptr || rof <= 0) {
    return rof;
  }
  const char* action = Field<const char*>(unitAction, 0x04);
  const char* unit = Field<const char*>(unitAction, 0x10);
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  if (action == nullptr || proto == nullptr) {
    return rof;
  }
  const auto found = g_entries.find(ActionKey{Field<std::int32_t>(proto, 0x04), Field<std::int32_t>(action, 0x04)});
  if (found == g_entries.end()) {
    return rof;
  }
  // The stock damage factor's rule (0x4996C7..0x49970A): the count, or the cap when the count is above it and
  // the cap is above 0. Nobody inside: the action is inactive (bit 17), unless a later <ActiveIfContainsUnits>0
  // cleared it; then the stock interval.
  const std::int32_t inside = Field<std::int32_t>(unit, 0x74);
  const float cap = Field<float>(action, 0x48);
  double factor = static_cast<double>(inside);
  if (cap > 0.0f && factor > static_cast<double>(cap)) {
    factor = static_cast<double>(cap);
  }
  if (!(factor > 0.0)) {
    return rof;
  }
  double scaled = static_cast<double>(rof) / factor;
  if (scaled > 2.0e9) {
    scaled = 2.0e9;
  }
  std::int32_t interval = static_cast<std::int32_t>(scaled);
  if (interval < 1) {
    interval = 1;
  }
  if (g_log && found->second.lastInterval != interval && g_intervalLines < kMaxIntervalLines) {
    found->second.lastInterval = interval;
    ++g_intervalLines;
    uhc::Log(L"containedUnitsROF: %hs/%ls (unit %d, player %d): %d inside, cap %.2f, ROF %d -> %d ms",
             ProtoName(proto), ActionName(Field<std::int32_t>(action, 0x04)), Field<std::int32_t>(unit, 0x10),
             Field<std::int32_t>(Field<const char*>(unit, 0x44), 0), inside, static_cast<double>(cap), rof, interval);
  }
  return interval;
}

}  // namespace

namespace uhc {

Outcome ApplyContainedUnitsROF(const Config& config) {
  const Config::Args* args = config.First("containedUnitsROF");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else {
      Log(L"containedUnitsROF: unexpected argument %hs (only \"log\"); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll("containedUnitsROF",
                 {&sites::kRofScaleTag, &sites::kRofNextChild, &sites::kDotProtoActionCall, &sites::kTacticsActionCall,
                  &sites::kXmlAttribute, &sites::kXmlText}) ||
      !OnDatabaseLoad(&ResetForDataLoad) || !AddRofFilter(&ContainedRofScale, "containedUnitsROF")) {
    return Outcome::kFailed;
  }
  // cmp dword ptr [esp+10h],1 / mov eax,[ebp+64h] at 0x5FEE0C (8 B); the hook re-executes them for the stock tag.
  if (!WriteJmp(0x005FEE0C, reinterpret_cast<const void*>(&UhcContainedRofTagHook), 8)) {
    return Outcome::kFailed;
  }
  Log(L"containedUnitsROF: attacks with <ScaleByContainedUnits target=\"ROF\"> fire faster with the units inside "
      L"(multiplayer unverified)");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/containedrof_hooks.asm

```asm
; The tag hook of containedUnitsROF (features/containedrof.cpp), entered through a jmp written over the stock code
; and left through an explicit jmp to a verified continuation (docs/engine-symbols.md, "Garrison scaling"). Its
; ROF reads are the shared hooks of rofreads_hooks.asm.
.686
.model flat, c
option casemap :none

include common.inc

UhcContainedRofTag PROTO STDCALL :DWORD, :DWORD, :DWORD, :DWORD, :DWORD

.data
tagStock        dd 005FEE14h    ; jne 5FE713h: the stock handler's test of the value
tagNext         dd 005FA126h    ; mov eax,[esp+1Ch]: the parser's next child

.code

; Replaces cmp dword ptr [esp+10h],1 / mov eax,[ebp+64h] (8 bytes) at 0x5FEE0C, in the ScaleByContainedUnits
; handler of the action parser FUN_005F98A0, after the stock read of the text into [esp+10h] (0 when it is not a
; number). EDI = the tag's node, EBP = the action; the parser's arguments are at [esp+0C4h] (proto) and
; [esp+0C8h] (action), its return address at [esp+0C0h] (0x5FA213 a protoy <ProtoAction>, 0x5FA623 a tactics
; <action>; the frame of the action tag hook at 0x5FA11E, same depth). EAX and the flags are free at both
; continuations: the stock test sets them, and the next-child code overwrites them.
UhcContainedRofTagHook PROC
    TRACE_ONCE "containedUnitsROF tag (0x5FEE0C)"
    mov eax, dword ptr [esp+0C0h]
    cmp eax, 005FA213h
    je dispatch
    cmp eax, 005FA623h
    jne stock
dispatch:
    pushad
    push eax                            ; return address
    push dword ptr [esp+24h+10h]        ; the stock value
    push ebp                            ; action (the handler's own, also [esp+0C8h])
    push dword ptr [esp+2Ch+0C4h]       ; proto
    push edi                            ; the tag's node
    call UhcContainedRofTag
    mov dword ptr [esp+1Ch], eax        ; popad's EAX
    popad
    test eax, eax
    jne handled
stock:
    cmp dword ptr [esp+10h], 1          ; stolen 0x5FEE0C
    mov eax, dword ptr [ebp+64h]        ; stolen 0x5FEE11
    jmp tagStock
handled:
    jmp tagNext
UhcContainedRofTagHook ENDP

END
```

## numberOfShots

Contract: [numberOfShots](../porting-to-another-dll.md#numberofshots).

Besides the core helpers, it needs: [`actiontags.h`](helpers.md#action-tags), [`rofreads.h`](helpers.md#rof-reads), [`unitinfo.h`](helpers.md#unit-info-for-the-panels), [`unittypes.h`](helpers.md#extra-abstract-unit-types).

Sites: `ShotsAnimVariant` `0x471D24` (11 B), `ShotsLaunchCall` `0x48F838` (93 B), `ShotsReloadAnim` `0x4976CB` (9 B), `ShotsLaunch` `0x499422` (29 B), `ShotsLaunchRet` `0x4999DA` (9 B).

### src/launchhook.h

```cpp
// Shared launch hook at 0x48F88D (the attack step's call of FUN_00499422, thiscall(unitAction, unit, target, a3, a4,
// override), ret 14h): shared by numberOfShots ("projectiles") and multiLaunchpoint. One jmp at 0x48F88D, whichever of
// those keys are on (hooks/launchhook_hooks.asm).
#pragma once

#include <cstdint>

namespace uhc {

using LaunchObserver = void(__stdcall*)(char* unitAction, char* unit, char* target, std::uint32_t arg3,
                                        std::uint32_t arg4, std::uint32_t arg5);
using LaunchProjectileCountFn = std::int32_t(__stdcall*)(const char* unitAction);

// Installs the jmp at 0x48F88D the first time (after checking stock bytes).
bool InstallLaunchHook(const char* feature);

// Pre-launch observers run before the stock launch(es); post-launch observers run after them.
bool AddPreLaunchObserver(LaunchObserver observer, const char* feature);
bool AddPostLaunchObserver(LaunchObserver observer, const char* feature);

// Registers the provider that decides how many projectiles each shot launches (numberOfShots "projectiles").
void SetLaunchProjectileCountProvider(LaunchProjectileCountFn provider);

// Updates a feature's gate bit (each key passes a unique address, e.g. its observer or provider): while all gates are
// false, the hook skips straight to stock FUN_00499422.
void SetLaunchHookGate(const void* tag, bool on);

// Returns how many projectiles a shot of unitAction should launch (at least 1).
std::int32_t LaunchProjectilesFor(const char* unitAction);

// Calls stock FUN_00499422 directly with the given arguments.
void CallStockLaunch(char* unitAction, char* unit, char* target, std::uint32_t arg3, std::uint32_t arg4,
                     std::uint32_t arg5);

}  // namespace uhc
```

### src/launchhook.cpp

```cpp
#include "launchhook.h"

#include <cstddef>
#include <cstdint>

#include "generated/sites.h"
#include "log.h"
#include "patch.h"

extern "C" {
void UhcLaunchHook();  // hooks/launchhook_hooks.asm
// Above 0 while at least one gate is on; otherwise the hook goes straight to stock FUN_00499422.
std::int32_t g_uhcLaunchHookActive = 0;
}

namespace {

constexpr std::size_t kMaxObservers = 4;
constexpr std::size_t kMaxGates = 4;

using StockLaunchFn = void(__thiscall*)(char* unitAction, char* unit, char* target, std::uint32_t arg3,
                                        std::uint32_t arg4, std::uint32_t arg5);
const auto kStockLaunch = reinterpret_cast<StockLaunchFn>(0x00499422);

struct Gate {
  const void* tag = nullptr;
  bool on = false;
};

uhc::LaunchObserver g_pre[kMaxObservers] = {};
std::size_t g_preCount = 0;
uhc::LaunchObserver g_post[kMaxObservers] = {};
std::size_t g_postCount = 0;
uhc::LaunchProjectileCountFn g_projProvider = nullptr;
Gate g_gates[kMaxGates] = {};
std::size_t g_gateCount = 0;
bool g_installed = false;

}  // namespace

extern "C" void __stdcall UhcDispatchLaunch(char* unitAction, char* unit, char* target, std::uint32_t arg3,
                                            std::uint32_t arg4, std::uint32_t arg5) {
  for (std::size_t i = 0; i < g_preCount; ++i) {
    g_pre[i](unitAction, unit, target, arg3, arg4, arg5);
  }
  const std::int32_t count = uhc::LaunchProjectilesFor(unitAction);
  for (std::int32_t i = 0; i < count; ++i) {
    kStockLaunch(unitAction, unit, target, arg3, arg4, arg5);
  }
  for (std::size_t i = 0; i < g_postCount; ++i) {
    g_post[i](unitAction, unit, target, arg3, arg4, arg5);
  }
}

namespace uhc {

bool InstallLaunchHook(const char* feature) {
  if (g_installed) {
    return true;
  }
  if (!VerifyAll(feature, {&sites::kShotsLaunchCall, &sites::kShotsLaunch, &sites::kShotsLaunchRet})) {
    return false;
  }
  if (!WriteJmp(0x0048F88D, reinterpret_cast<const void*>(&UhcLaunchHook), 5)) {
    return false;
  }
  g_installed = true;
  return true;
}

bool AddPreLaunchObserver(LaunchObserver observer, const char* feature) {
  if (g_preCount >= kMaxObservers) {
    Log(L"%hs: more than %u pre-launch observers", feature, static_cast<unsigned>(kMaxObservers));
    return false;
  }
  if (!InstallLaunchHook(feature)) {
    return false;
  }
  g_pre[g_preCount++] = observer;
  return true;
}

bool AddPostLaunchObserver(LaunchObserver observer, const char* feature) {
  if (g_postCount >= kMaxObservers) {
    Log(L"%hs: more than %u post-launch observers", feature, static_cast<unsigned>(kMaxObservers));
    return false;
  }
  if (!InstallLaunchHook(feature)) {
    return false;
  }
  g_post[g_postCount++] = observer;
  return true;
}

void SetLaunchProjectileCountProvider(LaunchProjectileCountFn provider) { g_projProvider = provider; }

void SetLaunchHookGate(const void* tag, bool on) {
  bool found = false;
  for (std::size_t i = 0; i < g_gateCount; ++i) {
    if (g_gates[i].tag == tag) {
      g_gates[i].on = on;
      found = true;
      break;
    }
  }
  if (!found && g_gateCount < kMaxGates) {
    g_gates[g_gateCount++] = Gate{tag, on};
  }
  std::int32_t open = 0;
  for (std::size_t i = 0; i < g_gateCount; ++i) {
    open += g_gates[i].on ? 1 : 0;
  }
  g_uhcLaunchHookActive = open;
}

std::int32_t LaunchProjectilesFor(const char* unitAction) {
  if (g_projProvider == nullptr || unitAction == nullptr) {
    return 1;
  }
  const std::int32_t count = g_projProvider(unitAction);
  return count > 1 ? count : 1;
}

void CallStockLaunch(char* unitAction, char* unit, char* target, std::uint32_t arg3, std::uint32_t arg4,
                     std::uint32_t arg5) {
  kStockLaunch(unitAction, unit, target, arg3, arg4, arg5);
}

}  // namespace uhc
```

### src/hooks/launchhook_hooks.asm

```asm
; Shared launch hook at 0x48F88D (launchhook.cpp): replaces call 499422h (5 bytes) in the attack step.
; Entered through a jmp written over the stock call and left through an explicit jmp to 0x48F892.
.686
.model flat, c
option casemap :none

include common.inc

UhcDispatchLaunch PROTO STDCALL :DWORD, :DWORD, :DWORD, :DWORD, :DWORD, :DWORD

EXTERNDEF g_uhcLaunchHookActive:DWORD

.data
stockLaunch     dd 00499422h    ; thiscall(unitAction, unit, target, [[frame+2CCh]+28h], byte, [ua+6Ch]), ret 14h
launchNext      dd 0048F892h    ; mov eax,[ebp+6Ch]: after the launch, ranged and melee join

.code

; Replaces call 499422h (5 bytes) at 0x48F88D: ECX = EBP = unitAction, [esp..esp+10h] = the 5 stock arguments.
; When g_uhcLaunchHookActive == 0, runs the stock call directly. Otherwise pushes EBP as the 1st arg of
; UhcDispatchLaunch (ret 18h cleans EBP plus the 5 stock arguments, leaving ESP identical to stock call 499422h).
UhcLaunchHook PROC
    TRACE_ONCE "shared attack launch (0x48F88D)"
    cmp g_uhcLaunchHookActive, 0
    je stock
    push ebp
    call UhcDispatchLaunch              ; stdcall(ua, unit, target, arg3, arg4, arg5), ret 18h
    jmp launchNext
stock:
    mov ecx, ebp
    call stockLaunch                    ; ret 14h
    jmp launchNext
UhcLaunchHook ENDP

END
```

### src/features/shots.cpp

```cpp
// numberOfShots [projectiles] [log]: an attack fires a burst of <NumberOfShots> shots, <ShotInterval> seconds
// apart, before its reload (its ROF); with "projectiles", each shot launches <NumberProjectiles> projectiles.
//
// Stock: an attack (vtable 0xB96278: HandAttack, RangedAttack and the other types of the class) fires one shot per
// cycle. A cycle begins at 0x4A1185 ([unitAction+78h] = now, the animation's rate [unit+0B0h] from the ROF), the
// shot is the launch 0x499422 (or 0x4DCFE2 without a projectile), [unitAction+68h] counts the shots, and the wait
// after it is the ROF minus the time since the cycle began (0x48F8B5..0x48F8E9). <NumberProjectiles>, which
// some mods' tactics carry from Age of Mythology, is not a tag of this exe: no string, no handler.
//
// The burst: the shared ROF reads (rofreads.h) see the shot count. A cycle whose shot is not the burst's last
// (count mod N < N - 1) begins with the interval in place of the ROF, so its animation plays at that pace; after a
// shot that does not end the burst (count mod N != 0) the wait is the interval. The last shot plays the stock
// animation and waits the ROF: N - 1 quick shots, then a normal one and its reload. The count belongs to the unit
// action, which a new target replaces, so a new target starts a new burst.
//
// Between the burst's shots (<BurstPose>, per action): an attack with a <reloadanim> plays its attack animation, then the
// reload animation (started by FUN_004976CB once the attack animation has played), the two together paced to last the
// cycle (0x4A11C2..0x4A120A adds the reload's length), and the next cycle begins when that animation ends.
// - "hold" (the default): at a quick shot (the after-shot ROF read, the attack animation's Attack tag) the rest of the
//   attack animation is slowed so that it ends kHoldLeadMs before the cycle's wait; then the reload hook
//   (hooks/shots_hooks.asm, 0x4976CB) runs that function on the attack animation itself, which is still shown, so it
//   is not restarted and only paced over the lead, and marks [ua+70h] as no longer shown, as after a stock reload start.
//   The unit keeps the attack animation's last pose, its aim, until its next shot.
// - "idle": the reload hook runs the function on the action's idle animation instead (2026-11-21).
// - "reload": the stock reload, squeezed into the interval.
// The shot times stay the stock ones within a few ms: the animations still end where the waits do. Only the burst's last
// shot reloads, and an attack without a reload animation is left alone (the stock idle state between its shots).
//
// The projectiles: a jmp over the launch call at 0x48F88D (hooks/shots_hooks.asm) calls the launch N times with
// the same four arguments; each projectile rolls its own accuracy and spread and deals the action's damage.
//
// minUIStats shows what combat does in an attack row (unitinfo.h, Shots): the shots while this key is on, the
// projectiles while it is on with "projectiles", nothing without it. Its data view (projectiles="data" on its
// <bigPanelRows>, for modders) registers the reader even when this key is off and shows the tags as written; the
// tags read that way change nothing in combat (no ROF filter gate, no launch hook).
#include <windows.h>

#include <cmath>
#include <compare>
#include <cstdint>
#include <cwchar>
#include <map>
#include <string>

#include "../actiontags.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../launchhook.h"
#include "../log.h"
#include "../patch.h"
#include "../rofreads.h"
#include "../unitinfo.h"
#include "../unittypes.h"

extern "C" {
void UhcShotsReloadHook();
std::int32_t __stdcall UhcShotsProjectiles(const char* unitAction);
// Above 0 while some action has a burst: the reload hook asks UhcShotsSkipReload only then.
std::int32_t g_uhcShotsBurst = 0;
}

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +140h database
constexpr std::int32_t kMaxShots = 50;
constexpr std::int32_t kMaxProjectiles = 32;
constexpr double kMaxInterval = 60.0;          // seconds
constexpr std::int32_t kDefaultIntervalMs = 250;
constexpr unsigned kMaxTagLines = 200;
constexpr unsigned kMaxInvalidLines = 50;
constexpr unsigned kMaxShotLines = 60;

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

const char* Database() {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  return game == nullptr ? nullptr : Field<const char*>(game, 0x140);
}

// ProtoAction names: [database+1FD8h] holds one UTF-16 string per name index, [+1FDCh] the count.
const wchar_t* ActionName(std::int32_t index) {
  const char* database = Database();
  if (database == nullptr || index < 0 || index >= Field<std::int32_t>(database, 0x1FDC)) {
    return L"?";
  }
  const wchar_t* name = Field<const wchar_t* const*>(database, 0x1FD8)[index];
  return name != nullptr ? name : L"?";
}

const char* ProtoName(const char* proto) {
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name != nullptr ? name : "?";
}

// Every player's copy of a proto and of its actions keeps the proto ID [proto+4] and the action's name index
// [action+4], so the key finds the entry from the copy a unit attacks with.
struct ActionKey {
  std::int32_t proto;
  std::int32_t name;
  auto operator<=>(const ActionKey&) const = default;
};

// What the unit shows between two shots of a burst (<BurstPose>); the values are what the reload hook expects.
enum class Pose : std::int32_t { kReload = 0, kIdle = 1, kHold = 2 };

struct Entry {
  std::int32_t shots = 1;
  std::int32_t intervalMs = kDefaultIntervalMs;
  std::int32_t projectiles = 1;
  Pose pose = Pose::kHold;
  unsigned shotLines = 0;  // "log": shots logged for this action
};

// Filled while the data loads (a later tag of the same action wins) and read on the game thread at each attack.
std::map<ActionKey, Entry> g_entries;
bool g_projectiles = false;  // "projectiles": <NumberProjectiles> fires that many projectiles a shot
bool g_combat = false;       // numberOfShots is applied: the bursts (and with "projectiles" the projectiles) fire
bool g_reading = false;      // the tag reader is registered (numberOfShots, or minUIStats for its attack rows)
bool g_log = false;
unsigned g_tagLines = 0;
unsigned g_invalidLines = 0;
unsigned g_shotLines = 0;
unsigned g_reloadLines = 0;
constexpr unsigned kMaxReloadLines = 6;
unsigned g_holdLines = 0;  // "log": the first hold lines

std::int32_t __stdcall ShotsRof(const char* unitAction, std::int32_t rof, uhc::RofRead read);

// The gates: the ROF filter while some action has a burst, the launch hook while some action has projectiles; both
// only when numberOfShots is applied (the tags read for minUIStats alone change nothing in combat).
void SyncGates() {
  if (!g_combat) {
    return;
  }
  bool burst = false;
  bool projectiles = false;
  for (const auto& [key, entry] : g_entries) {
    burst = burst || entry.shots > 1;
    projectiles = projectiles || entry.projectiles > 1;
  }
  uhc::SetRofGate(&ShotsRof, burst);
  g_uhcShotsBurst = burst ? 1 : 0;
  uhc::SetLaunchHookGate(&UhcShotsProjectiles, g_projectiles && projectiles);
}

void ResetForDataLoad(char*) {
  g_entries.clear();
  SyncGates();
  g_tagLines = 0;
  g_invalidLines = 0;
  g_shotLines = 0;
  g_reloadLines = 0;
  g_holdLines = 0;
}

const Entry* Find(const char* unitAction, const char** unitOut) {
  const char* action = Field<const char*>(unitAction, 0x04);
  const char* unit = Field<const char*>(unitAction, 0x10);
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  if (action == nullptr || proto == nullptr) {
    return nullptr;
  }
  const auto found = g_entries.find(ActionKey{Field<std::int32_t>(proto, 0x04), Field<std::int32_t>(action, 0x04)});
  if (found == g_entries.end()) {
    return nullptr;
  }
  if (unitOut != nullptr) {
    *unitOut = unit;
  }
  return &found->second;
}

using AnimLengthFn = float(__thiscall*)(const char* unit);  // 0x4939BD: the length of the unit's current animation, s
const auto kAnimLength = reinterpret_cast<AnimLengthFn>(0x004939BD);
constexpr std::int32_t kHoldLeadMs = 30;  // the attack's tail ends this long before the wait
constexpr std::int32_t kMinLeadMs = 10;   // the reload start's animation ends at least this soon

// "hold", at a quick shot (the attack animation's Attack tag): the rest of the attack animation is slowed so that it
// ends kHoldLeadMs before the cycle's wait does, instead of ending early in the cycle and leaving the unit to the
// reload slot's animation for the rest of it. The unit keeps the attack animation's tail, its firing pose.
void StretchTail(const char* unitAction, const char* unit, std::int32_t intervalMs) {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  const char* world = game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
  const char* visual = unit == nullptr ? nullptr : Field<const char*>(unit, 0x60);
  const char* playing = visual == nullptr ? nullptr : Field<const char*>(visual, 0x00);
  // Only an attack with a reload animation ([ua+84h], whose start the reload hook handles), while the unit shows its
  // attack animation ([[unit+60h]]+14h, as 0x482771 reads it, against [ua+7Ch]).
  if (world == nullptr || playing == nullptr || Field<std::int32_t>(unitAction, 0x84) < 0 ||
      Field<std::int32_t>(playing, 0x14) != Field<std::int32_t>(unitAction, 0x7C)) {
    return;
  }
  const std::int32_t now = Field<std::int32_t>(world, 0x108);
  const std::int32_t elapsed = now - Field<std::int32_t>(unitAction, 0x78);
  const float rate = Field<float>(unit, 0xB0);
  const float lengthMs = kAnimLength(unit) * 1000.0f;
  const float left = lengthMs - static_cast<float>(elapsed) * rate;
  const std::int32_t target = intervalMs - kHoldLeadMs - elapsed;
  if (!(rate > 0.0f) || !(left > 0.0f) || target <= 0) {
    return;
  }
  const float slow = left / static_cast<float>(target);
  if (slow < rate) {
    *reinterpret_cast<float*>(const_cast<char*>(unit) + 0xB0) = slow;
  }
  if (g_log && g_holdLines < 12) {
    ++g_holdLines;
    uhc::Log(L"numberOfShots: hold, unit %d at %d ms: %d ms into the cycle, animation %.0f ms at rate %.3f, %.0f ms "
             L"left -> rate %.3f over %d ms",
             Field<std::int32_t>(unit, 0x10), now, elapsed, lengthMs, rate, left, slow, target);
  }
}

// From the shared ROF reads: the attack-start and after-shot reads of an action with a burst.
std::int32_t __stdcall ShotsRof(const char* unitAction, std::int32_t rof, uhc::RofRead read) {
  if (read != uhc::RofRead::kAttackStart && read != uhc::RofRead::kAfterShot) {
    return rof;
  }
  const char* unit = nullptr;
  const Entry* entry = Find(unitAction, &unit);
  if (entry == nullptr || entry->shots <= 1) {
    return rof;
  }
  const std::int32_t count = Field<std::int32_t>(unitAction, 0x68);
  const std::int32_t inBurst = count < 0 ? 0 : count % entry->shots;
  const bool quick = read == uhc::RofRead::kAttackStart ? inBurst < entry->shots - 1 : inBurst != 0;
  const std::int32_t result = quick ? entry->intervalMs : rof;
  if (quick && read == uhc::RofRead::kAfterShot && entry->pose == Pose::kHold) {
    StretchTail(unitAction, unit, result);
  }
  if (g_log && read == uhc::RofRead::kAfterShot && g_shotLines < kMaxShotLines &&
      entry->shotLines < 4u * static_cast<unsigned>(entry->shots)) {
    ++g_shotLines;
    const_cast<Entry*>(entry)->shotLines += 1;
    const char* action = Field<const char*>(unitAction, 0x04);
    const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
    const char* world = game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
    uhc::Log(L"numberOfShots: %u ms, unit %d (%hs/%ls) shot %d of its burst of %d (shots so far %d): wait %d ms%ls",
             world == nullptr ? 0u : Field<std::uint32_t>(world, 0x108), Field<std::int32_t>(unit, 0x10),
             ProtoName(Field<const char*>(unit, 0x5C)), ActionName(Field<std::int32_t>(action, 0x04)),
             inBurst == 0 ? entry->shots : inBurst, entry->shots, count, result,
             quick ? L" (the interval)" : L" (the ROF: reload)");
  }
  return result;
}

bool ParseInt(const wchar_t* text, std::int32_t low, std::int32_t high, std::int32_t* out) {
  if (text == nullptr) {
    return false;
  }
  wchar_t* end = nullptr;
  const long value = std::wcstol(text, &end, 10);
  while (end != nullptr && (*end == L' ' || *end == L'\t' || *end == L'\r' || *end == L'\n')) {
    ++end;
  }
  if (end == text || end == nullptr || *end != L'\0' || value < low || value > high) {
    return false;
  }
  *out = static_cast<std::int32_t>(value);
  return true;
}

bool ParseSeconds(const wchar_t* text, std::int32_t* outMs) {
  if (text == nullptr) {
    return false;
  }
  wchar_t* end = nullptr;
  const double value = std::wcstod(text, &end);
  while (end != nullptr && (*end == L' ' || *end == L'\t' || *end == L'\r' || *end == L'\n')) {
    ++end;
  }
  if (end == text || end == nullptr || *end != L'\0' || !(value > 0.0) || value > kMaxInterval) {
    return false;
  }
  const auto ms = static_cast<std::int32_t>(std::floor(value * 1000.0 + 0.5));
  *outMs = ms < 1 ? 1 : ms;
  return true;
}

bool ParsePose(const wchar_t* text, std::int32_t* out) {
  if (text == nullptr) {
    return false;
  }
  while (*text == L' ' || *text == L'\t' || *text == L'\r' || *text == L'\n') {
    ++text;
  }
  std::wstring word(text);
  while (!word.empty() && (word.back() == L' ' || word.back() == L'\t' || word.back() == L'\r' || word.back() == L'\n')) {
    word.pop_back();
  }
  if (_wcsicmp(word.c_str(), L"hold") == 0) {
    *out = static_cast<std::int32_t>(Pose::kHold);
  } else if (_wcsicmp(word.c_str(), L"idle") == 0) {
    *out = static_cast<std::int32_t>(Pose::kIdle);
  } else if (_wcsicmp(word.c_str(), L"reload") == 0) {
    *out = static_cast<std::int32_t>(Pose::kReload);
  } else {
    return false;
  }
  return true;
}

void ActionTagRead(const uhc::ActionTag& tag) {
  enum class Kind { kShots, kInterval, kProjectiles, kPose } kind;
  if (_wcsicmp(tag.name, L"NumberOfShots") == 0) {
    kind = Kind::kShots;
  } else if (_wcsicmp(tag.name, L"BurstPose") == 0) {
    kind = Kind::kPose;
  } else if (_wcsicmp(tag.name, L"ShotInterval") == 0) {
    kind = Kind::kInterval;
  } else if (_wcsicmp(tag.name, L"NumberProjectiles") == 0 || _wcsicmp(tag.name, L"NumberOfProjectiles") == 0) {
    kind = Kind::kProjectiles;
  } else {
    return;
  }
  const wchar_t* source = tag.source == uhc::ActionSource::kTactics ? L"tactics" : L"protoy";
  const wchar_t* text = tag.text == nullptr ? L"" : tag.text;
  const ActionKey key{Field<std::int32_t>(tag.proto, 0x04), Field<std::int32_t>(tag.action, 0x04)};
  if (key.name < 0) {
    if (g_invalidLines < kMaxInvalidLines) {
      ++g_invalidLines;
      uhc::Log(L"numberOfShots: %hs (%ls): <%ls> before the action's <name>; ignored (put <name> first)",
               ProtoName(tag.proto), source, tag.name);
    }
    return;
  }
  std::int32_t value = 0;
  bool valid = false;
  switch (kind) {
    case Kind::kShots:
      valid = ParseInt(text, 1, kMaxShots, &value);
      break;
    case Kind::kInterval:
      valid = ParseSeconds(text, &value);
      break;
    case Kind::kProjectiles:
      valid = ParseInt(text, 1, kMaxProjectiles, &value);
      break;
    case Kind::kPose:
      valid = ParsePose(text, &value);
      break;
  }
  if (!valid) {
    if (g_invalidLines < kMaxInvalidLines) {
      ++g_invalidLines;
      uhc::Log(L"numberOfShots: %hs/%ls (%ls): <%ls>%ls</%ls> is not %ls; ignored", ProtoName(tag.proto),
               ActionName(key.name), source, tag.name, text, tag.name,
               kind == Kind::kInterval      ? L"a number of seconds above 0 and at most 60"
               : kind == Kind::kShots       ? L"a whole number from 1 to 50"
               : kind == Kind::kPose        ? L"hold, idle or reload"
                                            : L"a whole number from 1 to 32");
    }
    return;
  }
  Entry& entry = g_entries[key];
  switch (kind) {
    case Kind::kShots:
      entry.shots = value;
      break;
    case Kind::kInterval:
      entry.intervalMs = value;
      break;
    case Kind::kProjectiles:
      entry.projectiles = value;
      break;
    case Kind::kPose:
      entry.pose = static_cast<Pose>(value);
      break;
  }
  SyncGates();
  if (g_log && g_tagLines < kMaxTagLines) {
    ++g_tagLines;
    uhc::Log(L"numberOfShots: %hs/%ls (%ls): %ls %ls", ProtoName(tag.proto), ActionName(key.name), source, tag.name,
             text);
  }
}

// The tag reader, registered once for numberOfShots and minUIStats alike.
bool EnsureReader() {
  if (g_reading) {
    return true;
  }
  if (!uhc::OnDatabaseLoad(&ResetForDataLoad) || !uhc::AddActionTagHandler(&ActionTagRead)) {
    return false;
  }
  g_reading = true;
  return true;
}

}  // namespace

extern "C" {

// From the reload hook (0x4976CB), while some action has a burst: after a shot that does not end its burst (the same
// test as the after-shot ROF read), the action's <BurstPose> (2 hold: the attack animation stays, 1 idle: the idle
// animation, 0 reload: the stock reload); 0 after any other shot.
std::int32_t __stdcall UhcShotsBurstPose(const char* unitAction) {
  const char* unit = nullptr;
  const Entry* entry = unitAction == nullptr ? nullptr : Find(unitAction, &unit);
  if (entry == nullptr || entry->shots <= 1) {
    return 0;
  }
  const std::int32_t count = Field<std::int32_t>(unitAction, 0x68);
  if ((count < 0 ? 0 : count % entry->shots) == 0) {
    return 0;
  }
  if (g_log && g_reloadLines < kMaxReloadLines) {
    ++g_reloadLines;  // its own budget, so the shots' lines still show whole bursts
    uhc::Log(L"numberOfShots: unit %d (%hs) shot %d of its burst of %d: %ls",
             Field<std::int32_t>(unit, 0x10), ProtoName(Field<const char*>(unit, 0x5C)), count % entry->shots, entry->shots,
             entry->pose == Pose::kHold   ? L"holds its firing pose, no reload"
             : entry->pose == Pose::kIdle ? L"the idle animation, no reload"
                                          : L"the reload animation (BurstPose reload)");
  }
  return static_cast<std::int32_t>(entry->pose);
}

// From the reload hook with "hold", after the stock reload start ran in the lead the attack's tail left it: when the
// unit reached that point late (the lead gone or nearly), the stock start paces the reload animation over a wait of 0
// (rate 1, the whole animation) or a negative one (read unsigned: it never ends), and the next cycle waits for it.
// Then the rate that ends it within kMinLeadMs.
void __stdcall UhcShotsHoldLead(const char* unitAction) {
  const char* unit = unitAction == nullptr ? nullptr : Field<const char*>(unitAction, 0x10);
  const char* timer = unit == nullptr ? nullptr : Field<const char*>(unit, 0x58);
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  const char* world = game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
  if (timer == nullptr || world == nullptr || Field<const char*>(unit, 0x60) == nullptr) {
    return;
  }
  const std::int32_t left = Field<std::int32_t>(timer, 0xB8) + Field<std::int32_t>(timer, 0xBC) -
                            Field<std::int32_t>(world, 0x108);
  if (left >= kMinLeadMs) {
    return;
  }
  const float lengthMs = kAnimLength(unit) * 1000.0f;
  if (lengthMs > 0.0f) {
    *reinterpret_cast<float*>(const_cast<char*>(unit) + 0xB0) = lengthMs / static_cast<float>(kMinLeadMs);
  }
  if (g_log && g_holdLines < 24) {
    ++g_holdLines;
    uhc::Log(L"numberOfShots: hold, unit %d: the reload start came %d ms before the wait's end; its animation ends "
             L"within %d ms", Field<std::int32_t>(unit, 0x10), left, kMinLeadMs);
  }
}

// From the launch hook (0x48F88D), while some action has projectiles: how many times to call the launch for this
// shot (at least 1).
std::int32_t __stdcall UhcShotsProjectiles(const char* unitAction) {
  if (unitAction == nullptr) {
    return 1;
  }
  const char* unit = nullptr;
  const Entry* entry = Find(unitAction, &unit);
  if (!g_projectiles || entry == nullptr || entry->projectiles <= 1) {
    return 1;
  }
  if (g_log && g_shotLines < kMaxShotLines && entry->shotLines < 8) {
    ++g_shotLines;
    const_cast<Entry*>(entry)->shotLines += 1;
    const char* action = Field<const char*>(unitAction, 0x04);
    uhc::Log(L"numberOfShots: unit %d (%hs/%ls) launches %d projectiles for one shot", Field<std::int32_t>(unit, 0x10),
             ProtoName(Field<const char*>(unit, 0x5C)), ActionName(Field<std::int32_t>(action, 0x04)),
             entry->projectiles);
  }
  return entry->projectiles;
}

}  // extern "C"

namespace uhc {

namespace unitinfo {

bool RequestShotTags() { return EnsureReader(); }

bool Shots(const char* proto, const char* action, int* shots, int* projectiles, bool asData) {
  if (!g_reading || proto == nullptr || action == nullptr || (!asData && !g_combat)) {
    return false;
  }
  const auto found = g_entries.find(ActionKey{Field<std::int32_t>(proto, 0x04), Field<std::int32_t>(action, 0x04)});
  if (found == g_entries.end()) {
    return false;
  }
  *shots = found->second.shots;
  // Without "projectiles" a shot launches one projectile, whatever the tag says.
  *projectiles = asData || g_projectiles ? found->second.projectiles : 1;
  return true;
}

}  // namespace unitinfo

Outcome ApplyNumberOfShots(const Config& config) {
  const Config::Args* args = config.First("numberOfShots");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else if (_stricmp(arg.c_str(), "projectiles") == 0) {
      g_projectiles = true;
    } else {
      Log(L"numberOfShots: unexpected argument %hs (expected: [projectiles] [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll("numberOfShots", {&sites::kShotsReloadAnim, &sites::kShotsAnimVariant}) ||
      !EnsureReader() || !AddRofFilter(&ShotsRof, "numberOfShots")) {
    return Outcome::kFailed;
  }
  // sub esp,8 / push esi / mov esi,ecx (6 B) at the head of the reload animation's start 0x4976CB.
  if (!WriteJmp(sites::kShotsReloadAnim.va, reinterpret_cast<const void*>(&UhcShotsReloadHook), 6)) {
    return Outcome::kFailed;
  }
  // Shared launch hook at 0x48F88D for <NumberProjectiles> projectiles per shot.
  if (g_projectiles) {
    if (!InstallLaunchHook("numberOfShots")) {
      return Outcome::kFailed;
    }
    SetLaunchProjectileCountProvider(&UhcShotsProjectiles);
  }
  g_combat = true;  // before the data loads, which runs after every key is applied
  Log(L"numberOfShots: attacks read <NumberOfShots>, <ShotInterval> (default %.2f s) and <BurstPose> (default hold: "
      L"the firing pose between a burst's shots)%ls%ls (multiplayer unverified)",
      kDefaultIntervalMs / 1000.0,
      g_projectiles ? L", and <NumberProjectiles> projectiles per shot" : L"",
      g_log ? L"; tags and the first shots logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/shots_hooks.asm

```asm
; The reload hook of numberOfShots (features/shots.cpp), at the head of the reload animation's start.
; The launch hook at 0x48F88D is now shared in launchhook_hooks.asm.
.686
.model flat, c
option casemap :none

include common.inc

UhcShotsBurstPose PROTO STDCALL :DWORD
UhcShotsHoldLead PROTO STDCALL :DWORD

EXTERNDEF g_uhcShotsBurst:DWORD            ; above 0 while some action has a burst (the reload hook asks only then)

.data
reloadBody      dd 004976D1h    ; mov eax,[esi+10h]: the body of the reload animation's start
animVariant     dd 00471D24h    ; thiscall(unit, anim ID): the unit's model's index of that animation, below 0 if none

.code

; Replaces sub esp,8 / push esi / mov esi,ecx (6 bytes) at 0x4976CB, the head of FUN_004976CB, thiscall(unitAction):
; once the attack animation of a shot has played it starts the reload animation ([ua+84h], its model index [ua+88h]),
; paced to end with the wait before the next cycle, and returns AL 1 (0 without a reload animation). Called from
; setState(15h)'s case (0x497813) and from the update in state 19h (0x49A3E6); both go on as stock with either result.
; After a shot that does not end its burst, UhcShotsBurstPose gives the pose of the action's <BurstPose>:
;   0 the reload (stock), 1 the action's idle animation ([tactics action+60h], its model index from 0x471D24),
;   2 "hold": the attack animation itself ([ua+7Ch] / [ua+80h]), which the after-shot ROF filter slowed to end just
;     before the wait (shots.cpp, StretchTail). The function finds it still shown (0x497767, 0x6A78D0), so it does not
;     restart it: it sets its owner and paces it over the short lead left. [ua+70h] is then set to -1, so the update in
;     state 19h (0x49A3DB) no longer sees the cycle's animation and goes on as after a stock reload start (it would
;     call the function again at every update otherwise). UhcShotsHoldLead then ends an animation whose lead is gone.
; [ua+84h] and [ua+88h] are swapped for that animation for the call and put back, so the action's states and the cycle
; that follows are the stock ones. An attack without a reload animation ([ua+84h] < 0) keeps the stock path; without the
; idle animation, or when the model lacks it, the reload plays as stock.
UhcShotsReloadHook PROC
    TRACE_ONCE "numberOfShots reload (0x4976CB)"
    cmp g_uhcShotsBurst, 0
    je stockReload
    push ecx
    push ecx
    call UhcShotsBurstPose              ; 0 reload, 1 idle, 2 hold
    pop ecx
    test eax, eax
    je stockReload
    push ebx
    push esi
    push edi
    mov esi, ecx
    cmp dword ptr [esi+84h], 0          ; no reload animation: the stock path (returns 0, the idle state)
    jl giveUp
    cmp eax, 2
    je holdPose
    mov eax, [esi+4]                    ; the tactics action
    test eax, eax
    je giveUp
    mov ebx, [eax+60h]                  ; its idle animation
    test ebx, ebx
    jl giveUp
    mov ecx, [esi+10h]                  ; the unit
    test ecx, ecx
    je giveUp
    push ebx
    call animVariant
    test eax, eax
    jl giveUp
    mov edi, eax
    jmp swapped
holdPose:
    mov ebx, [esi+7Ch]                  ; the attack animation
    mov edi, [esi+80h]                  ; its model index
    test ebx, ebx
    jl giveUp
    test edi, edi
    jl giveUp
    push dword ptr [esi+88h]
    push dword ptr [esi+84h]
    mov [esi+84h], ebx
    mov [esi+88h], edi
    mov ecx, esi
    call reloadStart                    ; the stock reload start, in the short lead the attack's tail left it
    pop dword ptr [esi+84h]
    pop dword ptr [esi+88h]
    mov dword ptr [esi+70h], -1         ; the cycle's animation: no longer the one shown, as after a stock reload start
    push eax                            ; AL its result
    push esi
    call UhcShotsHoldLead               ; a lead already gone: the rate that ends it at once
    pop eax
    pop edi
    pop esi
    pop ebx
    ret
swapped:
    push dword ptr [esi+88h]
    push dword ptr [esi+84h]
    mov [esi+84h], ebx
    mov [esi+88h], edi
    mov ecx, esi
    call reloadStart                    ; the stock function on that animation; AL its result
    pop dword ptr [esi+84h]
    pop dword ptr [esi+88h]
    pop edi
    pop esi
    pop ebx
    ret
giveUp:
    mov ecx, esi
    pop edi
    pop esi
    pop ebx
stockReload:
    sub esp, 8
    push esi
    mov esi, ecx
    jmp reloadBody
UhcShotsReloadHook ENDP

; The stock function, called from the hook: its head re-executed, then its body; it returns to the caller.
reloadStart PROC
    sub esp, 8
    push esi
    mov esi, ecx
    jmp reloadBody
reloadStart ENDP

END
```

## multiLaunchpoint

Contract: [multiLaunchpoint](../porting-to-another-dll.md#multilaunchpoint).

Besides the core helpers, it needs: [`actiontags.h`](helpers.md#action-tags), [`rofreads.h`](helpers.md#rof-reads), [`techsubtypes.h`](helpers.md#tech-subtypes), [`unittypes.h`](helpers.md#extra-abstract-unit-types), [`worldtick.h`](helpers.md#world-tick).

Sites: `BStringFormat` `0x444EFB` (20 B), `BoneLocalPosition` `0x45F22D` (95 B), `MultiLpAttachCount` `0x484304` (10 B), `AttackUnitSeeable` `0x48A9EF` (8 B), `MultiLpFinderReset` `0x492716` (10 B), `MultiLpStartChoice` `0x4995C7` (14 B), `MultiLpFinderRun` `0x49A098` (16 B), `AttackUnitsNear` `0x4A1C55` (8 B), `MultiLpRowFill` `0x4D7E12` (11 B), `MultiLpRowMin` `0x699A29` (18 B).

### src/features/multilaunchpoint.cpp

```cpp
// multiLaunchpoint [log]: an attack action with <MultiLaunchpoint>1</MultiLaunchpoint> (or enabled per player by a Data
// tech effect subtype="MultiLaunchpoint") fires each of the building's launch points independently on a staggered ROF
// schedule, each covering its own cone (halfway to its neighbours, at least minarc degrees, default 60) and picking its
// target inside that cone using the stock auto-attack target priority engine (FUN_0049A098).
//
// Fewer than 2 launch points: stock behaviour.
//
// Hooks:
// - shared launch hook at 0x48F88D (launchhook.h, shared with numberOfShots "projectiles"): intercepts the stock shot,
//   assigns it to the launch point whose cone holds the main target, and maintains the building's staggered schedule;
// - start override at 0x4995C7 (hooks/multilaunchpoint_hooks.asm, right before turretArc's 0x4995D5): puts the chosen
//   launch point's world position at [esp+1Ch..24h] and skips the stock nearest-point loop;
// - shared world tick (worldtick.h): fires each due staggered launch point at ~ROF/N spacing while each launch point
//   respects the building's full effective ROF (including techs and containedUnitsROF).
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <compare>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <map>
#include <set>
#include <string>
#include <unordered_map>

#include "../actiontags.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../launchhook.h"
#include "../log.h"
#include "../patch.h"
#include "../rofreads.h"
#include "../techsubtypes.h"
#include "../unittypes.h"
#include "../worldtick.h"

extern "C" {
void UhcMultiLpStartHook();  // hooks/multilaunchpoint_hooks.asm
void UhcMlpRowFillHook();
void UhcMlpRowMinHook();
std::int32_t g_uhcMultiLpRows = 0;  // the panel row hooks call in only while it is 1
std::int32_t g_uhcMultiLpOverride = 0;
float g_uhcMultiLpStart[3] = {0.0f, 0.0f, 0.0f};
}

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;           // game; +13Ch world, +140h database
constexpr std::uint32_t kLaunchPointTypeAddr = 0x00D6F680;  // ptr to int32 LaunchPoint attach type
constexpr int kMaxLaunchPoints = 16;
constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 2.0f * kPi;
constexpr float kDefaultMinArcDeg = 60.0f;
constexpr float kCenterEpsilonSq = 0.25f;  // 0.5 m: point within this radius of centre covers 360 deg
constexpr float kSearchSlack = 12.0f;
constexpr unsigned kMaxTagLines = 200;
constexpr unsigned kMaxTechLines = 200;
constexpr unsigned kMaxShotLines = 3000;

struct IdList {
  std::int32_t* data;
  std::int32_t count;
  std::int32_t capacity;
};

using AttachCountFn = std::int32_t(__thiscall*)(const char* visual, std::int32_t attachType);
using AttachPosFn = bool(__thiscall*)(const char* unit, std::int32_t attachType, std::int32_t index, float* out3,
                                      std::int32_t world, std::int32_t flag);
using UnitsNearFn = std::int32_t(__thiscall*)(const char* world, const float* point, float radius, char precise,
                                             IdList* out);
using SeeableFn = bool(__thiscall*)(const char* unit, std::int32_t player);
using FinderResetFn = void(__thiscall*)(char* finder);
using FinderRunFn = bool(__thiscall*)(char* finder, IdList* candidates, const char* attacker);
using AliveFn = bool(__thiscall*)(const char* unit);
using InRangeFn = bool(__thiscall*)(const char* unit, const char* target, float range);
using EffectValueFn = void(__cdecl*)(std::uint8_t relativity, float* target, float base, float amount, bool unapply);
using XmlAttributeFn = bool(__thiscall*)(const void* node, const char* name, const void** out);
using XmlTextFn = const char*(__thiscall*)(const void* text);

const auto kAttachCount = reinterpret_cast<AttachCountFn>(0x00484304);
const auto kAttachPos = reinterpret_cast<AttachPosFn>(0x0045F22D);
const auto kUnitsNear = reinterpret_cast<UnitsNearFn>(0x004A1C55);
const auto kIsSeeable = reinterpret_cast<SeeableFn>(0x0048A9EF);
const auto kFinderReset = reinterpret_cast<FinderResetFn>(0x00492716);
const auto kFinderRun = reinterpret_cast<FinderRunFn>(0x0049A098);
const auto kEffectValue = reinterpret_cast<EffectValueFn>(0x007F892A);
const auto kXmlAttribute = reinterpret_cast<XmlAttributeFn>(0x00598F37);
const auto kXmlText = reinterpret_cast<XmlTextFn>(0x00402733);

template <typename T>
T Field(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

template <typename T>
T& FieldMut(void* base, std::uint32_t offset) {
  return *reinterpret_cast<T*>(static_cast<char*>(base) + offset);
}

template <typename Fn>
Fn Virtual(const char* object, std::uint32_t slot) {
  return reinterpret_cast<Fn>(Field<const void* const*>(object, 0)[slot / 4]);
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

std::int32_t Now(const char* world) { return world == nullptr ? 0 : Field<std::int32_t>(world, 0x108); }

const wchar_t* ActionName(std::int32_t index) {
  const char* db = Database();
  if (db == nullptr || index < 0 || index >= Field<std::int32_t>(db, 0x1FDC)) {
    return L"?";
  }
  const wchar_t* name = Field<const wchar_t* const*>(db, 0x1FD8)[index];
  return name != nullptr ? name : L"?";
}

const char* ProtoName(const char* proto) {
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name != nullptr ? name : "?";
}

char* UnitById(const char* world, std::int32_t id) {
  if (world == nullptr || id < 0 || (id & 0x3FFFF) >= Field<std::int32_t>(world, 0x10)) {
    return nullptr;
  }
  char* unit = Field<char* const*>(world, 0x0C)[id & 0x3FFFF];
  return unit != nullptr && Field<std::int32_t>(unit, 0x10) == id ? unit : nullptr;
}

bool Alive(const char* unit) { return Virtual<AliveFn>(unit, 0xA4)(unit); }

bool Inside(const char* unit) {
  const char* manager = Field<const char*>(unit, 0x58);
  const char* current = manager == nullptr ? nullptr : Field<const char*>(manager, 0x24);
  return current != nullptr && Field<std::uint8_t>(current, 0x60) == 0x2B;
}

std::int32_t LaunchPointAttachType() {
  const std::int32_t* ptr = *reinterpret_cast<const std::int32_t* const*>(kLaunchPointTypeAddr);
  return ptr != nullptr ? *ptr : -1;
}

// ----- Tag and tech data ----------------------------------------------------------------------------------------

struct ActionKey {
  std::int32_t proto;
  std::int32_t name;
  auto operator<=>(const ActionKey&) const = default;
};

struct TagEntry {
  std::int32_t enabled = -1;  // -1 absent, 0 off, 1 on
  float minArcDeg = kDefaultMinArcDeg;
};

struct TechEntry {
  ActionKey key;
  float value = 0.0f;
  bool set = false;
};

std::map<ActionKey, TagEntry> g_tags;
std::unordered_map<const char*, TechEntry> g_techs;

struct ActiveBuilding {
  std::int32_t unitId = -1;
  char* unitAction = nullptr;  // the attack unit action of its last shot
  std::int32_t actionNameIdx = -1;
  std::int32_t protoId = -1;
  std::int32_t numPoints = 0;
  std::int32_t mainLp = -1;
  std::int32_t rofMs = 3000;
  std::int32_t lastStockShotMs = 0;
  std::int32_t lastAnyFireMs = 0;
  std::uint32_t savedArg3 = 0;
  std::uint32_t savedArg4 = 0;
  std::uint32_t savedArg5 = 0;
  std::int32_t nextFireMs[kMaxLaunchPoints] = {};
  std::int32_t lastFireMs[kMaxLaunchPoints] = {};
  bool hasFired[kMaxLaunchPoints] = {};
};

// Ordered by unitId for deterministic iteration across machines.
std::map<std::int32_t, ActiveBuilding> g_active;
IdList g_nearIds = {nullptr, 0, 0};
std::int32_t g_lastTickMs = -1;

bool g_log = false;
unsigned g_tagLines = 0;
unsigned g_techLines = 0;
unsigned g_shotLines = 0;
unsigned g_finderLines = 0;
unsigned g_skipLines = 0;
std::set<std::int32_t> g_loggedCones;
std::set<std::int32_t> g_loggedFewPoints;
int g_gateTag = 0;

void SyncGate() {
  bool any = false;
  for (const auto& [k, t] : g_tags) {
    if (t.enabled == 1) {
      any = true;
      break;
    }
  }
  if (!any) {
    for (const auto& [ptr, tech] : g_techs) {
      if (tech.set && tech.value > 0.5f) {
        any = true;
        break;
      }
    }
  }
  uhc::SetLaunchHookGate(&g_gateTag, any);
}

void ResetForDataLoad(char*) {
  g_tags.clear();
  g_techs.clear();
  g_active.clear();
  g_loggedCones.clear();
  g_loggedFewPoints.clear();
  g_lastTickMs = -1;
  g_tagLines = 0;
  g_techLines = 0;
  g_shotLines = 0;
  g_uhcMultiLpOverride = 0;
  SyncGate();
}

TagEntry TagOf(const ActionKey& key) {
  const auto it = g_tags.find(key);
  return it == g_tags.end() ? TagEntry{} : it->second;
}

bool IsEnabled(const char* unit, const char* tacticsAction, float* minArcOut) {
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  if (proto == nullptr || tacticsAction == nullptr) {
    return false;
  }
  const ActionKey key{Field<std::int32_t>(proto, 0x04), Field<std::int32_t>(tacticsAction, 0x04)};
  const TagEntry tag = TagOf(key);
  bool on = tag.enabled == 1;
  if (!g_techs.empty()) {
    const auto it = g_techs.find(tacticsAction);
    if (it != g_techs.end() && it->second.key == key && it->second.set) {
      on = it->second.value > 0.5f;
    }
  }
  if (minArcOut != nullptr) {
    *minArcOut = tag.minArcDeg;
  }
  return on;
}

bool IsBlank(const wchar_t* text) {
  if (text == nullptr) {
    return true;
  }
  while (*text != L'\0') {
    if (!std::iswspace(*text)) {
      return false;
    }
    ++text;
  }
  return true;
}

bool ParseMinArc(const char* node, float* outDeg) {
  if (node == nullptr) {
    return false;
  }
  for (const char* attr : {"minarc", "MinArc", "MINARC", "minArc"}) {
    const void* text = nullptr;
    if (kXmlAttribute(node, attr, &text) && text != nullptr) {
      const char* s = kXmlText(text);
      if (s == nullptr) {
        return false;
      }
      char* end = nullptr;
      const double v = std::strtod(s, &end);
      while (end != nullptr && (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n')) {
        ++end;
      }
      if (end == s || end == nullptr || *end != '\0' || !(v >= 1.0) || !(v <= 360.0)) {
        return false;
      }
      *outDeg = static_cast<float>(v);
      return true;
    }
  }
  return false;
}

void OnActionTag(const uhc::ActionTag& tag) {
  if (_wcsicmp(tag.name, L"MultiLaunchpoint") != 0) {
    return;
  }
  const ActionKey key{Field<std::int32_t>(tag.proto, 0x04), Field<std::int32_t>(tag.action, 0x04)};
  if (key.name < 0) {
    uhc::Log(L"multiLaunchpoint: %hs: <MultiLaunchpoint> before the action's <name>; ignored", ProtoName(tag.proto));
    return;
  }
  const wchar_t* text = tag.text == nullptr ? L"" : tag.text;
  std::int32_t enabled = -1;
  if (IsBlank(text) || _wcsicmp(text, L"1") == 0 || _wcsicmp(text, L"true") == 0) {
    enabled = 1;
  } else if (_wcsicmp(text, L"0") == 0 || _wcsicmp(text, L"false") == 0) {
    enabled = 0;
  } else {
    uhc::Log(L"multiLaunchpoint: %hs/%ls: <MultiLaunchpoint>%ls</MultiLaunchpoint> needs 1, 0 or empty; ignored",
             ProtoName(tag.proto), ActionName(key.name), text);
    return;
  }
  TagEntry& entry = g_tags[key];
  entry.enabled = enabled;
  float minArc = kDefaultMinArcDeg;
  if (ParseMinArc(tag.node, &minArc)) {
    entry.minArcDeg = minArc;
  }
  SyncGate();
  if (g_log && g_tagLines < kMaxTagLines) {
    ++g_tagLines;
    uhc::Log(L"multiLaunchpoint: %hs/%ls (%ls): enabled=%d minarc=%.1f", ProtoName(tag.proto), ActionName(key.name),
             tag.source == uhc::ActionSource::kTactics ? L"tactics" : L"protoy", entry.enabled,
             static_cast<double>(entry.minArcDeg));
  }
}

void OnTechSubtype(char* action, const char* baseAction, const char* proto, float amount, std::uint8_t relativity,
                   bool unapply) {
  const ActionKey key{Field<std::int32_t>(proto, 0x04), Field<std::int32_t>(action, 0x04)};
  auto inserted = g_techs.emplace(action, TechEntry{key, 0.0f, false});
  if (!(inserted.first->second.key == key)) {
    inserted.first->second = TechEntry{key, 0.0f, false};
  }
  TechEntry& tech = inserted.first->second;
  const TagEntry tag = TagOf(key);
  if (!tech.set) {
    tech.value = tag.enabled == 1 ? 1.0f : 0.0f;
  }
  const TagEntry baseTag =
      baseAction == nullptr ? TagEntry{} : TagOf(ActionKey{Field<std::int32_t>(proto, 0x04), Field<std::int32_t>(baseAction, 0x04)});
  const float before = tech.value;
  kEffectValue(relativity, &tech.value, baseTag.enabled == 1 ? 1.0f : 0.0f, amount, unapply);
  tech.set = true;
  SyncGate();
  if (g_log && g_techLines < kMaxTechLines) {
    ++g_techLines;
    uhc::Log(L"multiLaunchpoint: tech subtype MultiLaunchpoint on %hs/%ls (rel=%u amount=%g%ls): %g -> %g",
             ProtoName(proto), ActionName(key.name), relativity, static_cast<double>(amount),
             unapply ? L" unapply" : L"", static_cast<double>(before), static_cast<double>(tech.value));
  }
}

// ----- Cones and launch points ----------------------------------------------------------------------------------

float Wrap2Pi(float a) {
  while (a < 0.0f) {
    a += kTwoPi;
  }
  while (a >= kTwoPi) {
    a -= kTwoPi;
  }
  return a;
}

float WrapSignedPi(float a) {
  while (a > kPi) {
    a -= kTwoPi;
  }
  while (a <= -kPi) {
    a += kTwoPi;
  }
  return a;
}

struct LaunchCones {
  int count = 0;
  float center[3] = {};
  float pos[kMaxLaunchPoints][3] = {};
  bool full360[kMaxLaunchPoints] = {};
  float dir[kMaxLaunchPoints] = {};     // [0, 2*pi)
  float mid[kMaxLaunchPoints] = {};     // cone midpoint angle
  float half[kMaxLaunchPoints] = {};    // cone half-width (radians)
  int order[kMaxLaunchPoints] = {};     // indices sorted by angle (full360 points at end)
};

bool ReadCones(const char* unit, float minArcDeg, LaunchCones* out) {
  out->count = 0;
  const char* visual = Field<const char*>(unit, 0x60);
  const std::int32_t lpType = LaunchPointAttachType();
  if (visual == nullptr || lpType < 0) {
    return false;
  }
  const std::int32_t rawCount = kAttachCount(visual, lpType);
  if (rawCount < 2) {
    if (g_log) {
      const char* proto = Field<const char*>(unit, 0x5C);
      const std::int32_t pid = proto ? Field<std::int32_t>(proto, 0x04) : -1;
      if (pid >= 0 && g_loggedFewPoints.insert(pid).second) {
        uhc::Log(L"multiLaunchpoint: %hs has %d launch point(s) (< 2); stock behaviour", ProtoName(proto), rawCount);
      }
    }
    return false;
  }
  out->center[0] = Field<float>(unit, 0x14);
  out->center[1] = Field<float>(unit, 0x18);
  out->center[2] = Field<float>(unit, 0x1C);
  const int limit = rawCount > kMaxLaunchPoints ? kMaxLaunchPoints : rawCount;
  int directional[kMaxLaunchPoints];
  int dirCount = 0;
  int fullList[kMaxLaunchPoints];
  int fullCount = 0;
  for (int i = 0; i < limit; ++i) {
    float p[3] = {out->center[0], out->center[1], out->center[2]};
    if (!kAttachPos(unit, lpType, i, p, 1, 1)) {
      continue;
    }
    const int idx = out->count++;
    out->pos[idx][0] = p[0];
    out->pos[idx][1] = p[1];
    out->pos[idx][2] = p[2];
    const float dx = p[0] - out->center[0];
    const float dz = p[2] - out->center[2];
    if (dx * dx + dz * dz < kCenterEpsilonSq) {
      out->full360[idx] = true;
      out->dir[idx] = 0.0f;
      out->mid[idx] = 0.0f;
      out->half[idx] = kPi;
      fullList[fullCount++] = idx;
    } else {
      out->full360[idx] = false;
      out->dir[idx] = Wrap2Pi(std::atan2(dz, dx));
      directional[dirCount++] = idx;
    }
  }
  if (out->count < 2) {
    return false;
  }
  std::sort(directional, directional + dirCount, [&](int a, int b) {
    if (out->dir[a] != out->dir[b]) {
      return out->dir[a] < out->dir[b];
    }
    return a < b;
  });
  for (int i = 0; i < dirCount; ++i) {
    out->order[i] = directional[i];
  }
  for (int i = 0; i < fullCount; ++i) {
    out->order[dirCount + i] = fullList[i];
  }

  const float minArcRad = minArcDeg * kPi / 180.0f;
  if (dirCount == 1) {
    const int p = directional[0];
    out->full360[p] = true;
    out->mid[p] = out->dir[p];
    out->half[p] = kPi;
  } else if (dirCount >= 2) {
    for (int k = 0; k < dirCount; ++k) {
      const int p = directional[k];
      const int prev = directional[(k + dirCount - 1) % dirCount];
      const int next = directional[(k + 1) % dirCount];
      float gapLeft = Wrap2Pi(out->dir[p] - out->dir[prev]);
      if (gapLeft < 1e-4f) {
        gapLeft = kTwoPi / static_cast<float>(dirCount);
      }
      float gapRight = Wrap2Pi(out->dir[next] - out->dir[p]);
      if (gapRight < 1e-4f) {
        gapRight = kTwoPi / static_cast<float>(dirCount);
      }
      // Halfway to each neighbour, and at least minarc/2 on each side of the point's own direction: the union of the
      // two, so a widened cone never leaves a gap where its neighbour's half reached.
      const float left = std::max(0.5f * gapLeft, 0.5f * minArcRad);
      const float right = std::max(0.5f * gapRight, 0.5f * minArcRad);
      out->mid[p] = Wrap2Pi(out->dir[p] + 0.5f * (right - left));
      out->half[p] = std::min(kPi, 0.5f * (left + right));
    }
  }

  if (g_log) {
    const char* proto = Field<const char*>(unit, 0x5C);
    const std::int32_t pid = proto ? Field<std::int32_t>(proto, 0x04) : -1;
    if (pid >= 0 && g_loggedCones.insert(pid).second) {
      uhc::Log(L"multiLaunchpoint: %hs (unit %d) has %d launch points (minarc=%.0f deg):", ProtoName(proto),
               Field<std::int32_t>(unit, 0x10), out->count, static_cast<double>(minArcDeg));
      for (int i = 0; i < out->count; ++i) {
        if (out->full360[i]) {
          uhc::Log(L"  lp %d: full 360 deg (within 0.5 m of centre)", i);
        } else {
          const float dirDeg = out->dir[i] * 180.0f / kPi;
          const float loDeg = Wrap2Pi(out->mid[i] - out->half[i]) * 180.0f / kPi;
          const float hiDeg = Wrap2Pi(out->mid[i] + out->half[i]) * 180.0f / kPi;
          const float widthDeg = out->half[i] * 360.0f / kPi;
          uhc::Log(L"  lp %d: dir=%.1f deg cone=[%.1f..%.1f] width=%.1f deg pos=(%.2f,%.2f,%.2f)", i,
                   static_cast<double>(dirDeg), static_cast<double>(loDeg), static_cast<double>(hiDeg),
                   static_cast<double>(widthDeg), static_cast<double>(out->pos[i][0]),
                   static_cast<double>(out->pos[i][1]), static_cast<double>(out->pos[i][2]));
        }
      }
    }
  }
  return true;
}

bool InCone(const LaunchCones& cones, int lp, float targetAngle) {
  if (cones.full360[lp]) {
    return true;
  }
  const float diff = std::fabs(WrapSignedPi(targetAngle - cones.mid[lp]));
  return diff <= cones.half[lp] + 1e-4f;
}

int ChooseMainLaunchPoint(const LaunchCones& cones, const float* targetPos) {
  const float ta = Wrap2Pi(std::atan2(targetPos[2] - cones.center[2], targetPos[0] - cones.center[0]));
  int best = -1;
  float bestDiff = 100.0f;
  for (int i = 0; i < cones.count; ++i) {
    if (!InCone(cones, i, ta)) {
      continue;
    }
    const float diff = cones.full360[i] ? kPi : std::fabs(WrapSignedPi(ta - cones.dir[i]));
    if (best < 0 || diff < bestDiff) {
      best = i;
      bestDiff = diff;
    }
  }
  return best >= 0 ? best : 0;
}

// ----- Attack action & ROF helpers ------------------------------------------------------------------------------

// The attack unit action of the building's last shot, while it is still the unit's current action ([mgr+24h]): an attack
// stays current while it fires and reloads. Compared by address, not by vtable, since another DLL may give the attack
// actions a vtable of its own.
char* CurrentAttack(const char* unit, const char* lastAction, std::int32_t actionNameIdx) {
  const char* manager = Field<const char*>(unit, 0x58);
  char* current = manager == nullptr ? nullptr : Field<char*>(manager, 0x24);
  if (current == nullptr || current != lastAction) {
    return nullptr;
  }
  const char* ta = Field<const char*>(current, 0x04);
  return ta != nullptr && Field<std::int32_t>(ta, 0x04) == actionNameIdx ? current : nullptr;
}

// The wait the stock attack takes after a shot (0x48F8B5 → 0x48FA69): the tactics action's ROF [+34h] through the shared
// ROF filters (containedUnitsROF; numberOfShots' burst interval is left out by asking as kNoShotA), times the unit's
// ROF modifier [[[unit+0B4h]+0C8h]+34h] (1.0 without a record), as 0x48FA69 does.
std::int32_t EffectiveRofMs(const char* unitAction, const char* tacticsAction) {
  std::int32_t rof = Field<std::int32_t>(tacticsAction, 0x34);
  if (rof <= 0) {
    rof = 1000;
  }
  rof = uhc::FilterRof(unitAction, rof, uhc::RofRead::kNoShotA);
  const char* unit = Field<const char*>(unitAction, 0x10);
  const char* record = unit == nullptr ? nullptr : Field<const char*>(unit, 0xB4);
  const char* modifiers = record == nullptr ? nullptr : Field<const char*>(record, 0xC8);
  if (modifiers != nullptr) {
    const float factor = Field<float>(modifiers, 0x34);
    if (factor > 0.0f) {
      rof = static_cast<std::int32_t>(static_cast<float>(rof) * factor);
    }
  }
  return rof < 100 ? 100 : rof;
}

// ----- Shared launch observers (0x48F88D) -----------------------------------------------------------------------

void __stdcall OnPreLaunch(char* unitAction, char* unit, char* target, std::uint32_t arg3, std::uint32_t arg4,
                           std::uint32_t arg5) {
  g_uhcMultiLpOverride = 0;
  if (unitAction == nullptr || unit == nullptr || arg5 != 0) {
    return;
  }
  const char* tacticsAction = Field<const char*>(unitAction, 0x04);
  float minArcDeg = kDefaultMinArcDeg;
  if (!IsEnabled(unit, tacticsAction, &minArcDeg)) {
    // With "log": the shots of a tagged action while a card has it off, as the stock fires them (the control).
    if (g_log && g_shotLines < kMaxShotLines && tacticsAction != nullptr) {
      const char* proto = Field<const char*>(unit, 0x5C);
      const ActionKey key{proto != nullptr ? Field<std::int32_t>(proto, 0x04) : -1, Field<std::int32_t>(tacticsAction, 0x04)};
      if (g_tags.count(key) != 0 || g_techs.count(tacticsAction) != 0) {
        ++g_shotLines;
        uhc::Log(L"multiLaunchpoint: %d ms unit %d (%hs/%ls) OFF (stock shot) -> target %d", Now(World()),
                 Field<std::int32_t>(unit, 0x10), ProtoName(proto), ActionName(key.name),
                 target != nullptr ? Field<std::int32_t>(target, 0x10) : -1);
      }
    }
    return;
  }
  LaunchCones cones;
  if (!ReadCones(unit, minArcDeg, &cones)) {
    return;
  }
  const float* targetPos = target != nullptr ? reinterpret_cast<const float*>(target + 0x14)
                                             : reinterpret_cast<const float*>(unitAction + 0x18);
  const int mainLp = ChooseMainLaunchPoint(cones, targetPos);
  g_uhcMultiLpStart[0] = cones.pos[mainLp][0];
  g_uhcMultiLpStart[1] = cones.pos[mainLp][1];
  g_uhcMultiLpStart[2] = cones.pos[mainLp][2];
  g_uhcMultiLpOverride = 1;

  const char* world = World();
  const std::int32_t now = Now(world);
  const std::int32_t unitId = Field<std::int32_t>(unit, 0x10);
  const std::int32_t actionNameIdx = Field<std::int32_t>(tacticsAction, 0x04);
  const char* proto = Field<const char*>(unit, 0x5C);
  const std::int32_t protoId = proto != nullptr ? Field<std::int32_t>(proto, 0x04) : -1;
  const std::int32_t rofMs = EffectiveRofMs(unitAction, tacticsAction);

  ActiveBuilding& b = g_active[unitId];
  const bool fresh = (b.unitId != unitId || b.actionNameIdx != actionNameIdx || b.numPoints != cones.count ||
                      (now - b.lastStockShotMs) > rofMs * 2 + 1000 || now < b.lastStockShotMs);
  b.unitId = unitId;
  b.unitAction = unitAction;
  b.actionNameIdx = actionNameIdx;
  b.protoId = protoId;
  b.numPoints = cones.count;
  b.mainLp = mainLp;
  b.rofMs = rofMs;
  b.lastStockShotMs = now;
  b.savedArg3 = arg3;
  b.savedArg4 = arg4;
  b.savedArg5 = arg5;

  if (fresh) {
    int mainOrderIdx = 0;
    for (int k = 0; k < cones.count; ++k) {
      if (cones.order[k] == mainLp) {
        mainOrderIdx = k;
        break;
      }
    }
    for (int k = 0; k < cones.count; ++k) {
      const int lp = cones.order[(mainOrderIdx + k) % cones.count];
      if (k == 0) {
        b.lastFireMs[lp] = now;
        b.hasFired[lp] = true;
        b.nextFireMs[lp] = now + rofMs;
      } else {
        b.hasFired[lp] = false;
        b.lastFireMs[lp] = now - rofMs;
        b.nextFireMs[lp] = now + (k * rofMs) / cones.count;
      }
    }
    b.lastAnyFireMs = now;
  } else {
    b.lastFireMs[mainLp] = now;
    b.hasFired[mainLp] = true;
    b.nextFireMs[mainLp] = now + rofMs;
    b.lastAnyFireMs = now;
  }

  if (g_log && g_shotLines < kMaxShotLines) {
    ++g_shotLines;
    const float taDeg = Wrap2Pi(std::atan2(targetPos[2] - cones.center[2], targetPos[0] - cones.center[0])) * 180.0f / kPi;
    uhc::Log(L"multiLaunchpoint: %d ms unit %d (%hs/%ls) MAIN lp %d -> target %d (%hs) angle=%.1f rof=%d",
             now, unitId, ProtoName(proto), ActionName(actionNameIdx), mainLp,
             target != nullptr ? Field<std::int32_t>(target, 0x10) : -1,
             target != nullptr ? ProtoName(Field<const char*>(target, 0x5C)) : "ground",
             static_cast<double>(taDeg), rofMs);
  }
}

void __stdcall OnPostLaunch(char*, char*, char*, std::uint32_t, std::uint32_t, std::uint32_t) {
  g_uhcMultiLpOverride = 0;
}

// ----- Staggered firing & target priority tick ------------------------------------------------------------------

struct TargetCandidate {
  char* unit = nullptr;
  float score = 0.0f;
  float angleDeg = 0.0f;
  int ranked = 0;  // with "log": the cone's valid entries listed in g_rankText, best first
};

std::wstring g_rankText;

// The stock target finder's result (FUN_00499CE4: 38h-byte entries, +0 the unit ID, +4 the attack choice 0x489ECC
// gave, +30h the score; sorted best first by FUN_004A873B): the first entry that this same action attacks (the
// choice equals [tacticsAction+0], as the attack update tests at 0x48A585) and that is alive, in `lp`'s cone, in
// range and seen by the player.
TargetCandidate PickBestInCone(const char* world, const char* building, const char* tacticsAction, float maxRange,
                               std::int32_t playerId, const LaunchCones& cones, int lp, const char* finder) {
  TargetCandidate best;
  const std::int32_t count = Field<std::int32_t>(finder, 0x04);
  const char* entries = Field<const char*>(finder, 0x00);
  if (entries == nullptr || count <= 0) {
    return best;
  }
  const std::int32_t actionIndex = Field<std::int32_t>(tacticsAction, 0x00);
  const auto inRange = Virtual<InRangeFn>(building, 0xCC);
  const std::int32_t selfId = Field<std::int32_t>(building, 0x10);

  for (std::int32_t i = 0; i < count; ++i) {
    const char* entry = entries + i * 0x38;
    const std::int32_t candId = Field<std::int32_t>(entry, 0x00);
    const std::int32_t actionIdx = Field<std::int32_t>(entry, 0x04);
    if (candId == selfId || actionIdx < 0 || actionIdx != actionIndex) {
      continue;
    }
    char* cand = UnitById(world, candId);
    if (cand == nullptr || !Alive(cand) || Inside(cand)) {
      continue;
    }
    const float* cpos = reinterpret_cast<const float*>(cand + 0x14);
    const float ta = Wrap2Pi(std::atan2(cpos[2] - cones.center[2], cpos[0] - cones.center[0]));
    if (!InCone(cones, lp, ta)) {
      continue;
    }
    if (!inRange(building, cand, maxRange)) {
      continue;
    }
    if (!kIsSeeable(cand, playerId)) {
      continue;
    }
    if (best.unit == nullptr) {
      best.unit = cand;
      best.score = Field<float>(entry, 0x30);
      best.angleDeg = ta * 180.0f / kPi;
      if (!g_log || g_shotLines >= kMaxShotLines) {
        return best;
      }
      g_rankText.clear();
    }
    // With "log": the next valid entries of the cone too, to show the pick was the finder's best one there.
    wchar_t line[96];
    swprintf_s(line, L" %d %hs %.1f;", candId, ProtoName(Field<const char*>(cand, 0x5C)),
               static_cast<double>(Field<float>(entry, 0x30)));
    g_rankText += line;
    if (++best.ranked >= 4) {
      break;
    }
  }
  return best;
}

void OnWorldTick(char* world, std::int32_t) {
  // Only the game's own world [game+13Ch]: another world object can be updated too (its clock is not the game's).
  if (g_active.empty() || world == nullptr) {
    return;
  }
  if (world != World()) {
    if (g_log && g_skipLines < 6) {
      ++g_skipLines;
      uhc::Log(L"multiLaunchpoint: a world update of another world (%p, the game's is %p) skipped", world, World());
    }
    return;
  }
  const std::int32_t now = Now(world);
  if (g_lastTickMs >= 0 && now < g_lastTickMs) {
    g_active.clear();
    g_lastTickMs = now;
    return;
  }
  g_lastTickMs = now;

  char* finder = Field<char*>(world, 0x184);
  if (finder == nullptr) {
    return;
  }

  for (auto it = g_active.begin(); it != g_active.end();) {
    ActiveBuilding& b = it->second;
    char* unit = UnitById(world, b.unitId);
    if (unit == nullptr || !Alive(unit)) {
      it = g_active.erase(it);
      continue;
    }
    if (now - b.lastStockShotMs > b.rofMs + 1500) {
      it = g_active.erase(it);
      continue;
    }
    char* ua = CurrentAttack(unit, b.unitAction, b.actionNameIdx);
    if (ua == nullptr && g_log && g_skipLines < 12) {
      ++g_skipLines;
      const char* manager = Field<const char*>(unit, 0x58);
      const char* current = manager == nullptr ? nullptr : Field<const char*>(manager, 0x24);
      uhc::Log(L"multiLaunchpoint: %d ms unit %d: its current action (%p, vtable %08X) is not the attack; waiting", now,
               b.unitId, current, current == nullptr ? 0u : Field<std::uint32_t>(current, 0));
    }
    if (ua == nullptr) {
      ++it;
      continue;
    }
    const char* tacticsAction = Field<const char*>(ua, 0x04);
    float minArcDeg = kDefaultMinArcDeg;
    if (!IsEnabled(unit, tacticsAction, &minArcDeg)) {
      it = g_active.erase(it);
      continue;
    }
    const std::int32_t rofMs = EffectiveRofMs(ua, tacticsAction);
    b.rofMs = rofMs;
    const std::int32_t minGap = std::max(50, rofMs / (2 * std::max(2, b.numPoints)));

    // Find due launch points (excluding mainLp, which is driven by the stock attack).
    int dueLps[kMaxLaunchPoints];
    int dueCount = 0;
    for (int lp = 0; lp < b.numPoints; ++lp) {
      if (lp == b.mainLp) {
        continue;
      }
      if (now >= b.nextFireMs[lp] && (!b.hasFired[lp] || (now - b.lastFireMs[lp]) >= rofMs)) {
        dueLps[dueCount++] = lp;
      }
    }
    if (dueCount == 0 || (now - b.lastAnyFireMs) < minGap) {
      ++it;
      continue;
    }

    // Order due launch points by earliest scheduled time (tie-break by lp index).
    std::sort(dueLps, dueLps + dueCount, [&](int a, int c) {
      if (b.nextFireMs[a] != b.nextFireMs[c]) {
        return b.nextFireMs[a] < b.nextFireMs[c];
      }
      return a < c;
    });

    LaunchCones cones;
    if (!ReadCones(unit, minArcDeg, &cones)) {
      it = g_active.erase(it);
      continue;
    }
    if (cones.count != b.numPoints) {
      b.numPoints = cones.count;
    }

    const char* player = Field<const char*>(unit, 0x44);
    const char* proto = Field<const char*>(unit, 0x5C);
    if (player == nullptr || proto == nullptr) {
      ++it;
      continue;
    }
    const std::int32_t playerId = Field<std::int32_t>(player, 0x00);
    float maxRange = Field<float>(ua, 0x24);
    if (!(maxRange > 0.0f)) {
      maxRange = 26.0f;
    }
    const float obsX = Field<float>(proto, 0x88);
    const float obsZ = Field<float>(proto, 0x8C);
    const float obsR = obsX > obsZ ? obsX : obsZ;
    const float queryRadius = maxRange + obsR + kSearchSlack;

    g_nearIds.count = 0;
    kUnitsNear(world, cones.center, queryRadius, 1, &g_nearIds);

    // The stock target finder [world+184h], set up as the auto-attack does (0x492531..0x4A1523): its reset FUN_00492716
    // (default weights: distance 95, hit points 5), the reach test on (+8Ch), all players unless the unit's player is
    // above 0 (+8Eh), the leash test on (+93h). One run per building; each due point takes the best entry in its cone.
    kFinderReset(finder);
    FieldMut<std::uint8_t>(finder, 0x8C) = 1;
    FieldMut<std::uint8_t>(finder, 0x8E) = playerId > 0 ? 0 : 1;
    FieldMut<std::uint8_t>(finder, 0x93) = 1;

    kFinderRun(finder, &g_nearIds, unit);
    if (g_log && g_finderLines < 12) {
      ++g_finderLines;
      uhc::Log(L"multiLaunchpoint: %d ms unit %d: %d units near, the finder kept %d", now, b.unitId, g_nearIds.count,
               Field<std::int32_t>(finder, 0x04));
    }

    const std::int32_t emptyRetry = std::min(300, std::max(100, rofMs / (2 * cones.count)));
    for (int d = 0; d < dueCount; ++d) {
      const int lp = dueLps[d];
      if (lp >= cones.count) {
        continue;
      }
      const TargetCandidate picked =
          PickBestInCone(world, unit, tacticsAction, maxRange, playerId, cones, lp, finder);
      if (picked.unit != nullptr) {
        // Clear finder count before launching in case launch internals touch it.
        FieldMut<std::int32_t>(finder, 0x04) = 0;
        g_uhcMultiLpStart[0] = cones.pos[lp][0];
        g_uhcMultiLpStart[1] = cones.pos[lp][1];
        g_uhcMultiLpStart[2] = cones.pos[lp][2];
        g_uhcMultiLpOverride = 1;
        const std::int32_t projCount = uhc::LaunchProjectilesFor(ua);
        for (std::int32_t p = 0; p < projCount; ++p) {
          uhc::CallStockLaunch(ua, unit, picked.unit, b.savedArg3, b.savedArg4, b.savedArg5);
        }
        g_uhcMultiLpOverride = 0;

        b.lastFireMs[lp] = now;
        b.hasFired[lp] = true;
        b.nextFireMs[lp] = now + rofMs;
        b.lastAnyFireMs = now;

        if (g_log && g_shotLines < kMaxShotLines) {
          ++g_shotLines;
          uhc::Log(L"multiLaunchpoint: %d ms unit %d (%hs/%ls) STAG lp %d -> target %d (%hs) angle=%.1f score=%.1f rof=%d",
                   now, b.unitId, ProtoName(proto), ActionName(b.actionNameIdx), lp,
                   Field<std::int32_t>(picked.unit, 0x10), ProtoName(Field<const char*>(picked.unit, 0x5C)),
                   static_cast<double>(picked.angleDeg), static_cast<double>(picked.score), rofMs);
          if (picked.ranked > 1) {
            uhc::Log(L"multiLaunchpoint:   lp %d cone, finder order (id proto score):%ls", lp, g_rankText.c_str());
          }
        }
        break;  // Fire at most one staggered launch point per building per tick.
      } else {
        b.nextFireMs[lp] = now + emptyRetry;
      }
    }
    FieldMut<std::int32_t>(finder, 0x04) = 0;
    ++it;
  }
}

// ----- The unit panel row ---------------------------------------------------------------------------------------
//
// An attack row of a unit whose action has the switch on and whose model has N >= 2 launch points gets "<icon> xN"
// after its range, before the multipliers, and its help text a line "N launch points": the stat panel fill (0x4D7E12,
// icons "(16)") and the minimized block (0x699A29, icons "(10)"), as the game writes those rows. The row's BStrings on
// the stack at each site, found in game (2026-11-30, a fort selected in both interfaces): the value at +14h and the
// help text at +54h with the unit at +38h (stat panel); the value at +28h and the help text at +48h (minimized
// block, whose unit is [esp+54h], engine-symbols.md, "Minimized interface").

struct BString {
  wchar_t* text;
};
using BStringFormatFn = void(__cdecl*)(BString* out, const wchar_t* format, ...);
const auto kBStringFormat = reinterpret_cast<BStringFormatFn>(0x00444EFB);
constexpr const wchar_t* kRowIcon = L"ui\\uhc\\stat_icon_launchpoints";
unsigned g_rowLines = 0;
constexpr int kFillValue = 0x14;
constexpr int kFillTip = 0x54;
constexpr int kFillUnit = 0x38;
constexpr int kMinValue = 0x28;
constexpr int kMinTip = 0x48;

int LaunchPointCount(const char* unit) {
  const char* visual = unit == nullptr ? nullptr : Field<const char*>(unit, 0x60);
  const std::int32_t lpType = LaunchPointAttachType();
  if (visual == nullptr || lpType < 0) {
    return 0;
  }
  const std::int32_t count = kAttachCount(visual, lpType);
  return count > 0 ? count : 0;
}

void AppendRow(const char* unit, const char* action, BString* value, BString* tip, int iconSize, const wchar_t* where) {
  if (unit == nullptr || action == nullptr || value == nullptr || !IsEnabled(unit, action, nullptr)) {
    return;
  }
  const int count = LaunchPointCount(unit);
  if (count < 2) {
    return;
  }
  const std::wstring before = value->text != nullptr ? value->text : L"";
  kBStringFormat(value, L"%s <icon=\"(%d)(%s)\"> x%d", before.c_str(), iconSize, kRowIcon, count);
  if (tip != nullptr && tip->text != nullptr) {
    const std::wstring tipBefore = tip->text;
    kBStringFormat(tip, L"%s<ttf><ttb>%d launch points, each firing on its own <icon=\"(%d)(%s)\">", tipBefore.c_str(),
                   count, iconSize, kRowIcon);
  }
  if (g_log && g_rowLines < 6) {
    ++g_rowLines;
    uhc::Log(L"multiLaunchpoint: %ls row of unit %d (%hs/%ls): \"%ls\" -> \"%ls\"", where, Field<std::int32_t>(unit, 0x10),
             ProtoName(Field<const char*>(unit, 0x5C)), ActionName(Field<std::int32_t>(action, 0x04)), before.c_str(),
             value->text != nullptr ? value->text : L"");
  }
}

// The unit a stack slot holds, checked against the world (read under SEH: a slot that holds something else only
// skips the row).
const char* UnitAt(const char* slot) {
  __try {
    const char* unit = *reinterpret_cast<const char* const*>(slot);
    if (unit == nullptr || reinterpret_cast<std::uintptr_t>(unit) < 0x10000) {
      return nullptr;
    }
    return UnitById(World(), Field<std::int32_t>(unit, 0x10)) == unit ? unit : nullptr;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return nullptr;
  }
}

}  // namespace

extern "C" void __stdcall UhcMlpRowFill(const char*, const char* action, const char* stack) {
  char* s = const_cast<char*>(stack);
  AppendRow(UnitAt(stack + kFillUnit), action, reinterpret_cast<BString*>(s + kFillValue),
            reinterpret_cast<BString*>(s + kFillTip), 16, L"stat panel");
}

extern "C" void __stdcall UhcMlpRowMin(const char* unit, const char* action, const char* stack) {
  char* s = const_cast<char*>(stack);
  AppendRow(UnitAt(reinterpret_cast<const char*>(&unit)), action, reinterpret_cast<BString*>(s + kMinValue),
            reinterpret_cast<BString*>(s + kMinTip), 10, L"minimized panel");
}

namespace uhc {

Outcome ApplyMultiLaunchpoint(const Config& config) {
  const Config::Args* args = config.First("multiLaunchpoint");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else {
      Log(L"multiLaunchpoint: unexpected argument %hs (expected: [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll("multiLaunchpoint",
                 {&sites::kMultiLpStartChoice, &sites::kMultiLpAttachCount, &sites::kBoneLocalPosition,
                  &sites::kMultiLpFinderReset, &sites::kMultiLpFinderRun, &sites::kAttackUnitsNear,
                  &sites::kAttackUnitSeeable}) ||
      !OnDatabaseLoad(&ResetForDataLoad) || !AddActionTagHandler(&OnActionTag) ||
      !AddTechActionSubtype("MultiLaunchpoint", &OnTechSubtype) || !AddPreLaunchObserver(&OnPreLaunch, "multiLaunchpoint") ||
      !AddPostLaunchObserver(&OnPostLaunch, "multiLaunchpoint") || !AddWorldTick(&OnWorldTick)) {
    return Outcome::kFailed;
  }
  // xor esi,esi / test eax,eax / mov [esp+40h],eax (8 B) at 0x4995C7, right before jg 0x4AB4F8 (0x4995CF).
  if (!WriteJmp(sites::kMultiLpStartChoice.va, reinterpret_cast<const void*>(&UhcMultiLpStartHook), 8)) {
    return Outcome::kFailed;
  }
  // The panel row: xor ebx,ebx / cmp [edi+2Ch],ebx (5 B) at 0x4D7E12 and cmp [ebx+2Ch],0 / mov [esp+18h],0 (12 B) at
  // 0x699A29, each before its row's multipliers.
  if (VerifyAll("multiLaunchpoint panel row", {&sites::kMultiLpRowFill, &sites::kMultiLpRowMin, &sites::kBStringFormat})) {
    if (!WriteJmp(sites::kMultiLpRowFill.va, reinterpret_cast<const void*>(&UhcMlpRowFillHook), 5) ||
        !WriteJmp(sites::kMultiLpRowMin.va, reinterpret_cast<const void*>(&UhcMlpRowMinHook), 12)) {
      return Outcome::kFailed;
    }
    g_uhcMultiLpRows = 1;
  } else {
    Log(L"multiLaunchpoint: the panel rows' sites are not stock (another DLL); the attack rows show no launch points");
  }
  Log(L"multiLaunchpoint: actions with <MultiLaunchpoint>1 (or Data subtype MultiLaunchpoint) fire each launch point "
      L"staggered at full ROF in its own cone using stock target priorities%ls (multiplayer unverified)",
      g_log ? L"; tags, cones and shots logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/multilaunchpoint_hooks.asm

```asm
; Start override hook of multiLaunchpoint (features/multilaunchpoint.cpp) at 0x4995C7 in FUN_004995C7.
; Entered through a jmp written over the 8 bytes before the stock jg into the nearest-launchpoint loop (0x4AB4F8),
; left through explicit jmps to either 0x4995CF (stock jg) or 0x4995D5 (after the loop, where turretArc hooks).
.686
.model flat, c
option casemap :none

include common.inc

EXTERNDEF g_uhcMultiLpOverride:DWORD    ; 1 while multiLaunchpoint forces the shot's start position
EXTERNDEF g_uhcMultiLpStart:DWORD       ; float[3]: forced world start position (x, y, z)
EXTERNDEF g_uhcMultiLpRows:DWORD        ; 1 while the panel row is on (the key is applied and some action has it)

UhcMlpRowFill PROTO STDCALL :DWORD, :DWORD, :DWORD
UhcMlpRowMin PROTO STDCALL :DWORD, :DWORD, :DWORD

.data
stockJg         dd 004995CFh            ; jg 4AB4F8h: the stock nearest-launchpoint loop branch
afterLoop       dd 004995D5h            ; fld dword ptr [esp+28h]: where every start choice meets (turretArc's site)
fillRowNext     dd 004D7E17h            ; jle 4D8017h: the stat panel fill's multiplier loop
minRowNext      dd 00699A35h            ; jle 699F57h: the minimized block's multiplier loop

.code

; Replaces xor esi,esi / test eax,eax / mov [esp+40h],eax (8 bytes) at 0x4995C7.
; EAX = attach point count, [esp+1Ch..24h] = shot start (world Vec3).
; When g_uhcMultiLpOverride != 0, writes g_uhcMultiLpStart[0..2] into [esp+1Ch..24h], sets ESI = 0 and [esp+40h] = EAX,
; and jumps to 0x4995D5, skipping the stock nearest-point loop. Otherwise re-executes the 8 bytes and jumps to 0x4995CF.
UhcMultiLpStartHook PROC
    TRACE_ONCE "multiLaunchpoint start override (0x4995C7)"
    cmp g_uhcMultiLpOverride, 0
    je stock
    mov edx, dword ptr [g_uhcMultiLpStart]
    mov dword ptr [esp+1Ch], edx
    mov edx, dword ptr [g_uhcMultiLpStart+4]
    mov dword ptr [esp+20h], edx
    mov edx, dword ptr [g_uhcMultiLpStart+8]
    mov dword ptr [esp+24h], edx
    xor esi, esi
    mov dword ptr [esp+40h], eax
    jmp afterLoop
stock:
    xor esi, esi
    test eax, eax
    mov dword ptr [esp+40h], eax
    jmp stockJg
UhcMultiLpStartHook ENDP


; Replaces xor ebx,ebx / cmp [edi+2Ch],ebx (5 bytes) at 0x4D7E12 in the stat panel fill FUN_004D70ED (frame EBP: [ebp+8]
; the selection group), the attack row of the tactics action EDI after its damage and range, before the multipliers
; ([edi+28h], count [edi+2Ch]); on the stack the row's value BString at +14h, its help text at +54h, the unit at +38h.
; UhcMlpRowFill appends "<icon> xN" (and a help line) for an action with the switch on and a unit with N >= 2 launch
; points. Then the two instructions run as they were (the jle at
; 0x4D7E17 reads the cmp's flags).
UhcMlpRowFillHook PROC
    TRACE_ONCE "multiLaunchpoint panel row, stat panel (0x4D7E12)"
    cmp g_uhcMultiLpRows, 0
    je fillStock
    pushad
    lea eax, [esp+20h]                  ; the stack at the site (pushad moved esp by 20h): the row's BStrings
    push eax
    push edi                            ; the tactics action
    push ebp                            ; unused
    call UhcMlpRowFill
    popad
fillStock:
    xor ebx, ebx
    cmp dword ptr [edi+2Ch], ebx
    jmp fillRowNext
UhcMlpRowFillHook ENDP

; Replaces cmp dword ptr [ebx+2Ch],0 / mov dword ptr [esp+18h],0 (12 bytes) at 0x699A29 in the minimized block of the
; selection panel fill FUN_004C7E52 ([esp+54h] the unit), the attack row of the tactics action EBX after its damage and
; range, before the multipliers; the row's value BString at [esp+28h], its help text at [esp+48h]. The mov is redone first, then the cmp, whose
; flags the jle at 0x699A35 reads.
UhcMlpRowMinHook PROC
    TRACE_ONCE "multiLaunchpoint panel row, minimized panel (0x699A29)"
    cmp g_uhcMultiLpRows, 0
    je minStock
    pushad
    lea eax, [esp+20h]                  ; the stack at the site: the row's BStrings
    push eax
    push ebx                            ; the tactics action
    push dword ptr [esp+20h+54h+8]      ; the unit (two pushes above)
    call UhcMlpRowMin
    popad
minStock:
    mov dword ptr [esp+18h], 0
    cmp dword ptr [ebx+2Ch], 0
    jmp minRowNext
UhcMlpRowMinHook ENDP

END
```

## retargetInAction

Contract: [retargetInAction](../porting-to-another-dll.md#retargetinaction).

Besides the core helpers, it needs: [`actiontags.h`](helpers.md#action-tags), [`rofreads.h`](helpers.md#rof-reads), [`unittypes.h`](helpers.md#extra-abstract-unit-types).

Sites: `PlayerIsAlly` `0x484E01` (19 B), `RetargetNoTarget` `0x487838` (27 B), `RateLookupHead` `0x487C45` (16 B), `RetargetUpdateTarget` `0x48A359` (31 B), `UnitIsSeeable` `0x48A9EF` (59 B), `UnitsNearPoint` `0x4A1C55` (248 B).

### src/features/retarget.cpp

```cpp
// retargetInAction [log]: an attack with <RetargetInAction>1</RetargetInAction> whose target dies (or goes away) while
// the unit still has shots of the current attack to fire keeps firing them, at a new target the attack could take.
//
// Stock: an attack unit action (vtable 0xB96278) fires a shot at each Attack tag of its attack animation while it is in
// state 1 (the event handler 0x48CED0, event 5 -> 0x48F739: the shot needs state 1 or tactic flag 4), so an animation
// with six Attack tags (a machine gun's) fires six shots a cycle. Its update FUN_0048A330 checks the target [ua+14h]
// first: no unit, not alive (vtable +A4h) or inside another unit (0x48A3F9) sends it to 0x487838, which in state 1 or
// 15h sets state 19h (the wait after the cycle, where Attack tags fire nothing; the update itself does nothing in 19h,
// 0x48A413), so the tags left in the animation are lost, and in other states ends the attack (setState 0Ah). Once the
// wait is over, the unit takes its next target (the same unit action, reset: [ua+14h] -1 and [ua+68h] 0 from
// 0x4719F3 and 0x472CE8, traced) and starts a new cycle from the start of its animation.
//
// The hook (hooks/retarget_hooks.asm, at 0x487838) asks UhcRetargetAction for a tagged action in state 1, the attack
// animation (Attack tags still to come, or a numberOfShots burst's quick shot, whose "hold" pose keeps the unit in its
// attack animation until the next shot): it looks for a new target with the tests the update itself makes on a target
// at every update, and writes its ID to [ua+14h]; the update then starts again at its target read 0x48A359 and goes on
// with it. The unit action stays the same: its shot count [ua+68h], its cycle and its animation go on, so the next
// Attack tag (or the burst's next shot) fires at the new target, and the projectiles launched from then on fly to it.
// With no target, and in any other state (a target lost during the reload wait), the stock code runs.
//
// The search, made only when a target is lost: the units within the action's range [ua+24h] plus kSearchSlack of the
// unit (the world's spatial query 0x4A1C55), each one alive, not inside another unit, one the unit's current tactic
// would use this very attack on (0x489ECC, with the update's own arguments: enemies only, the action's targets and
// types), in range (the unit's vtable +CCh with [ua+24h], as 0x48A5C8) and seen by the unit's player (0x48A9EF, as
// 0x48A605), and of the tactic's <autoattacktype> [tactic+174h] when it has one (0x44D7FA, as the automatic search's
// test 0x4A1A0E). The nearest wins (the unit's vtable +BCh, as 0x48A59B), then the lowest ID.
//
// An attack launched by a power (its power use [ua+6Ch] not 0, as an explorer's sharpshooter ability) is not the
// attack the tactic would pick for its targets (a guardian gets the normal ranged attack), and the update does not ask
// the tactic for it (0x48A4C2 -> 0x4F6F61 -> 0x48A58D). For such an attack a candidate is taken by the action's own
// rates instead of 0x489ECC and the <autoattacktype>: a rate above 0 for it (the lookup 0x487C45, its <rate type>s),
// not an ally of the unit's player (0x484E01) and, unless the action's flag 0Dh is set, an enemy (the diplomacy
// [player+1D4h+4*ID] = 2), as 0x489ECC tests the relation; then in range and seen as above.
#include <windows.h>

#include <compare>
#include <cstdint>
#include <cstdio>
#include <cwchar>
#include <map>

#include "../actiontags.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../rofreads.h"
#include "../unittypes.h"

extern "C" {
void UhcRetargetHook();  // hooks/retarget_hooks.asm
// Above 0 while some attack action carries <RetargetInAction>: the hook asks UhcRetargetAction only then.
std::int32_t g_uhcRetargetOn = 0;
}

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +140h database
constexpr float kSearchSlack = 12.0f;              // metres added to the search radius: the largest target's half size
constexpr std::uint8_t kStateFiring = 0x01;        // the attack animation: its Attack tags fire
constexpr std::int32_t kFlagNoRelation = 0x0D;     // unit action flag the update tests before 0x489ECC (0x48A4D9)
constexpr unsigned kMaxLogLines = 300;
constexpr unsigned kMaxShotLines = 200;

struct IdList {
  std::int32_t* data;
  std::int32_t count;
  std::int32_t capacity;
};

using UnitsNearFn = std::int32_t(__thiscall*)(const char* world, const float* point, float radius, char precise,
                                             IdList* out);
using AttackForFn = std::int32_t(__thiscall*)(const char* tactic, const char* attacker, const char* target,
                                              std::int32_t a3, std::int32_t a4, std::int32_t a5, std::int32_t a6,
                                              float range);
using ProtoIsTypeFn = bool(__thiscall*)(const char* proto, std::int32_t typeId);
using RateForFn = float(__thiscall*)(const char* action, const char* target);
using IsAllyFn = bool(__thiscall*)(const char* player, std::int32_t otherPlayer);
using SeeableFn = bool(__thiscall*)(const char* unit, std::int32_t player);
using AliveFn = bool(__thiscall*)(const char* unit);
using InRangeFn = bool(__thiscall*)(const char* unit, const char* target, float range);
using DistanceFn = float(__thiscall*)(const char* unit, const char* target);

const auto kUnitsNear = reinterpret_cast<UnitsNearFn>(0x004A1C55);
const auto kAttackFor = reinterpret_cast<AttackForFn>(0x00489ECC);
const auto kProtoIsType = reinterpret_cast<ProtoIsTypeFn>(0x0044D7FA);
const auto kIsSeeable = reinterpret_cast<SeeableFn>(0x0048A9EF);
const auto kRateFor = reinterpret_cast<RateForFn>(0x00487C45);
const auto kIsAlly = reinterpret_cast<IsAllyFn>(0x00484E01);

template <typename T>
T Field(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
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

std::int32_t Now(const char* world) { return world == nullptr ? 0 : Field<std::int32_t>(world, 0x108); }

const wchar_t* ActionName(std::int32_t index) {
  const char* database = Database();
  if (database == nullptr || index < 0 || index >= Field<std::int32_t>(database, 0x1FDC)) {
    return L"?";
  }
  const wchar_t* name = Field<const wchar_t* const*>(database, 0x1FD8)[index];
  return name != nullptr ? name : L"?";
}

const char* ProtoName(const char* proto) {
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name != nullptr ? name : "?";
}

const char* UnitById(const char* world, std::int32_t id) {
  if (world == nullptr || id < 0 || (id & 0x3FFFF) >= Field<std::int32_t>(world, 0x10)) {
    return nullptr;
  }
  const char* unit = Field<const char* const*>(world, 0x0C)[id & 0x3FFFF];
  return unit != nullptr && Field<std::int32_t>(unit, 0x10) == id ? unit : nullptr;
}

template <typename Fn>
Fn Virtual(const char* object, std::uint32_t slot) {
  return reinterpret_cast<Fn>(Field<const void* const*>(object, 0)[slot / 4]);
}

bool Alive(const char* unit) { return Virtual<AliveFn>(unit, 0xA4)(unit); }

// 0x48A3F9: the unit's current action [[unit+58h]+24h] is of type 2Bh (inside another unit).
bool Inside(const char* unit) {
  const char* manager = Field<const char*>(unit, 0x58);
  const char* current = manager == nullptr ? nullptr : Field<const char*>(manager, 0x24);
  return current != nullptr && Field<std::uint8_t>(current, 0x60) == 0x2B;
}

// A unit action's flag bit (the bitset [ua+30h], its bit count [ua+34h]).
bool FlagBit(const char* unitAction, std::int32_t bit) {
  if (Field<std::uint32_t>(unitAction, 0x34) <= static_cast<std::uint32_t>(bit)) {
    return false;
  }
  return (Field<const std::uint8_t*>(unitAction, 0x30)[bit >> 3] & (1u << (bit & 7))) != 0;
}

// The unit's current tactic: [[unit+5Ch]+44h] holds the proto's tactics (+10h the list, +14h the count), the action
// manager [unit+58h] the index +0A8h (as 0x48A533..0x48A56E read it).
const char* CurrentTactic(const char* unit) {
  const char* manager = Field<const char*>(unit, 0x58);
  const char* proto = Field<const char*>(unit, 0x5C);
  const char* tactics = proto == nullptr ? nullptr : Field<const char*>(proto, 0x44);
  if (manager == nullptr || tactics == nullptr) {
    return nullptr;
  }
  const std::int32_t index = Field<std::int32_t>(manager, 0xA8);
  if (index < 0 || index >= Field<std::int32_t>(tactics, 0x14)) {
    return nullptr;
  }
  return Field<const char* const*>(tactics, 0x10)[index];
}

struct ActionKey {
  std::int32_t proto;
  std::int32_t name;
  auto operator<=>(const ActionKey&) const = default;
};

// Filled while the data loads (a later tag of the same action wins); true retargets, false only logs (a control).
std::map<ActionKey, bool> g_entries;
IdList g_found = {nullptr, 0, 0};  // FUN_004A1C55's output, reused
// One retarget per action per update call: the update goes again from its target read after one.
const char* g_lastAction = nullptr;
std::int32_t g_lastTime = -1;
bool g_log = false;
unsigned g_logLines = 0;
unsigned g_shotLines = 0;
unsigned g_tagLines = 0;
unsigned g_invalidLines = 0;
std::uint32_t g_retargets = 0;
std::uint32_t g_misses = 0;

std::int32_t __stdcall RetargetShotLog(const char* unitAction, std::int32_t rof, uhc::RofRead read);

void SyncGates() {
  bool on = false;
  for (const auto& [key, enabled] : g_entries) {
    on = on || enabled || g_log;
  }
  g_uhcRetargetOn = on ? 1 : 0;
  if (g_log) {
    uhc::SetRofGate(&RetargetShotLog, !g_entries.empty());
  }
}

void ResetForDataLoad(char*) {
  g_entries.clear();
  g_lastAction = nullptr;
  g_lastTime = -1;
  g_logLines = 0;
  g_shotLines = 0;
  g_tagLines = 0;
  g_invalidLines = 0;
  SyncGates();
}

const bool* Find(const char* unitAction) {
  const char* action = Field<const char*>(unitAction, 0x04);
  const char* unit = Field<const char*>(unitAction, 0x10);
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  if (action == nullptr || proto == nullptr) {
    return nullptr;
  }
  const auto found = g_entries.find(ActionKey{Field<std::int32_t>(proto, 0x04), Field<std::int32_t>(action, 0x04)});
  return found == g_entries.end() ? nullptr : &found->second;
}

// "log": each shot of a tagged action (the after-shot ROF read), with its target, so a test shows where the shots went.
std::int32_t __stdcall RetargetShotLog(const char* unitAction, std::int32_t rof, uhc::RofRead read) {
  if ((read != uhc::RofRead::kAfterShot && read != uhc::RofRead::kAttackStart) || g_shotLines >= kMaxShotLines ||
      Find(unitAction) == nullptr) {
    return rof;
  }
  ++g_shotLines;
  const char* world = World();
  const char* unit = Field<const char*>(unitAction, 0x10);
  const std::int32_t targetId = Field<std::int32_t>(unitAction, 0x14);
  const char* target = UnitById(world, targetId);
  if (read == uhc::RofRead::kAttackStart) {
    uhc::Log(L"retargetInAction: %d ms, unit %d: an attack cycle begins (action %p, target %d)", Now(world),
             Field<std::int32_t>(unit, 0x10), unitAction, targetId);
  } else {
    uhc::Log(L"retargetInAction: %d ms, unit %d shot %d of action %p at %d (%hs, %ls, %.0f HP), state %02Xh",
             Now(world), Field<std::int32_t>(unit, 0x10), Field<std::int32_t>(unitAction, 0x68), unitAction, targetId,
             target == nullptr ? "gone" : ProtoName(Field<const char*>(target, 0x5C)),
             target == nullptr ? L"-" : (Alive(target) ? L"alive" : L"dead"),
             target == nullptr ? 0.0 : static_cast<double>(Field<float>(target, 0x64)),
             Field<std::uint8_t>(unitAction, 0x61));
  }
  return rof;
}

// "log": why the candidates of the last search were refused.
struct Why {
  std::int32_t dead = 0;
  std::int32_t type = 0;
  std::int32_t action = 0;
  std::int32_t range = 0;
  std::int32_t unseen = 0;
  std::int32_t lastFit = 0;
  bool power = false;
  float range0 = 0.0f;
} g_why;

// A power-launched attack's test of a candidate: the action's own rates and the relation (see the head comment).
bool PowerFits(const char* action, const char* player, const char* other, std::int32_t relation) {
  const char* otherPlayer = Field<const char*>(other, 0x44);
  if (otherPlayer == nullptr) {
    return false;
  }
  const std::int32_t otherId = Field<std::int32_t>(otherPlayer, 0x00);
  if (kIsAlly(player, otherId)) {
    return false;
  }
  if (relation == 1 && (otherId < 0 || otherId >= 16 || Field<std::int32_t>(player, 0x1D4 + 4 * otherId) != 2)) {
    return false;
  }
  return kRateFor(action, other) > 0.0f;
}

// The new target, or -1.
std::int32_t Search(const char* world, const char* unitAction, const char* unit, std::int32_t lostId, float* distanceOut) {
  const char* tactic = CurrentTactic(unit);
  const char* action = Field<const char*>(unitAction, 0x04);
  const char* player = Field<const char*>(unit, 0x44);
  if (tactic == nullptr || action == nullptr || player == nullptr) {
    return -1;
  }
  const float range = Field<float>(unitAction, 0x24);
  const std::int32_t actionId = Field<std::int32_t>(action, 0x00);
  const std::int32_t playerId = Field<std::int32_t>(player, 0x00);
  const std::int32_t relation = FlagBit(unitAction, kFlagNoRelation) ? 0 : 1;
  const auto inRange = Virtual<InRangeFn>(unit, 0xCC);
  const auto distanceTo = Virtual<DistanceFn>(unit, 0xBC);
  const std::int32_t selfId = Field<std::int32_t>(unit, 0x10);
  const bool power = Field<const char*>(unitAction, 0x6C) != nullptr;  // launched by a power
  const std::int32_t autoType = power ? -1 : Field<std::int32_t>(tactic, 0x174);  // <autoattacktype>, -1 none
  g_why = Why{};
  g_why.range0 = range;
  g_why.power = power;
  g_found.count = 0;
  kUnitsNear(world, reinterpret_cast<const float*>(unit + 0x14), (range > 0.0f ? range : 0.0f) + kSearchSlack, 1,
             &g_found);
  std::int32_t best = -1;
  float bestDistance = 0.0f;
  for (std::int32_t i = 0; g_found.data != nullptr && i < g_found.count; ++i) {
    const std::int32_t id = g_found.data[i];
    if (id == selfId || id == lostId) {
      continue;
    }
    const char* other = UnitById(world, id);
    const char* proto = other == nullptr ? nullptr : Field<const char*>(other, 0x5C);
    if (proto == nullptr || !Alive(other) || Inside(other)) {
      ++g_why.dead;
      continue;
    }
    if (autoType >= 0 && !kProtoIsType(proto, autoType)) {
      ++g_why.type;
      continue;
    }
    if (power) {
      if (!PowerFits(action, player, other, relation)) {
        ++g_why.action;
        continue;
      }
    } else {
      const std::int32_t fits = kAttackFor(tactic, unit, other, 1, relation, 0, 0, range);
      if (fits != actionId) {
        ++g_why.action;
        g_why.lastFit = fits;
        continue;
      }
    }
    if (!inRange(unit, other, range)) {
      ++g_why.range;
      continue;
    }
    if (!kIsSeeable(other, playerId)) {
      ++g_why.unseen;
      continue;
    }
    const float distance = distanceTo(unit, other);
    if (best < 0 || distance < bestDistance || (distance == bestDistance && id < best)) {
      best = id;
      bestDistance = distance;
    }
  }
  *distanceOut = bestDistance;
  return best;
}

}  // namespace

extern "C" {

// From the hook at 0x487838 (the update found no live target), while some action has the tag: 1 when a new target
// was written to [ua+14h].
std::int32_t __stdcall UhcRetargetAction(const char* unitAction) {
  const char* unit = unitAction == nullptr ? nullptr : Field<const char*>(unitAction, 0x10);
  const bool* enabled = unit == nullptr ? nullptr : Find(unitAction);
  const char* world = World();
  if (enabled == nullptr || world == nullptr) {
    return 0;
  }
  const std::int32_t now = Now(world);
  const std::uint8_t state = Field<std::uint8_t>(unitAction, 0x61);
  const std::int32_t lostId = Field<std::int32_t>(unitAction, 0x14);
  const std::int32_t unitId = Field<std::int32_t>(unit, 0x10);
  if (lostId < 0 || state != kStateFiring) {
    return 0;  // a point attack, or not in the attack animation: the stock code
  }
  if (!*enabled) {
    if (g_log && g_logLines < kMaxLogLines) {
      ++g_logLines;
      uhc::Log(L"retargetInAction: %d ms, unit %d (%hs/%ls) lost its target %d in state %02Xh after %d shots: "
               L"<RetargetInAction>0, the stock code", now, unitId, ProtoName(Field<const char*>(unit, 0x5C)),
               ActionName(Field<std::int32_t>(Field<const char*>(unitAction, 0x04), 0x04)), lostId, state,
               Field<std::int32_t>(unitAction, 0x68));
    }
    return 0;
  }
  if (unitAction == g_lastAction && now == g_lastTime) {
    return 0;  // already retargeted in this update: the update's own tests refused the new target
  }
  float distance = 0.0f;
  const std::int32_t found = Search(world, unitAction, unit, lostId, &distance);
  if (found < 0) {
    ++g_misses;
    if (g_log && g_logLines < kMaxLogLines) {
      ++g_logLines;
      wchar_t why[96];
      if (g_why.power) {
        std::swprintf(why, 96, L"without a rate of this power's attack or not an enemy");
      } else {
        std::swprintf(why, 96, L"for another attack (%d)", g_why.lastFit);
      }
      uhc::Log(L"retargetInAction: %d ms, unit %d (%hs) lost its target %d in state %02Xh after %d shots: no other "
               L"target in range, the stock code (%d units around: %d dead or inside, %d not of the auto-attack type, %d "
               L"%ls, %d out of range %.1f, %d unseen)", now, unitId,
               ProtoName(Field<const char*>(unit, 0x5C)), lostId, state, Field<std::int32_t>(unitAction, 0x68),
               g_found.count, g_why.dead, g_why.type, g_why.action, why, g_why.range,
               static_cast<double>(g_why.range0), g_why.unseen);
    }
    return 0;
  }
  *reinterpret_cast<std::int32_t*>(const_cast<char*>(unitAction) + 0x14) = found;
  g_lastAction = unitAction;
  g_lastTime = now;
  ++g_retargets;
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    const char* target = UnitById(world, found);
    uhc::Log(L"retargetInAction: %d ms, unit %d (%hs) lost its target %d in state %02Xh after %d shots: new target %d "
             L"(%hs, %.0f HP) at %.1f m (%u retargets, %u without a target so far)",
             now, unitId, ProtoName(Field<const char*>(unit, 0x5C)), lostId, state,
             Field<std::int32_t>(unitAction, 0x68), found, ProtoName(Field<const char*>(target, 0x5C)),
             static_cast<double>(Field<float>(target, 0x64)), static_cast<double>(distance), g_retargets, g_misses);
  }
  return 1;
}

}  // extern "C"

namespace {

bool ParseSwitch(const wchar_t* text, bool* out) {
  if (text == nullptr) {
    return false;
  }
  while (*text == L' ' || *text == L'\t' || *text == L'\r' || *text == L'\n') {
    ++text;
  }
  wchar_t* end = nullptr;
  const long value = std::wcstol(text, &end, 10);
  while (end != nullptr && (*end == L' ' || *end == L'\t' || *end == L'\r' || *end == L'\n')) {
    ++end;
  }
  if (end == text || end == nullptr || *end != L'\0' || (value != 0 && value != 1)) {
    return false;
  }
  *out = value == 1;
  return true;
}

void ActionTagRead(const uhc::ActionTag& tag) {
  if (_wcsicmp(tag.name, L"RetargetInAction") != 0) {
    return;
  }
  const wchar_t* source = tag.source == uhc::ActionSource::kTactics ? L"tactics" : L"protoy";
  const wchar_t* text = tag.text == nullptr ? L"" : tag.text;
  const ActionKey key{Field<std::int32_t>(tag.proto, 0x04), Field<std::int32_t>(tag.action, 0x04)};
  bool value = false;
  if (key.name < 0 || !ParseSwitch(text, &value)) {
    if (g_invalidLines < 50) {
      ++g_invalidLines;
      uhc::Log(key.name < 0 ? L"retargetInAction: %hs (%ls): <RetargetInAction> before the action's <name>; ignored"
                            : L"retargetInAction: %hs (%ls): <RetargetInAction>%ls</RetargetInAction> is not 0 or 1; "
                              L"ignored",
               ProtoName(tag.proto), source, text);
    }
    return;
  }
  g_entries[key] = value;
  SyncGates();
  if (g_log && g_tagLines < 200) {
    ++g_tagLines;
    uhc::Log(L"retargetInAction: %hs/%ls (%ls): RetargetInAction %d", ProtoName(tag.proto), ActionName(key.name),
             source, value ? 1 : 0);
  }
}

}  // namespace

namespace uhc {

Outcome ApplyRetargetInAction(const Config& config) {
  const Config::Args* args = config.First("retargetInAction");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else {
      Log(L"retargetInAction: unexpected argument %hs (expected: [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll("retargetInAction", {&sites::kRetargetNoTarget, &sites::kRetargetUpdateTarget,
                                        &sites::kUnitsNearPoint, &sites::kUnitIsSeeable, &sites::kRateLookupHead,
                                        &sites::kPlayerIsAlly}) ||
      !OnDatabaseLoad(&ResetForDataLoad) || !AddActionTagHandler(&ActionTagRead) ||
      (g_log && !AddRofFilter(&RetargetShotLog, "retargetInAction"))) {
    return Outcome::kFailed;
  }
  // mov al,[esi+61h] / cmp al,19h (5 B) at 0x487838, the attack update's branch for a target that is gone.
  if (!WriteJmp(sites::kRetargetNoTarget.va, reinterpret_cast<const void*>(&UhcRetargetHook), 5)) {
    return Outcome::kFailed;
  }
  Log(L"retargetInAction: an attack with <RetargetInAction>1 whose target is lost during its attack animation fires "
      L"the rest of its shots at a new target in range%ls (multiplayer unverified)",
      g_log ? L"; tags, shots and retargets logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/retarget_hooks.asm

```asm
; retargetInAction (features/retarget.cpp): the attack update's "no live target" branch. Entered through a jmp written
; over the stock code, left through an explicit jmp to a verified continuation.
.686
.model flat, c
option casemap :none

include common.inc

UhcRetargetAction PROTO STDCALL :DWORD

EXTERNDEF g_uhcRetargetOn:DWORD    ; above 0 while some attack action carries <RetargetInAction>

.data
afterCompare    dd 0048783Dh    ; je 48A40Fh: the stock branch on the compare this hook re-executes
updateTarget    dd 0048A359h    ; mov ecx,[esi+14h]: the update reads its target again

.code

; Replaces mov al,[esi+61h] / cmp al,19h (5 bytes) at 0x487838, in the attack unit action's update FUN_0048A330 (vtable
; 0xB96278 +3Ch), where it goes when its target [esi+14h] is no unit (0x48A3D3, by way of 0x48782F), not alive (vtable
; +A4h, 0x48A3EA) or inside another unit (0x48A3F9, 0x48A409). ESI = the unit action, EBX = 0, the update's saved EDI on
; top of the stack (pushed at 0x48A36A), then ESI, EBX and its two locals. The stock code then waits out the cycle in
; state 19h, sets state 19h from state 1 or 15h (the attack animation), or ends the attack (setState 0Ah).
; UhcRetargetAction decides, for an action with the tag, whether a new target takes the dead one's place; it writes it
; to [esi+14h] and returns 1. Then EDI is popped and the update starts again at its target read 0x48A359, where it
; checks the new target as it does at every update (alive, the attack action for it, range, visibility) and goes on
; with it. Otherwise the stock compare runs, with EAX, ECX and EDX as they came.
UhcRetargetHook PROC
    TRACE_ONCE "retargetInAction (0x487838)"
    cmp g_uhcRetargetOn, 0
    je stock
    push eax
    push ecx
    push edx
    push esi
    call UhcRetargetAction              ; EAX = 1: [esi+14h] is the new target
    test eax, eax
    pop edx
    pop ecx
    pop eax
    jne swapped
stock:
    mov al, byte ptr [esi+61h]
    cmp al, 19h
    jmp afterCompare
swapped:
    pop edi                             ; as at 0x48A359, before the update's push edi
    jmp updateTarget
UhcRetargetHook ENDP

END
```

## handReachCharge and handChargeRetarget

Contract: [handReachCharge and handChargeRetarget](../porting-to-another-dll.md#handreachcharge-and-handchargeretarget).

Sites: `AttackUpdateEpilogue` `0x48A728` (7 B), `UnitIsSeeable` `0x48A9EF` (59 B), `HandStateZero` `0x48D8A6` (14 B), `UnitsNearPoint` `0x4A1C55` (248 B), `HandStrikeStart` `0x4A859B` (11 B), `HandApproachRange` `0x4B2B89` (13 B).

### src/features/handcharge.cpp

```cpp
// handReachCharge [threshold] [approach] [log]: a hand attack whose max range is above threshold (default 2.5 m) walks
// in to its min range, or to approach (default 1.75 m, the stock hand reach) when it has none, instead of stopping at
// its max range; a rider that is inside its max range but no longer advancing (less than 0.5 m in 0.5 s of game time,
// blocked by the riders in front) strikes from where it stands.
//
// handChargeRetarget [log]: a hand attacker that is out of range and has not advanced for 1 s of game time switches to
// the nearest enemy that still has room around it.
//
// Stock (docs/engine-symbols.md, "Hand attack approach and the charge queue"): the attack unit action (vtable
// 0xB96278) copies its max range to [ua+24h] and its min range to [ua+28h] when it starts (0x4B3188..0x4B319A). Its
// setState(0) (case 0x4B2B07) creates a child Move to the target (0x4B7474 / 0x4B3770) whose tolerance is the max
// range, loaded at 0x4B2B89; the move stops the unit as soon as it is inside it (0x48B6AA -> 0x48C2F1). The update's
// state 0 (case 0x48D878) strikes when the target is in range (vtable +CCh with [ua+24h], BL, decided at 0x48D8A6).
// So every rider stops at exactly its max range (in game: 3.99 m for a 4 m lancer), the first rank fills that ring,
// and the riders behind it have no spot inside their range. The target choice 0x489ECC is per attacker and target:
// it never counts the allies already on a target (REA), so a blocked rider keeps a target it cannot reach.
//
// A hand attack is a tactics action with <handlogic>1: bit 9 of its flag bytes [action+64h] (set at 0x5FACB3 by the
// tactics parser), the bit the update itself tests before its hand-only re-order 0x48CBE3 (0x48D8C2).
//
// Two hooks (hooks/handcharge_hooks.asm): 0x4B2B89 replaces the approach tolerance (handReachCharge), 0x48D8A6 decides
// in state 0 (both keys). Both read only simulation state: the unit's position, its target, the game time
// [world+108h]. The progress record of each attack lives in this DLL, keyed by the unit action; after a load it starts
// again, the same way on every machine.
#include <windows.h>

#include <cmath>
#include <cstdarg>
#include <cstring>
#include <cwchar>
#include <iterator>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <unordered_map>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"

extern "C" {
void UhcHandApproachHook();    // hooks/handcharge_hooks.asm
void UhcHandStateZeroHook();
std::int32_t g_uhcHandReachOn = 0;
std::int32_t g_uhcHandStateZeroOn = 0;
}

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world
constexpr std::int32_t kHandLogicBit = 9;          // [action+64h], <handlogic>1
constexpr std::int32_t kFlagNoRelation = 0x0D;     // unit action flag the update tests before 0x489ECC (0x48A4D9)
constexpr float kSqrt2 = 1.41421356f;
constexpr std::int32_t kReachWindowMs = 500;       // handReachCharge: "no longer advancing" window
constexpr float kReachMinProgress = 0.5f;          // metres in that window
constexpr std::int32_t kRetargetWindowMs = 1000;   // handChargeRetarget: blocked this long
constexpr float kRetargetMinProgress = 0.5f;
constexpr float kRetargetSearch = 12.0f;           // metres (engine distance) to the new target, at most
constexpr float kCrowdSearch = 20.0f;              // radius of the query that counts the allies on each candidate
constexpr unsigned kMaxLogLines = 3000;

struct IdList {
  std::int32_t* data;
  std::int32_t count;
  std::int32_t capacity;
};

using UnitsNearFn = std::int32_t(__thiscall*)(const char* world, const float* point, float radius, char precise,
                                             IdList* out);
using AttackForFn = std::int32_t(__thiscall*)(const char* tactic, const char* attacker, const char* target,
                                              std::int32_t a3, std::int32_t a4, std::int32_t a5, std::int32_t a6,
                                              float range);
using SeeableFn = bool(__thiscall*)(const char* unit, std::int32_t player);
using AliveFn = bool(__thiscall*)(const char* unit);
using DistanceFn = float(__thiscall*)(const char* unit, const char* target);
using SetStateFn = void(__thiscall*)(char* unitAction, std::int32_t state);

const auto kUnitsNear = reinterpret_cast<UnitsNearFn>(0x004A1C55);
const auto kAttackFor = reinterpret_cast<AttackForFn>(0x00489ECC);
const auto kIsSeeable = reinterpret_cast<SeeableFn>(0x0048A9EF);

template <typename T>
T Field(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

template <typename Fn>
Fn Virtual(const char* object, std::uint32_t slot) {
  return reinterpret_cast<Fn>(Field<const void* const*>(object, 0)[slot / 4]);
}

const char* World() {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  return game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
}

std::int32_t Now(const char* world) { return Field<std::int32_t>(world, 0x108); }

const char* UnitById(const char* world, std::int32_t id) {
  if (world == nullptr || id < 0 || (id & 0x3FFFF) >= Field<std::int32_t>(world, 0x10)) {
    return nullptr;
  }
  const char* unit = Field<const char* const*>(world, 0x0C)[id & 0x3FFFF];
  return unit != nullptr && Field<std::int32_t>(unit, 0x10) == id ? unit : nullptr;
}

const char* ProtoName(const char* unit) {
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name != nullptr ? name : "?";
}

std::int32_t PlayerId(const char* unit) {
  const char* player = Field<const char*>(unit, 0x44);
  return player == nullptr ? -1 : Field<std::int32_t>(player, 0x00);
}

// Bit `bit` of a bitset whose bytes are at [obj+bytes] and whose bit count is at [obj+count].
bool Bit(const char* obj, std::uint32_t bytes, std::uint32_t count, std::int32_t bit) {
  if (Field<std::uint32_t>(obj, count) <= static_cast<std::uint32_t>(bit)) {
    return false;
  }
  return (Field<const std::uint8_t*>(obj, bytes)[bit >> 3] & (1u << (bit & 7))) != 0;
}

bool IsHandAttack(const char* unitAction) {
  const char* action = Field<const char*>(unitAction, 0x04);
  return action != nullptr && Bit(action, 0x64, 0x68, kHandLogicBit);
}

float Radius(const char* unit) {
  const char* proto = Field<const char*>(unit, 0x5C);
  if (proto == nullptr) {
    return 0.5f;
  }
  const float x = Field<float>(proto, 0x88);
  const float z = Field<float>(proto, 0x8C);
  return x > z ? x : z;
}

float PlanarDistance(float x0, float z0, float x1, float z1) {
  return std::sqrt((x1 - x0) * (x1 - x0) + (z1 - z0) * (z1 - z0));
}

// The unit's current tactic (as retarget.cpp reads it, 0x48A533..0x48A56E).
const char* CurrentTactic(const char* unit) {
  const char* manager = Field<const char*>(unit, 0x58);
  const char* proto = Field<const char*>(unit, 0x5C);
  const char* tactics = proto == nullptr ? nullptr : Field<const char*>(proto, 0x44);
  if (manager == nullptr || tactics == nullptr) {
    return nullptr;
  }
  const std::int32_t index = Field<std::int32_t>(manager, 0xA8);
  if (index < 0 || index >= Field<std::int32_t>(tactics, 0x14)) {
    return nullptr;
  }
  return Field<const char* const*>(tactics, 0x10)[index];
}

// --- configuration and counters ---------------------------------------------------------------------------------

bool g_reach = false;
bool g_retarget = false;
float g_threshold = 2.5f;
float g_approach = 1.75f;
bool g_reachLog = false;
bool g_retargetLog = false;
unsigned g_logLines = 0;
std::uint32_t g_approaches = 0;
std::uint32_t g_blockedStrikes = 0;
std::uint32_t g_retargets = 0;

// Progress of one attack: where its unit stood at the start of the current window.
struct Track {
  std::int32_t unit = -1;
  std::int32_t target = -1;
  std::int32_t start = 0;
  std::int32_t last = 0;
  float x = 0.0f;
  float z = 0.0f;
  bool inRange = false;
  float distance = 0.0f;  // handChargeRetarget: the engine distance to the target at the start of the window
};
std::unordered_map<const char*, Track> g_tracks;
std::int32_t g_lastPrune = 0;
IdList g_found = {nullptr, 0, 0};

void Prune(std::int32_t now) {
  if (now - g_lastPrune < 5000 && g_tracks.size() < 4096) {
    return;
  }
  g_lastPrune = now;
  for (auto it = g_tracks.begin(); it != g_tracks.end();) {
    it = now - it->second.last > 3000 || now < it->second.last ? g_tracks.erase(it) : std::next(it);
  }
}

// True when the unit made less than minProgress metres in the last window (the window then starts again). A new
// target, a change between in range and out of range, or a gap of more than a second starts a new record.
bool Stalled(const char* unitAction, const char* unit, std::int32_t target, bool inRange, std::int32_t now,
             std::int32_t windowMs, float minProgress) {
  Track& t = g_tracks[unitAction];
  const std::int32_t unitId = Field<std::int32_t>(unit, 0x10);
  const float x = Field<float>(unit, 0x14);
  const float z = Field<float>(unit, 0x1C);
  if (t.unit != unitId || t.target != target || t.inRange != inRange || now - t.last > 1000 || now < t.last) {
    t = Track{unitId, target, now, now, x, z, inRange};
    return false;
  }
  t.last = now;
  if (now - t.start < windowMs) {
    return false;
  }
  const bool stalled = PlanarDistance(t.x, t.z, x, z) < minProgress;
  t.start = now;
  t.x = x;
  t.z = z;
  return stalled;
}

// handChargeRetarget: true when the rider got less than minProgress metres closer to its target (whichever target it
// has at each end: the game itself switches a blocked rider's target every second or so) over the last window. Only a
// new unit, a change between in range and out of range, or a gap of more than a second starts a new record.
bool NotCloser(const char* unitAction, const char* unit, bool inRange, float distance, std::int32_t now,
               std::int32_t windowMs, float minProgress) {
  Track& t = g_tracks[unitAction];
  const std::int32_t unitId = Field<std::int32_t>(unit, 0x10);
  if (t.unit != unitId || t.inRange != inRange || now - t.last > 1000 || now < t.last) {
    t = Track{};
    t.unit = unitId;
    t.start = now;
    t.last = now;
    t.inRange = inRange;
    t.distance = distance;
    return false;
  }
  t.last = now;
  if (now - t.start < windowMs) {
    return false;
  }
  const bool blocked = t.distance - distance < minProgress;
  t.start = now;
  t.distance = distance;
  return blocked;
}

// The distance a long hand attack walks in to (engine distance: centre to centre minus both radii x sqrt 2).
float ApproachOf(const char* unitAction) {
  const float maxRange = Field<float>(unitAction, 0x24);
  const float minRange = Field<float>(unitAction, 0x28);
  float approach = minRange > 0.0f ? minRange : g_approach;
  return approach < maxRange ? approach : maxRange;
}

bool IsLongHand(const char* unitAction) {
  return IsHandAttack(unitAction) && Field<float>(unitAction, 0x24) > g_threshold;
}

void LogLine(const wchar_t* format, ...) {
  if (g_logLines >= kMaxLogLines) {
    return;
  }
  ++g_logLines;
  wchar_t line[512];
  va_list args;
  va_start(args, format);
  _vsnwprintf_s(line, _countof(line), _TRUNCATE, format, args);
  va_end(args);
  uhc::Log(L"%ls", line);
}

// handChargeRetarget: the nearest enemy (engine distance at most kRetargetSearch) that this attack would take, that the
// player sees, and that has fewer allied attackers on it than fit in half the ring at the attacker's reach. -1: none.
std::int32_t FindRoomyTarget(const char* world, const char* unitAction, const char* unit, std::int32_t current,
                             bool* currentHasRoom, std::int32_t* crowdOut) {
  const char* tactic = CurrentTactic(unit);
  const char* action = Field<const char*>(unitAction, 0x04);
  if (tactic == nullptr || action == nullptr) {
    return -1;
  }
  const float range = Field<float>(unitAction, 0x24);
  const float reach = g_reach && IsLongHand(unitAction) ? ApproachOf(unitAction) : range;
  const std::int32_t actionId = Field<std::int32_t>(action, 0x00);
  const std::int32_t player = PlayerId(unit);
  const std::int32_t relation = Bit(unitAction, 0x30, 0x34, kFlagNoRelation) ? 0 : 1;
  const std::int32_t selfId = Field<std::int32_t>(unit, 0x10);
  const float myRadius = Radius(unit);
  const auto distanceTo = Virtual<DistanceFn>(unit, 0xBC);
  g_found.count = 0;
  kUnitsNear(world, reinterpret_cast<const float*>(unit + 0x14), kCrowdSearch, 1, &g_found);
  // Allied attackers on each unit around (their current action an attack, its target [ua+14h]).
  std::unordered_map<std::int32_t, std::int32_t> crowd;
  for (std::int32_t i = 0; g_found.data != nullptr && i < g_found.count; ++i) {
    const char* other = UnitById(world, g_found.data[i]);
    if (other == nullptr || g_found.data[i] == selfId || PlayerId(other) != player) {
      continue;
    }
    const char* manager = Field<const char*>(other, 0x58);
    const char* cur = manager == nullptr ? nullptr : Field<const char*>(manager, 0x24);
    if (cur == nullptr) {
      continue;
    }
    const std::uint8_t type = Field<std::uint8_t>(cur, 0x60);
    if (type != 0x04 && type != 0x0F) {
      continue;
    }
    // An occupant: an ally whose attack is on that unit and that stands within its own reach of it (plus 0.5 m), not
    // one still on its way or roaming around the fight.
    const std::int32_t on = Field<std::int32_t>(cur, 0x14);
    const char* onUnit = UnitById(world, on);
    if (onUnit == nullptr) {
      continue;
    }
    const float reachOf = Field<float>(cur, 0x24);
    if (Virtual<DistanceFn>(other, 0xBC)(other, onUnit) <= reachOf + 0.5f) {
      ++crowd[on];
    }
  }
  auto room = [&](const char* target) {
    const float ring = (Radius(target) + myRadius) * kSqrt2 + reach;
    const float slot = 2.0f * myRadius * kSqrt2;
    std::int32_t capacity = static_cast<std::int32_t>(3.14159265f * ring / slot);  // half the ring
    if (capacity < 1) {
      capacity = 1;
    }
    const auto found = crowd.find(Field<std::int32_t>(target, 0x10));
    return found == crowd.end() || found->second < capacity;
  };
  const char* currentUnit = UnitById(world, current);
  *currentHasRoom = currentUnit != nullptr && room(currentUnit);
  std::int32_t best = -1;
  float bestDistance = 0.0f;
  for (std::int32_t i = 0; g_found.data != nullptr && i < g_found.count; ++i) {
    const std::int32_t id = g_found.data[i];
    if (id == selfId || id == current) {
      continue;
    }
    const char* other = UnitById(world, id);
    if (other == nullptr || Field<const char*>(other, 0x5C) == nullptr || PlayerId(other) == player ||
        !Virtual<AliveFn>(other, 0xA4)(other)) {
      continue;
    }
    const float distance = distanceTo(unit, other);
    if (distance > kRetargetSearch || (best >= 0 && distance >= bestDistance)) {
      continue;
    }
    if (kAttackFor(tactic, unit, other, 1, relation, 0, 0, range) != actionId || !kIsSeeable(other, player) ||
        !room(other)) {
      continue;
    }
    best = id;
    bestDistance = distance;
  }
  const auto found = best < 0 ? crowd.end() : crowd.find(best);
  *crowdOut = found == crowd.end() ? 0 : found->second;
  return best;
}

}  // namespace

extern "C" {

// From the hook at 0x4B2B89 (setState(0)): the tolerance of the approach Move, as the bits of a float.
std::uint32_t __stdcall UhcHandApproachRange(const char* unitAction) {
  float tolerance = Field<float>(unitAction, 0x24);
  if (Field<std::int32_t>(unitAction, 0x14) >= 0 && IsLongHand(unitAction)) {
    const float approach = ApproachOf(unitAction);
    if (approach < tolerance) {
      if (g_reachLog) {
        const char* unit = Field<const char*>(unitAction, 0x10);
        const char* world = World();
        LogLine(L"handReachCharge: %d ms, unit %d (%hs) approaches target %d to %.2f m instead of its max range %.2f",
                world == nullptr ? 0 : Now(world), unit == nullptr ? -1 : Field<std::int32_t>(unit, 0x10),
                ProtoName(unit), Field<std::int32_t>(unitAction, 0x14), static_cast<double>(approach),
                static_cast<double>(tolerance));
      }
      tolerance = approach;
      ++g_approaches;
    }
  }
  std::uint32_t bits;
  static_assert(sizeof(bits) == sizeof(tolerance));
  memcpy(&bits, &tolerance, sizeof(bits));
  return bits;
}

// From the hook at 0x48D8A6 (the update's state 0). 0: the stock decision; 1: strike now; 2: end this update.
std::int32_t __stdcall UhcHandStateZero(char* unitAction, std::int32_t inRange) {
  const std::int32_t target = Field<std::int32_t>(unitAction, 0x14);
  const char* unit = Field<const char*>(unitAction, 0x10);
  const char* world = World();
  if (target < 0 || unit == nullptr || world == nullptr || !IsHandAttack(unitAction)) {
    return 0;
  }
  const std::int32_t now = Now(world);
  Prune(now);
  const char* targetUnit = UnitById(world, target);
  if (targetUnit == nullptr) {
    return 0;
  }
  if (inRange != 0) {
    if (!g_reach || !IsLongHand(unitAction)) {
      return 0;
    }
    const float approach = ApproachOf(unitAction);
    const float distance = Virtual<DistanceFn>(unit, 0xBC)(unit, targetUnit);
    if (distance <= approach + 0.05f) {
      return 0;  // walked in: strike (stock)
    }
    if (!Stalled(unitAction, unit, target, true, now, kReachWindowMs, kReachMinProgress)) {
      return 2;  // inside the max range, still walking in
    }
    ++g_blockedStrikes;
    if (g_reachLog) {
      LogLine(L"handReachCharge: %d ms, unit %d (%hs) blocked at %.2f m from target %d (approach %.2f, max %.2f): "
              L"strikes from there (%u so far)", now, Field<std::int32_t>(unit, 0x10), ProtoName(unit),
              static_cast<double>(distance), target, static_cast<double>(approach),
              static_cast<double>(Field<float>(unitAction, 0x24)), g_blockedStrikes);
    }
    g_tracks.erase(unitAction);
    return 1;
  }
  if (!g_retarget) {
    return 0;
  }
  const float currentDistance = Virtual<DistanceFn>(unit, 0xBC)(unit, targetUnit);
  if (!NotCloser(unitAction, unit, false, currentDistance, now, kRetargetWindowMs, kRetargetMinProgress)) {
    return 0;
  }
  bool currentHasRoom = false;
  std::int32_t crowd = 0;
  const std::int32_t found = FindRoomyTarget(world, unitAction, unit, target, &currentHasRoom, &crowd);
  if (found < 0) {
    return 0;
  }
  const char* newTarget = UnitById(world, found);
  const auto distanceTo = Virtual<DistanceFn>(unit, 0xBC);
  const float newDistance = distanceTo(unit, newTarget);
  const float oldDistance = distanceTo(unit, targetUnit);
  if (currentHasRoom && oldDistance <= newDistance) {
    return 0;  // the current target is nearer and has room: keep it
  }
  *reinterpret_cast<std::int32_t*>(unitAction + 0x14) = found;
  g_tracks.erase(unitAction);
  ++g_retargets;
  if (g_retargetLog) {
    LogLine(L"handChargeRetarget: %d ms, unit %d (%hs) blocked %.2f m from target %d (%ls): new target %d (%hs) at "
            L"%.2f m with %d allies on it (%u so far)", now, Field<std::int32_t>(unit, 0x10), ProtoName(unit),
            static_cast<double>(oldDistance), target, currentHasRoom ? L"room left" : L"full", found,
            ProtoName(newTarget), static_cast<double>(newDistance), crowd, g_retargets);
  }
  Virtual<SetStateFn>(unitAction, 0x34)(unitAction, 0);  // a new approach Move to the new target
  return 2;
}

}  // extern "C"

namespace {

bool g_stateZeroHooked = false;

bool HookStateZero(const char* feature) {
  if (g_stateZeroHooked) {
    return true;
  }
  if (!uhc::VerifyAll(feature, {&uhc::sites::kHandStateZero, &uhc::sites::kHandStrikeStart,
                                &uhc::sites::kAttackUpdateEpilogue, &uhc::sites::kUnitsNearPoint,
                                &uhc::sites::kUnitIsSeeable}) ||
      !uhc::WriteJmp(uhc::sites::kHandStateZero.va, reinterpret_cast<const void*>(&UhcHandStateZeroHook), 9)) {
    return false;
  }
  g_stateZeroHooked = true;
  return true;
}

bool ParseNumber(const std::string& text, float* out) {
  char* end = nullptr;
  const float value = std::strtof(text.c_str(), &end);
  if (end == text.c_str() || *end != '\0' || !(value >= 0.0f) || value > 100.0f) {
    return false;
  }
  *out = value;
  return true;
}

}  // namespace

namespace uhc {

Outcome ApplyHandReachCharge(const Config& config) {
  const Config::Args* args = config.First("handReachCharge");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  int numbers = 0;
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_reachLog = true;
      continue;
    }
    float value = 0.0f;
    if (numbers >= 2 || !ParseNumber(arg, &value)) {
      Log(L"handReachCharge: unexpected argument %hs (expected: [threshold] [approach] [log]); feature not applied",
          arg.c_str());
      return Outcome::kFailed;
    }
    (numbers++ == 0 ? g_threshold : g_approach) = value;
  }
  if (!VerifyAll("handReachCharge", {&sites::kHandApproachRange}) || !HookStateZero("handReachCharge") ||
      !WriteJmp(sites::kHandApproachRange.va, reinterpret_cast<const void*>(&UhcHandApproachHook), 7)) {
    return Outcome::kFailed;
  }
  g_reach = true;
  g_uhcHandReachOn = 1;
  g_uhcHandStateZeroOn = 1;
  Log(L"handReachCharge: a hand attack with a max range above %.2f m walks in to its min range, or to %.2f m, and "
      L"strikes from where it stands when blocked inside its max range%ls (multiplayer unverified)",
      static_cast<double>(g_threshold), static_cast<double>(g_approach), g_reachLog ? L"; logged" : L"");
  return Outcome::kApplied;
}

Outcome ApplyHandChargeRetarget(const Config& config) {
  const Config::Args* args = config.First("handChargeRetarget");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") != 0) {
      Log(L"handChargeRetarget: unexpected argument %hs (expected: [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
    g_retargetLog = true;
  }
  if (!HookStateZero("handChargeRetarget")) {
    return Outcome::kFailed;
  }
  g_retarget = true;
  g_uhcHandStateZeroOn = 1;
  Log(L"handChargeRetarget: a hand attacker out of range that has not advanced for 1 s switches to the nearest enemy "
      L"with room around it%ls (multiplayer unverified)", g_retargetLog ? L"; logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/handcharge_hooks.asm

```asm
; handReachCharge and handChargeRetarget (features/handcharge.cpp). Entered through jmps written over the stock code,
; left through explicit jmps to verified continuations.
.686
.model flat, c
option casemap :none

include common.inc

UhcHandApproachRange PROTO STDCALL :DWORD
UhcHandStateZero PROTO STDCALL :DWORD, :DWORD

EXTERNDEF g_uhcHandReachOn:DWORD     ; above 0 while handReachCharge is applied
EXTERNDEF g_uhcHandStateZeroOn:DWORD ; above 0 while either key is applied

.data
approachNext    dd 004B2B90h    ; jle 4B7602h, on the flags of cmp [esi+50h],0 at 0x4B2B85
notInRange      dd 0048D8AFh    ; mov ecx,[esi+4]: the stock path for a target out of range
strikeStart     dd 004A859Bh    ; the stock path for a target in range: the strike starts
updateEnd       dd 0048A728h    ; pop edi / pop esi / pop ebx / add esp,8 / ret: the update's epilogue

.code

; Replaces mov edx,[esi+24h] / mov [esp+0Ch],edx (7 bytes) at 0x4B2B89, in the attack unit action's setState(0)
; (vtable 0xB96278 +34h, case 0x4B2B07). ESI = the unit action; [esp+0Ch] (a local) is the tolerance of the approach
; Move that 0x4B7474 or 0x4B3770 creates next, stock the attack's max range [esi+24h]. UhcHandApproachRange returns
; the tolerance to use (the bits of a float): [esi+24h], or the approach distance of a long hand attack. The flags of
; cmp [esi+50h],0 (0x4B2B85) are kept for the jle at 0x4B2B90; EAX and ECX are kept, EDX is the tolerance, as stock.
UhcHandApproachHook PROC
    TRACE_ONCE "handReachCharge approach (0x4B2B89)"
    pushfd
    cmp g_uhcHandReachOn, 0
    je stock
    push eax
    push ecx
    push esi
    call UhcHandApproachRange
    mov edx, eax
    pop ecx
    pop eax
    popfd
    mov dword ptr [esp+0Ch], edx
    jmp approachNext
stock:
    popfd
    mov edx, dword ptr [esi+24h]
    mov dword ptr [esp+0Ch], edx
    jmp approachNext
UhcHandApproachHook ENDP

; Replaces cmp bl,1 / je 4A859Bh (9 bytes) at 0x48D8A6, in the attack update FUN_0048A330's state 0 (case 0x48D878).
; ESI = the unit action, BL = 1 when the target is in range (vtable +CCh with [esi+24h], 0x48A5C8). UhcHandStateZero
; returns 0 for the stock decision, 1 to strike now (0x4A859B), 2 to end this update (0x48A728: keep walking, or a new
; target was set and the approach restarted). EAX, ECX and EDX are free here: every continuation loads them first.
UhcHandStateZeroHook PROC
    TRACE_ONCE "handReachCharge / handChargeRetarget state 0 (0x48D8A6)"
    cmp g_uhcHandStateZeroOn, 0
    je stock
    movzx eax, bl
    push eax
    push esi
    call UhcHandStateZero
    cmp eax, 1
    je strike
    cmp eax, 2
    je finish
stock:
    cmp bl, 1
    je strike
    jmp notInRange
strike:
    jmp strikeStart
finish:
    jmp updateEnd
UhcHandStateZeroHook ENDP

END
```

## powerShots

Contract: [powerShots](../porting-to-another-dll.md#powershots).

Besides the core helpers, it needs: [`actiontags.h`](helpers.md#action-tags), [`unittypes.h`](helpers.md#extra-abstract-unit-types).

Sites: `PowerShotsNoShot` `0x48CF7B` (13 B), `PowerShotsGate` `0x48EA3D` (101 B), `PowerShotsFire` `0x48F7F1` (8 B), `PowerShotsReady` `0x4B7766` (13 B).

### src/features/powershots.cpp

```cpp
// powerShots [log]: an attack launched by a power (an ability such as an explorer's sharpshooter shot) whose action
// carries <PowerShots>N</PowerShots> fires a shot at each Attack tag of its animation, up to N shots a use, instead of
// one.
//
// Stock: a power-launched attack keeps its power use at [ua+6Ch] (the ability record at [use+1Ch]). At each Attack
// tag of its animation (the event handler 0x48CED0, event 5 -> 0x48F739, state 1), the shot path 0x48F7E4 sends it to
// 0x48EA3D, which asks the power manager [world+56Ch] whether the power is ready (0x6EDB7E(unit ID, record, ...)) and
// goes on at 0x4B7766: ready, the shot (0x48F7F1); not ready, no shot (0x48CF7B). The first shot starts the power's
// recharge, so every later tag of the same use gets "not ready": [O, hardware breakpoints in game] the three Attack
// tags of an explorer's power animation, 210 ms apart, fired one shot; 0x6EDB7E answered 1, 0, 0.
//
// The hook (hooks/powershots_hooks.asm, at 0x4B7766) keeps the stock answer when the power is ready. When it is not,
// UhcPowerShotsAllow lets the tag fire for an action with the tag, in state 1, that has fired at least one shot of
// this use (so the first shot of a use is always the stock, ready one) and fewer than N ([ua+68h], the unit action's
// shot count, 0 at each use). The shot then goes through the stock path, so retargetInAction, numberOfShots' ROF
// filters and the projectile launch see it as any other shot.
#include <windows.h>

#include <compare>
#include <cstdint>
#include <cwchar>
#include <map>

#include "../actiontags.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../unittypes.h"

extern "C" {
void UhcPowerShotsHook();  // hooks/powershots_hooks.asm
// Above 0 while some action carries <PowerShots> above 1: the hook asks UhcPowerShotsAllow only then.
std::int32_t g_uhcPowerShotsOn = 0;
}

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +140h database
constexpr std::uint8_t kStateFiring = 0x01;        // the attack animation: its Attack tags fire
constexpr std::int32_t kMaxShots = 50;
constexpr unsigned kMaxLogLines = 300;

template <typename T>
T Field(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

const char* Game() { return *reinterpret_cast<const char* const*>(kGameGlobal); }

std::int32_t Now() {
  const char* game = Game();
  const char* world = game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
  return world == nullptr ? 0 : Field<std::int32_t>(world, 0x108);
}

const char* ProtoName(const char* proto) {
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name != nullptr ? name : "?";
}

struct ActionKey {
  std::int32_t proto;
  std::int32_t name;
  auto operator<=>(const ActionKey&) const = default;
};

std::map<ActionKey, std::int32_t> g_shots;  // filled while the data loads; a later tag of the same action wins
bool g_log = false;
unsigned g_logLines = 0;
unsigned g_tagLines = 0;
unsigned g_invalidLines = 0;

void SyncGate() {
  bool on = false;
  for (const auto& [key, shots] : g_shots) {
    on = on || shots > 1;
  }
  g_uhcPowerShotsOn = on ? 1 : 0;
}

void ResetForDataLoad(char*) {
  g_shots.clear();
  g_logLines = 0;
  g_tagLines = 0;
  g_invalidLines = 0;
  SyncGate();
}

bool ParseShots(const wchar_t* text, std::int32_t* out) {
  if (text == nullptr) {
    return false;
  }
  while (*text == L' ' || *text == L'\t' || *text == L'\r' || *text == L'\n') {
    ++text;
  }
  wchar_t* end = nullptr;
  const long value = std::wcstol(text, &end, 10);
  while (end != nullptr && (*end == L' ' || *end == L'\t' || *end == L'\r' || *end == L'\n')) {
    ++end;
  }
  if (end == text || end == nullptr || *end != L'\0' || value < 1 || value > kMaxShots) {
    return false;
  }
  *out = static_cast<std::int32_t>(value);
  return true;
}

void ActionTagRead(const uhc::ActionTag& tag) {
  if (_wcsicmp(tag.name, L"PowerShots") != 0) {
    return;
  }
  const wchar_t* source = tag.source == uhc::ActionSource::kTactics ? L"tactics" : L"protoy";
  const wchar_t* text = tag.text == nullptr ? L"" : tag.text;
  const ActionKey key{Field<std::int32_t>(tag.proto, 0x04), Field<std::int32_t>(tag.action, 0x04)};
  std::int32_t shots = 0;
  if (key.name < 0 || !ParseShots(text, &shots)) {
    if (g_invalidLines < 50) {
      ++g_invalidLines;
      uhc::Log(key.name < 0 ? L"powerShots: %hs (%ls): <PowerShots> before the action's <name>; ignored"
                            : L"powerShots: %hs (%ls): <PowerShots>%ls</PowerShots> is not a whole number from 1 to 50; "
                              L"ignored",
               ProtoName(tag.proto), source, text);
    }
    return;
  }
  g_shots[key] = shots;
  SyncGate();
  if (g_log && g_tagLines < 200) {
    ++g_tagLines;
    uhc::Log(L"powerShots: %hs, action name %d (%ls): PowerShots %d", ProtoName(tag.proto), key.name, source, shots);
  }
}

}  // namespace

extern "C" {

// From the hook at 0x4B7766, when the power manager answered "not ready" for an Attack tag of a power-launched attack
// (EBP = the unit action): 1 to fire the shot anyway.
std::int32_t __stdcall UhcPowerShotsAllow(const char* unitAction) {
  const char* unit = unitAction == nullptr ? nullptr : Field<const char*>(unitAction, 0x10);
  const char* action = unitAction == nullptr ? nullptr : Field<const char*>(unitAction, 0x04);
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  if (proto == nullptr || action == nullptr || Field<const char*>(unitAction, 0x6C) == nullptr) {
    return 0;
  }
  const auto found = g_shots.find(ActionKey{Field<std::int32_t>(proto, 0x04), Field<std::int32_t>(action, 0x04)});
  if (found == g_shots.end()) {
    return 0;
  }
  const std::int32_t fired = Field<std::int32_t>(unitAction, 0x68);
  const std::uint8_t state = Field<std::uint8_t>(unitAction, 0x61);
  const bool allow = state == kStateFiring && fired >= 1 && fired < found->second;
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    uhc::Log(L"powerShots: %d ms, unit %d (%hs): the power is recharging; Attack tag after %d of %d shots in state "
             L"%02Xh at target %d: %ls",
             Now(), Field<std::int32_t>(unit, 0x10), ProtoName(proto), fired, found->second, state,
             Field<std::int32_t>(unitAction, 0x14), allow ? L"fires" : L"no shot (stock)");
  }
  return allow ? 1 : 0;
}

}  // extern "C"

namespace uhc {

Outcome ApplyPowerShots(const Config& config) {
  const Config::Args* args = config.First("powerShots");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else {
      Log(L"powerShots: unexpected argument %hs (expected: [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll("powerShots", {&sites::kPowerShotsGate, &sites::kPowerShotsReady, &sites::kPowerShotsNoShot,
                                &sites::kPowerShotsFire}) ||
      !OnDatabaseLoad(&ResetForDataLoad) || !AddActionTagHandler(&ActionTagRead)) {
    return Outcome::kFailed;
  }
  // test al,al / jne 48F7F1h (8 B) at 0x4B7766, where an Attack tag of a power-launched attack goes on with the power
  // manager's answer.
  if (!WriteJmp(sites::kPowerShotsReady.va, reinterpret_cast<const void*>(&UhcPowerShotsHook), 8)) {
    return Outcome::kFailed;
  }
  Log(L"powerShots: an attack launched by a power whose action has <PowerShots>N fires a shot at each Attack tag of "
      L"its animation, up to N a use%ls (multiplayer unverified)",
      g_log ? L"; tags and shots logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/powershots_hooks.asm

```asm
; powerShots (features/powershots.cpp): the power check of an Attack tag of a power-launched attack. Entered through a
; jmp written over the stock code, left through an explicit jmp to a verified continuation.
.686
.model flat, c
option casemap :none

include common.inc

UhcPowerShotsAllow PROTO STDCALL :DWORD

EXTERNDEF g_uhcPowerShotsOn:DWORD   ; above 0 while some action carries <PowerShots> above 1

.data
fireShot        dd 0048F7F1h    ; mov ecx,[ebp+4]: the shot's path (the stock jne target)
noShot          dd 0048CF7Bh    ; pop edi ... ret 4: the event handler's exit without a shot (the stock jmp target)

.code

; Replaces test al,al / jne 48F7F1h (8 bytes) at 0x4B7766, reached only by the jmp at 0x48EA9D after the power
; manager's 0x6EDB7E answered whether the power of this attack ([ebp+6Ch], its record [+1Ch]) is ready. AL = that
; answer, EBP = the attack unit action, EBX = 0, ESI = the record; the event handler FUN_0048CED0's frame is intact.
; Ready: the shot, as stock. Not ready: UhcPowerShotsAllow decides (EAX, ECX and EDX saved); 1 = the shot, else the
; stock exit without one. Both continuations are the stock targets of the two replaced branches.
UhcPowerShotsHook PROC
    TRACE_ONCE "powerShots (0x4B7766)"
    test al, al
    jne fire
    cmp g_uhcPowerShotsOn, 0
    je stock
    push eax
    push ecx
    push edx
    push ebp
    call UhcPowerShotsAllow             ; EAX = 1: fire this tag
    test eax, eax
    pop edx
    pop ecx
    pop eax
    jne fire
stock:
    jmp noShot
fire:
    jmp fireShot
UhcPowerShotsHook ENDP

END
```

## attackTargetLock

Contract: [attackTargetLock](../porting-to-another-dll.md#attacktargetlock).

Besides the core helpers, it needs: [`actiontags.h`](helpers.md#action-tags), [`unittypes.h`](helpers.md#extra-abstract-unit-types).

Sites: `AttackChoiceCompare` `0x48A585` (10 B), `AttackInRange` `0x48A5CD` (8 B), `TurretAttackWait` `0x48BFC7` (21 B), `AttackChoiceOther` `0x4E5346` (7 B).

### src/features/targetlock.cpp

```cpp
// attackTargetLock [log]: an attack whose action carries <TargetLock>M</TargetLock> holds on to its target once it has
// begun: while it waits for its next shot and while its attack animation runs up to the shot, a target up to M metres
// past the attack's range counts as in range. Farther than that, or out of the player's sight, the attack is dropped.
//
// Stock: the attack unit action's update FUN_0048A330 asks for the attack the tactic would use on the target now
// (0x48A570) and, when it is another one, orders that one instead (0x48A587 -> 0x4E5346); then it asks whether the
// target is in range (vtable +CCh with [ua+24h], at 0x48A5C8, the answer in BL) and whether the player sees it
// (0x48A605, else state 0Fh), and switches on the state [ua+61h]:
//   - 1, the attack animation: flag 15h is set when it begins (0x48D41E) and cleared by its first Attack tag, the shot
//     (0x48F739). While it is set, no range is asked: the shot goes off at any distance. After it, a target out of
//     range sends the unit walking (0x48BFC7, setState(0)).
//   - 0Ch and 15h, the wait for the next shot (the idle or the reload animation): out of range, setState(0) as well
//     (0x4E6CE3, 0x4F6FAC). The unit has to walk back into range before it begins again.
// In a game: a target walking away dropped the attack in the wait and after the shot, never in the run-up to the shot;
// there the attack was dropped by sight, and by a target that came so close that the tactic picked the hand attack.
//
// Two hooks (hooks/targetlock_hooks.asm), both for a tagged action only:
//   - 0x48A5CD, with the range answer "no": in states 1, 0Ch and 15h the same range function is asked again with
//     [ua+24h] + M, and its "yes" takes the place of the "no". In state 1 before the shot, a "no" there too ends the
//     attack through the stock setState(0), which stock would not do: M is the limit of the lock.
//   - 0x48A585, when the tactic would now use another attack: in state 1 before the shot, the attack goes on as it is.
//     The answer "no attack at all" (a target no longer an enemy) comes before it, at 0x48A578, and stays stock.
// State 0 (the walk into range) and the sight test are stock, so the lock starts only in range. A dead target, a new
// order and a stun replace or end the unit action before or outside these two places. The shot is the stock one: it is
// aimed when it is launched, at where the target then is.
//
// Everything read here is part of the simulation (the unit action, the positions, the data), and nothing is kept.
#include <windows.h>

#include <compare>
#include <cstdint>
#include <cwchar>
#include <map>

#include "../actiontags.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../unittypes.h"

extern "C" {
void UhcTargetLockRangeHook();   // hooks/targetlock_hooks.asm
void UhcTargetLockAttackHook();  // hooks/targetlock_hooks.asm
// Above 0 while some action carries <TargetLock>: the hooks ask the functions below only then.
std::int32_t g_uhcTargetLockOn = 0;
}

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world
constexpr std::uint8_t kStateAttack = 0x01;        // the attack animation
constexpr std::uint8_t kStateWait = 0x0C;          // the wait for the next shot, idle animation
constexpr std::uint8_t kStateReload = 0x15;        // the same, reload animation
constexpr std::int32_t kFlagBeforeShot = 0x15;     // set when the attack animation begins, cleared by its first shot
constexpr float kDefaultMargin = 4.0f;
constexpr float kMaxMargin = 100.0f;
constexpr unsigned kMaxLogLines = 400;

template <typename T>
T Field(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

std::int32_t Now() {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  const char* world = game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
  return world == nullptr ? 0 : Field<std::int32_t>(world, 0x108);
}

const char* ProtoName(const char* proto) {
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name != nullptr ? name : "?";
}

struct ActionKey {
  std::int32_t proto;
  std::int32_t name;
  auto operator<=>(const ActionKey&) const = default;
};

std::map<ActionKey, float> g_margins;  // filled while the data loads; a later tag of the same action wins
bool g_log = false;
unsigned g_logLines = 0;
unsigned g_tagLines = 0;
unsigned g_invalidLines = 0;
std::map<std::int32_t, std::uint32_t> g_lastLine;  // log only: unit -> what its last line said

void ResetForDataLoad(char*) {
  g_margins.clear();
  g_lastLine.clear();
  g_logLines = 0;
  g_tagLines = 0;
  g_invalidLines = 0;
  g_uhcTargetLockOn = 0;
}

bool IsSpace(wchar_t c) { return c == L' ' || c == L'\t' || c == L'\r' || c == L'\n'; }

// Metres from 0 to 100; an empty tag is the default.
bool ParseMargin(const wchar_t* text, float* out) {
  while (text != nullptr && IsSpace(*text)) {
    ++text;
  }
  if (text == nullptr || *text == L'\0') {
    *out = kDefaultMargin;
    return true;
  }
  wchar_t* end = nullptr;
  const double value = std::wcstod(text, &end);
  if (end == text) {
    return false;
  }
  while (IsSpace(*end)) {
    ++end;
  }
  if (*end != L'\0' || !(value >= 0.0 && value <= kMaxMargin)) {
    return false;
  }
  *out = static_cast<float>(value);
  return true;
}

void ActionTagRead(const uhc::ActionTag& tag) {
  if (_wcsicmp(tag.name, L"TargetLock") != 0) {
    return;
  }
  const wchar_t* source = tag.source == uhc::ActionSource::kTactics ? L"tactics" : L"protoy";
  const ActionKey key{Field<std::int32_t>(tag.proto, 0x04), Field<std::int32_t>(tag.action, 0x04)};
  float margin = 0.0f;
  if (key.name < 0 || !ParseMargin(tag.text, &margin)) {
    if (g_invalidLines < 50) {
      ++g_invalidLines;
      uhc::Log(key.name < 0 ? L"attackTargetLock: %hs (%ls): <TargetLock> before the action's <name>; ignored"
                            : L"attackTargetLock: %hs (%ls): <TargetLock>%ls</TargetLock> is not a number of metres "
                              L"from 0 to 100; ignored",
               ProtoName(tag.proto), source, tag.text == nullptr ? L"" : tag.text);
    }
    return;
  }
  g_margins[key] = margin;
  g_uhcTargetLockOn = 1;
  if (g_log && g_tagLines < 200) {
    ++g_tagLines;
    uhc::Log(L"attackTargetLock: %hs, action name %d (%ls): TargetLock %.2f", ProtoName(tag.proto), key.name, source,
             margin);
  }
}

// The margin of the unit action's attack, or below 0 without the tag.
float MarginOf(const char* unitAction) {
  const char* unit = Field<const char*>(unitAction, 0x10);
  const char* action = Field<const char*>(unitAction, 0x04);
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  if (proto == nullptr || action == nullptr) {
    return -1.0f;
  }
  const auto found = g_margins.find(ActionKey{Field<std::int32_t>(proto, 0x04), Field<std::int32_t>(action, 0x04)});
  return found == g_margins.end() ? -1.0f : found->second;
}

// The attack animation runs and has not fired yet.
bool BeforeShot(const char* unitAction) {
  if (Field<std::uint8_t>(unitAction, 0x61) != kStateAttack ||
      Field<std::uint32_t>(unitAction, 0x34) <= static_cast<std::uint32_t>(kFlagBeforeShot)) {
    return false;
  }
  const std::uint8_t* bits = Field<const std::uint8_t*>(unitAction, 0x30);
  return (bits[kFlagBeforeShot >> 3] >> (kFlagBeforeShot & 7) & 1) != 0;
}

enum class Said : std::uint32_t { kHeldWait = 1, kHeldAttack, kDropped, kKept };

// One line per unit, attack and kind of answer, as the hooks run at every update.
void LogAnswer(const char* unitAction, const char* target, float margin, Said said) {
  const char* unit = Field<const char*>(unitAction, 0x10);
  const std::int32_t id = Field<std::int32_t>(unit, 0x10);
  const std::uint32_t what = Field<std::uint32_t>(unitAction, 0x78) * 8 + static_cast<std::uint32_t>(said);
  if (g_logLines >= kMaxLogLines || g_lastLine[id] == what) {
    return;
  }
  g_lastLine[id] = what;
  ++g_logLines;
  using DistanceFn = float(__thiscall*)(const char* unit, const char* target);
  const float distance = reinterpret_cast<DistanceFn>(Field<const void* const*>(unit, 0)[0xBC / 4])(unit, target);
  uhc::Log(L"attackTargetLock: %d ms, unit %d (%hs), target %d at %.1f, range %.1f + %.1f: %ls", Now(), id,
           ProtoName(Field<const char*>(unit, 0x5C)), Field<std::int32_t>(target, 0x10), distance,
           Field<float>(unitAction, 0x24), margin,
           said == Said::kHeldWait     ? L"held while it waits for the next shot"
           : said == Said::kHeldAttack ? L"held during the attack animation"
           : said == Said::kKept       ? L"the attack under way goes on, though the tactic would now use another"
                                       : L"too far, the attack is dropped before its shot");
}

}  // namespace

extern "C" {

// From the hook at 0x48A5CD, when the target is out of the attack's range: 0 = out of range, as stock; 1 = as in range;
// 2 = end the attack (setState(0)).
std::int32_t __stdcall UhcTargetLockRange(const char* unitAction, const char* target) {
  const std::uint8_t state = Field<std::uint8_t>(unitAction, 0x61);
  if (target == nullptr || (state != kStateAttack && state != kStateWait && state != kStateReload)) {
    return 0;
  }
  const float margin = MarginOf(unitAction);
  if (margin < 0.0f) {
    return 0;
  }
  const char* unit = Field<const char*>(unitAction, 0x10);
  using InRangeFn = bool(__thiscall*)(const char* unit, const char* target, float range);
  const auto inRange = reinterpret_cast<InRangeFn>(Field<const void* const*>(unit, 0)[0xCC / 4]);
  const bool beforeShot = BeforeShot(unitAction);
  const bool held = inRange(unit, target, Field<float>(unitAction, 0x24) + margin);
  if (g_log && (held || beforeShot)) {
    LogAnswer(unitAction, target, margin,
              !held ? Said::kDropped : state == kStateAttack ? Said::kHeldAttack : Said::kHeldWait);
  }
  return held ? 1 : beforeShot ? 2 : 0;
}

// From the hook at 0x48A585, when the tactic would now use another attack on the target: 1 to go on with this one.
std::int32_t __stdcall UhcTargetLockKeepAttack(const char* unitAction, const char* target) {
  if (target == nullptr || !BeforeShot(unitAction)) {
    return 0;
  }
  const float margin = MarginOf(unitAction);
  if (margin < 0.0f) {
    return 0;
  }
  if (g_log) {
    LogAnswer(unitAction, target, margin, Said::kKept);
  }
  return 1;
}

}  // extern "C"

namespace uhc {

Outcome ApplyAttackTargetLock(const Config& config) {
  const Config::Args* args = config.First("attackTargetLock");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else {
      Log(L"attackTargetLock: unexpected argument %hs (expected: [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll("attackTargetLock", {&sites::kAttackChoiceCompare, &sites::kAttackChoiceOther,
                                      &sites::kAttackInRange, &sites::kTurretAttackWait}) ||
      !OnDatabaseLoad(&ResetForDataLoad) || !AddActionTagHandler(&ActionTagRead)) {
    return Outcome::kFailed;
  }
  // cmp eax,[ecx] / jne 4E5346h (8 B) at 0x48A585; cmp dword ptr [esi+34h],1 / mov bl,al (6 B) at 0x48A5CD.
  if (!WriteJmp(sites::kAttackChoiceCompare.va, reinterpret_cast<const void*>(&UhcTargetLockAttackHook), 8) ||
      !WriteJmp(sites::kAttackInRange.va, reinterpret_cast<const void*>(&UhcTargetLockRangeHook), 6)) {
    return Outcome::kFailed;
  }
  Log(L"attackTargetLock: an attack whose action has <TargetLock>M keeps its target up to M metres past its range "
      L"while it waits for its next shot and prepares it%ls (multiplayer unverified)",
      g_log ? L"; tags and locks logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/targetlock_hooks.asm

```asm
; attackTargetLock (features/targetlock.cpp): two decisions of the attack update FUN_0048A330. Entered through a jmp
; written over the stock code, left through an explicit jmp to a verified continuation.
.686
.model flat, c
option casemap :none

include common.inc

UhcTargetLockRange PROTO STDCALL :DWORD, :DWORD
UhcTargetLockKeepAttack PROTO STDCALL :DWORD, :DWORD

EXTERNDEF g_uhcTargetLockOn:DWORD   ; above 0 while some action carries <TargetLock>

.data
attackGoesOn    dd 0048A58Dh    ; cmp edi,ebx: the update goes on with this attack
otherAttack     dd 004E5346h    ; the stock jne target: the order for the other attack
afterRange      dd 0048A5D3h    ; jbe 48A5E7h, on the flags of the compare the hook re-executes
dropAttack      dd 0048BFC7h    ; setState(0), then the update's epilogue

.code

; Replaces cmp eax,[ecx] / jne 4E5346h (8 bytes) at 0x48A585, in the attack update (vtable 0xB96278 +3Ch). EAX = the
; name index of the attack the tactic would use on the target now (0 or more), ECX = the action under way [esi+4],
; ESI = the unit action, EDI = the target unit, EBX = 0. The same attack goes on at 0x48A58D. For another one,
; UhcTargetLockKeepAttack decides (EAX, ECX and EDX saved): 1 = go on with the attack under way, else the stock order.
UhcTargetLockAttackHook PROC
    TRACE_ONCE "attackTargetLock (0x48A585)"
    cmp eax, dword ptr [ecx]
    je same
    cmp g_uhcTargetLockOn, 0
    je stock
    push eax
    push ecx
    push edx
    push edi
    push esi
    call UhcTargetLockKeepAttack        ; EAX = 1: keep the attack
    test eax, eax
    pop edx
    pop ecx
    pop eax
    jne same
stock:
    jmp otherAttack
same:
    jmp attackGoesOn
UhcTargetLockAttackHook ENDP

; Replaces cmp dword ptr [esi+34h],1 / mov bl,al (6 bytes) at 0x48A5CD, after the range question (vtable +CCh of the
; unit, with the attack's range [esi+24h]); the jmp at 0x48A7C7 lands on its head. AL = in range, ESI = the unit
; action, EDI = the target unit or 0. The update keeps the answer in BL and goes on at 0x48A5D3, which reads nothing
; but the flags of the compare; EAX, ECX and EDX are loaded again before they are read (0x48A5D5..0x48A5E7). For a "no",
; UhcTargetLockRange decides: 1 = BL says in range, 2 = the attack ends through the stock setState(0) at 0x48BFC7,
; which leaves with the update's own frame, as at its other uses; else stock.
UhcTargetLockRangeHook PROC
    TRACE_ONCE "attackTargetLock (0x48A5CD)"
    mov bl, al
    test al, al
    jne stock
    cmp g_uhcTargetLockOn, 0
    je stock
    push edi
    push esi
    call UhcTargetLockRange             ; EAX = 0, 1 or 2
    cmp eax, 2
    je drop
    mov bl, al
stock:
    cmp dword ptr [esi+34h], 1
    jmp afterRange
drop:
    jmp dropAttack
UhcTargetLockRangeHook ENDP

END
```

## turretArc

Contract: [turretArc](../porting-to-another-dll.md#turretarc).

Besides the core helpers, it needs: [`unittypes.h`](helpers.md#extra-abstract-unit-types), [`worldtick.h`](helpers.md#world-tick).

Sites: `TurretAttackState` `0x48A65A` (13 B), `TurretFaceHead` `0x48AA9F` (14 B), `TurretAttackWait` `0x48BFC7` (21 B), `TurretLaunchStart` `0x4995D5` (13 B).

### src/attackactions.h

```cpp
// Recognising an attack unit action without its vtable.
//
// The game's attack unit actions (factory types 4 HandAttack, 0Ah, 0Fh RangedAttack and 28h: one class, stock vtable
// 0xB96278) carry their factory type in the byte [action+60h], as every unit action does. Another UHC.dll may give
// them a vtable of its own: beside another UHC.dll a fort's attack had the vtable 0x52B69F34, in that DLL
// (2026-11-30), so a test of 0xB96278 misses every attack there. Test the type byte instead.
#pragma once

#include <cstdint>

namespace uhc {

inline bool IsAttackAction(const void* action) {
  if (action == nullptr) {
    return false;
  }
  const std::uint8_t type = static_cast<const std::uint8_t*>(action)[0x60];
  return type == 0x04 || type == 0x0A || type == 0x0F || type == 0x28;
}

}  // namespace uhc
```

### src/grannyhooks.h

```cpp
// The game's Granny pose sampling, owned here for every key that needs it: the IAT slot 0xB847AC of
// granny2!GrannySampleModelAnimations (an import bound at load time, no delay load). Every pose the game builds
// goes through it: the four sample sites (0x40768B, the bone frame getter's path that attachments and tags read;
// 0x4DB727; 0xADCC34 and 0xADCE4F, the draw) each sample a model instance [visual+24h] into the shared local pose
// [[0xC67318]+8] and then build its world pose from it (GrannyBuildWorldPose). An observer sees the local pose
// between the two and may change bones in it: what it writes shows in the draw and in every bone a later read takes.
// One owner, so two keys never write the slot twice.
#pragma once

namespace uhc {

// After the stock sampling of `modelInstance`'s bones [first, first + count) into `localPose` (granny_local_pose*).
using GrannySampleObserver = void (*)(void* modelInstance, int first, int count, void* localPose);

// Adds an observer, in kFeatures order. The first one points the IAT slot at the wrapper. False (logged with `who`)
// if the slot does not point at granny2.dll's GrannySampleModelAnimations (another DLL changed it).
bool AddGrannySampleObserver(GrannySampleObserver observer, const char* who);

// granny2.dll's export `name` (e.g. "_GrannyGetLocalPoseTransform@8"), or nullptr (logged with `who`).
void* GrannyExport(const char* name, const char* who);

}  // namespace uhc
```

### src/grannyhooks.cpp

```cpp
#include "grannyhooks.h"

#include <windows.h>

#include <cstdint>

#include "log.h"
#include "patch.h"

namespace uhc {
namespace {

// IAT slot of granny2!GrannySampleModelAnimations (docs/engine-symbols.md, "Turrets, facing and the Granny pose"). It
// holds a runtime address, so it is checked against GetProcAddress instead of generated/sites.h.
constexpr std::uint32_t kSlot = 0x00B847AC;
constexpr int kMaxObservers = 4;

using SampleFn = void(__stdcall*)(void* modelInstance, int first, int count, void* localPose);

SampleFn g_stock = nullptr;
bool g_wrapped = false;
GrannySampleObserver g_observers[kMaxObservers] = {};
int g_observerCount = 0;

std::uint32_t Address(const void* p) { return static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(p)); }

void __stdcall SampleHook(void* modelInstance, int first, int count, void* localPose) {
  g_stock(modelInstance, first, count, localPose);
  for (int i = 0; i < g_observerCount; ++i) {
    g_observers[i](modelInstance, first, count, localPose);
  }
}

}  // namespace

void* GrannyExport(const char* name, const char* who) {
  HMODULE granny = GetModuleHandleW(L"granny2.dll");
  void* p = granny != nullptr ? reinterpret_cast<void*>(GetProcAddress(granny, name)) : nullptr;
  if (p == nullptr) {
    Log(L"%hs: granny2.dll has no %hs", who, name);
  }
  return p;
}

bool AddGrannySampleObserver(GrannySampleObserver observer, const char* who) {
  if (g_observerCount == kMaxObservers) {
    Log(L"%hs: too many Granny sample observers", who);
    return false;
  }
  if (!g_wrapped) {
    void* real = GrannyExport("_GrannySampleModelAnimations@16", who);
    if (real == nullptr || *reinterpret_cast<void* const*>(kSlot) != real) {
      Log(L"%hs: IAT slot 0x%08X does not point at granny2!GrannySampleModelAnimations", who, kSlot);
      return false;
    }
    g_stock = reinterpret_cast<SampleFn>(real);
    if (!WriteDword(kSlot, Address(reinterpret_cast<void*>(&SampleHook)))) {
      return false;
    }
    g_wrapped = true;
  }
  g_observers[g_observerCount++] = observer;
  return true;
}

}  // namespace uhc
```

### src/features/turretarc.cpp

```cpp
// turretArc <Proto> <aim file> [<Proto> <aim file> ...] [log]: a unit whose attack has a turret turns its gun toward
// what it fires at, on the gun's mount, and keeps its body still while the target is inside the turret's arc; outside
// it, the unit turns as before and the gun comes back to the middle as it does.
//
// The data: the attack action's stock <Turret> tag, which the game parses and never reads (docs/engine-symbols.md,
// "Turrets, facing and the Granny pose"): <Turret tracking="always" maxTurnAnglePerSecond="240">90</Turret>. The
// number is the arc each side of ahead, in degrees ([action+94h]); maxTurnAnglePerSecond, the gun's turn rate on
// screen ([action+98h], radians a second); tracking="always" (bit 25 of the action's flags) is required. The aim file
// (tools: aoe3-blender-tools make_gun_camel.py) names the gun's yaw bone and the model's turret bone, gives the turret's
// pivot in the model's space, and holds the gunner's bones at every yaw for the clips he works the gun in.
//
// The simulation, from game state only (the same on every machine, nothing kept between updates):
// - the facing: the head of FUN_0048AA9F (the unit turns to face a point; the attack update calls it every update):
//   with the turret, a point within the arc of the unit's forward [unit+20h] keeps the body still (the stock function
//   is skipped and returns 1, as it does). The attack never waits for the facing (no tolerance), so it fires as before.
//   An aim file of version 2 gives the gun's rest yaw (where its clips show it, e.g. +90: square to a camel's spine);
//   the arc is then about that yaw, and a point beyond it turns the unit until the point sits at the rest yaw (the
//   stock turn gets the point turned by minus that yaw, while the attack is the unit's current action).
// - the shot's start: FUN_00499422 at 0x4995D5 (every way of placing a shot's start meets there): the start turns about
//   the turret's pivot by the gun's yaw, the angle to the aim point clamped to the arc, so shots leave the turned muzzle.
//
// On screen (grannyhooks.h, after the game samples a model's pose): the gun's yaw bone and the model's turret bone
// (which carries the launch point and the muzzle flash) turn by the shown yaw less the rest yaw (the clips show the rest),
// the shown yaw following the game's yaw at the turn rate and going back to the rest yaw (0 before version 2 of the aim
// file) half a second after the unit last aimed, or as soon as the gun or the gunner plays a clip
// named for a reload, a death or a deploy (the gunner's new magazine comes to where the hopper is at rest, a corpse
// shows the gun at rest, and the gunner holds the reins while the camel lies down or rises); the gunner's bones take
// the aim table's pose for the clip and time the model plays, between the two nearest yaws.
//
// A turn beyond the arc (an arc about a rest yaw that is not ahead): the simulation turns the unit at its TurnRate (at
// once for a camel), but the model shows the turn at the aim file's pace (its TURN section, else 0.3 s to rise, 90
// degrees a second, 0.3 s to settle): the model's root bone is turned back by the difference, and the TURN section's
// poses lift the body and step its feet round (the planted feet turned back by the angle turned in the step, in the
// model's space), the gunner stepping with it; the gun rests meanwhile. The attack is held until the turn has settled:
// at the attack update's state switch 0x48A65A, in state 1, the update leaves through the stock wait of a slow turner
// (0x48BFC7: back to state 0). The turn is simulation state (unit ID, game time, the facing's numbers), the same on every
// machine; a saved game does not keep a turn under way.
#include <windows.h>

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "../attackactions.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../grannyhooks.h"
#include "../log.h"
#include "../patch.h"
#include "../unittypes.h"
#include "../worldtick.h"

extern "C" {
void UhcTurretFaceHook();    // hooks/turretarc_hooks.asm
void UhcTurretLaunchHook();  // hooks/turretarc_hooks.asm
void UhcTurretStateHook();   // hooks/turretarc_hooks.asm
std::int32_t g_uhcTurretOn = 0;
std::int32_t g_uhcTurnCount = 0;  // turns beyond the arc under way: the attack state hook calls in only above 0
}

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;
constexpr float kPi = 3.14159265358979f;
constexpr std::int32_t kAimHoldMs = 500;      // game time a shown yaw is kept after the last aim, then it goes home
constexpr float kDefaultRate = 240.0f;        // degrees a second, when the tag gives none
constexpr int kMaxChain = 16;
constexpr double kSettleSeconds = 0.20;       // a step under way when the gun comes to rest finishes in this time

template <typename T>
T Field(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

const char* World() {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  return game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
}

std::int32_t Now(const char* world) { return world == nullptr ? 0 : Field<std::int32_t>(world, 0x108); }

const char* UnitById(const char* world, std::int32_t id) {
  if (world == nullptr || id < 0 || (id & 0x3FFFF) >= Field<std::int32_t>(world, 0x10)) {
    return nullptr;
  }
  const char* unit = Field<const char* const*>(world, 0x0C)[id & 0x3FFFF];
  return unit != nullptr && Field<std::int32_t>(unit, 0x10) == id ? unit : nullptr;
}

// ----- the aim files

struct Clip {
  float length = 0.0f;
  int frames = 0;
  std::vector<float> data;  // [frame][yaw][bone][7]: position, rotation (x, y, z, w)
};

struct AimFile {
  std::string proto;
  std::wstring path;
  std::string gunBone, turretBone;
  float pivot[3] = {};
  float muzzle[3] = {};
  float home = 0.0f;        // version 2: the gun's rest yaw, where its clips show it (degrees, the unit's right +)
  std::vector<float> yaws;
  std::vector<std::string> bones;
  std::map<std::string, Clip> clips;
  // optional, after the clips (a gunner on foot): "BAND", the yaw bands in which a foot is in the air (for the log);
  // "SETL", per clip his pose once the step under way has finished, the gun having turned toward a growing yaw [0]
  // or a shrinking one [1]: shown when the gun comes to rest, so no foot is left in the air
  std::vector<std::pair<float, float>> bands;
  std::map<std::string, std::pair<Clip, Clip>> settled;
  // optional, "TURN": the body's turn beyond the arc on the spot (the deployed camel rises, steps round and settles):
  // its pace, and per part (the body's model, the gunner's) the bones' local poses risen and stepping, for a turn
  // toward a growing heading [0] or a shrinking one [1], at `phases` points of one step (the planted feet turned
  // back in the model's space by the step's angle, so they stay put while the model turns on)
  struct TurnPart {
    std::vector<std::string> bones;
    std::vector<float> data;  // [dir 2][phase][bone][7]
    std::vector<float> rise;  // optional "RISE" after TURN: [dir 2][k][bone][7], the pose at lift (k + 1) / riseSteps
  };
  int riseSteps = 0;          // 0: the rise and the settling blend the clip's pose straight to the step's
  bool hasTurn = false;
  float turnStep = 30.0f;     // degrees of turn per step (a step: both diagonal pairs once)
  float turnRise = 0.3f;      // seconds
  float turnSettle = 0.3f;    // seconds
  float turnRate = 90.0f;     // degrees a second
  int turnPhases = 0;
  TurnPart turnBody, turnGunner;
  // optional, "WALK" (after TURN and RISE): the deployed unit walking slowly (its tactic's speed). While the unit moves
  // the body rises through the part's rise poses and steps by the way gone (a point every stride / points of it), the
  // gunner walks beside it and the gun's parts (the zamburak's linstock in his hand) follow; when it stops they settle.
  // Shown only while one of `walkClips` plays (the deployed idle, the shot, the reload).
  struct WalkPart {
    std::vector<std::string> bones;
    std::vector<float> data;  // [point][bone][7]
    std::vector<float> rise;  // [k][bone][7]: the pose at lift (k + 1) / walkK
  };
  bool hasWalk = false;
  float walkStride = 1.4f;    // model units the ground runs back in one cycle
  float walkRise = 0.45f;     // seconds
  float walkSettle = 0.45f;   // seconds
  float walkRate = 120.0f;    // degrees a second the shown heading follows a new course while deployed
  float walkFrom = 0.6f;      // rising, the step shows from this lift on (the legs unfold first)
  int walkPoints = 0;
  int walkK = 0;
  std::vector<std::string> walkClips;  // lower case
  WalkPart walkBody, walkGunner, walkGun;
  // the yaws the aim file covers (degrees): the gun turns no farther than its table goes
  float lowest() const { return yaws.empty() ? 0.0f : yaws.front(); }
  float highest() const { return yaws.empty() ? 0.0f : yaws.back(); }
};

std::vector<AimFile> g_aims;
bool g_log = false;
unsigned g_logLines = 0;
constexpr unsigned kMaxLogLines = 400;

bool ReadAim(AimFile& aim) {
  FILE* f = nullptr;
  if (_wfopen_s(&f, aim.path.c_str(), L"rb") != 0 || f == nullptr) {
    uhc::Log(L"turretArc: cannot open %ls", aim.path.c_str());
    return false;
  }
  std::vector<unsigned char> b;
  unsigned char buf[65536];
  std::size_t n;
  while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) {
    b.insert(b.end(), buf, buf + n);
  }
  std::fclose(f);
  std::size_t at = 0;
  auto need = [&](std::size_t k) { return at + k <= b.size(); };
  auto u32 = [&]() { std::uint32_t v; std::memcpy(&v, &b[at], 4); at += 4; return v; };
  auto f32 = [&]() { float v; std::memcpy(&v, &b[at], 4); at += 4; return v; };
  auto str = [&](std::size_t len) {
    std::string s(reinterpret_cast<const char*>(&b[at]), strnlen(reinterpret_cast<const char*>(&b[at]), len));
    at += len;
    return s;
  };
  if (!need(8 + 64 + 24 + 4) || std::memcmp(b.data(), "UHCA", 4) != 0) {
    uhc::Log(L"turretArc: %ls is not an aim file", aim.path.c_str());
    return false;
  }
  at = 4;
  const std::uint32_t version = u32();
  if (version != 1 && version != 2) {
    uhc::Log(L"turretArc: %ls: unknown version", aim.path.c_str());
    return false;
  }
  aim.gunBone = str(32);
  aim.turretBone = str(32);
  for (float& p : aim.pivot) {
    p = f32();
  }
  for (float& p : aim.muzzle) {
    p = f32();
  }
  if (version >= 2) {
    if (!need(4)) {
      return false;
    }
    aim.home = f32();
  }
  const std::uint32_t nyaw = u32();
  if (nyaw < 2 || nyaw > 64 || !need(4 * nyaw + 4)) {
    return false;
  }
  for (std::uint32_t i = 0; i < nyaw; ++i) {
    aim.yaws.push_back(f32());
  }
  const std::uint32_t nbones = u32();
  if (nbones > 256 || !need(32 * nbones + 4)) {
    return false;
  }
  for (std::uint32_t i = 0; i < nbones; ++i) {
    aim.bones.push_back(str(32));
  }
  auto readClip = [&](Clip& clip) {
    clip.length = f32();
    clip.frames = static_cast<int>(u32());
    const std::size_t floats = static_cast<std::size_t>(clip.frames) * nyaw * nbones * 7;
    if (clip.frames < 2 || clip.frames > 100000 || !need(floats * 4)) {
      return false;
    }
    clip.data.resize(floats);
    std::memcpy(clip.data.data(), &b[at], floats * 4);
    at += floats * 4;
    return true;
  };
  auto copyFrames = [&](Clip& to, const Clip& like) {
    const std::size_t floats = static_cast<std::size_t>(like.frames) * nyaw * nbones * 7;
    if (!need(floats * 4)) {
      return false;
    }
    to.length = like.length;
    to.frames = like.frames;
    to.data.resize(floats);
    std::memcpy(to.data.data(), &b[at], floats * 4);
    at += floats * 4;
    return true;
  };
  if (!need(4)) {
    return false;
  }
  const std::uint32_t nclips = u32();
  for (std::uint32_t c = 0; c < nclips; ++c) {
    if (!need(64 + 8)) {
      return false;
    }
    std::string name = str(64);
    Clip clip;
    if (!readClip(clip)) {
      return false;
    }
    aim.clips[name] = std::move(clip);
  }
  // the optional sections
  while (need(8)) {
    if (std::memcmp(&b[at], "TURN", 4) == 0) {
      at += 4;
      if (!need(24) || u32() != 1) {
        return false;
      }
      aim.turnStep = f32();
      aim.turnRise = f32();
      aim.turnSettle = f32();
      aim.turnRate = f32();
      const std::uint32_t phases = u32();
      if (phases < 2 || phases > 256 || !(aim.turnStep > 0.0f) || !(aim.turnRate > 0.0f) || aim.turnRise < 0.0f ||
          aim.turnSettle < 0.0f || aim.turnRise > 5.0f || aim.turnSettle > 5.0f) {
        return false;
      }
      aim.turnPhases = static_cast<int>(phases);
      for (AimFile::TurnPart* part : {&aim.turnBody, &aim.turnGunner}) {
        if (!need(4)) {
          return false;
        }
        const std::uint32_t nb = u32();
        if (nb > 256 || !need(32 * nb)) {
          return false;
        }
        for (std::uint32_t i = 0; i < nb; ++i) {
          part->bones.push_back(str(32));
        }
        const std::size_t floats = 2u * phases * nb * 7u;
        if (!need(floats * 4)) {
          return false;
        }
        part->data.resize(floats);
        std::memcpy(part->data.data(), &b[at], floats * 4);
        at += floats * 4;
      }
      aim.hasTurn = true;
      continue;
    }
    if (std::memcmp(&b[at], "RISE", 4) == 0) {
      at += 4;
      if (!aim.hasTurn || !need(8) || u32() != 2) {  // version 2: a table per way (the gunner faces his path)
        return false;
      }
      const std::uint32_t k = u32();
      if (k < 1 || k > 256) {
        return false;
      }
      for (AimFile::TurnPart* part : {&aim.turnBody, &aim.turnGunner}) {
        const std::size_t floats = 2u * static_cast<std::size_t>(k) * part->bones.size() * 7u;
        if (!need(floats * 4)) {
          return false;
        }
        part->rise.resize(floats);
        std::memcpy(part->rise.data(), &b[at], floats * 4);
        at += floats * 4;
      }
      aim.riseSteps = static_cast<int>(k);
      continue;
    }
    if (std::memcmp(&b[at], "WALK", 4) == 0) {
      at += 4;
      if (!need(36) || u32() != 1) {
        return false;
      }
      aim.walkStride = f32();
      aim.walkRise = f32();
      aim.walkSettle = f32();
      aim.walkRate = f32();
      aim.walkFrom = f32();
      const std::uint32_t points = u32(), k = u32(), nwalk = u32();
      if (points < 2 || points > 256 || k < 1 || k > 256 || nwalk > 64 || !(aim.walkStride > 0.0f) ||
          !(aim.walkRate > 0.0f) || aim.walkRise < 0.0f || aim.walkSettle < 0.0f || aim.walkRise > 5.0f ||
          aim.walkSettle > 5.0f || !(aim.walkFrom >= 0.0f && aim.walkFrom < 1.0f) || !need(64 * nwalk)) {
        return false;
      }
      for (std::uint32_t i = 0; i < nwalk; ++i) {
        std::string c = str(64);
        for (char& ch : c) {
          ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        }
        aim.walkClips.push_back(std::move(c));
      }
      for (AimFile::WalkPart* part : {&aim.walkBody, &aim.walkGunner, &aim.walkGun}) {
        if (!need(4)) {
          return false;
        }
        const std::uint32_t nb = u32();
        if (nb > 256 || !need(32 * nb)) {
          return false;
        }
        for (std::uint32_t i = 0; i < nb; ++i) {
          part->bones.push_back(str(32));
        }
        const std::size_t floats = static_cast<std::size_t>(points) * nb * 7u, rf = static_cast<std::size_t>(k) * nb * 7u;
        if (!need((floats + rf) * 4)) {
          return false;
        }
        part->data.resize(floats);
        std::memcpy(part->data.data(), &b[at], floats * 4);
        at += floats * 4;
        part->rise.resize(rf);
        std::memcpy(part->rise.data(), &b[at], rf * 4);
        at += rf * 4;
      }
      aim.walkPoints = static_cast<int>(points);
      aim.walkK = static_cast<int>(k);
      aim.hasWalk = true;
      continue;
    }
    const bool band = std::memcmp(&b[at], "BAND", 4) == 0, setl = std::memcmp(&b[at], "SETL", 4) == 0;
    if (!band && !setl) {
      break;
    }
    at += 4;
    const std::uint32_t count = u32();
    if (count > 256) {
      return false;
    }
    for (std::uint32_t i = 0; i < count; ++i) {
      if (band) {
        if (!need(8)) {
          return false;
        }
        const float lo = f32();
        aim.bands.emplace_back(lo, f32());
        continue;
      }
      if (!need(64 + 8)) {
        return false;
      }
      std::string name = str(64);
      std::pair<Clip, Clip> both;
      if (!readClip(both.first) || !copyFrames(both.second, both.first)) {
        return false;
      }
      aim.settled[name] = std::move(both);
    }
  }
  return true;
}

// ----- the units' protos, their turret and the angles

std::unordered_map<std::int32_t, int> g_protoAim;  // proto ID -> index in g_aims, -1 none

void ResetForDataLoad(char*) { g_protoAim.clear(); }

int AimOf(const char* unit) {
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  if (proto == nullptr) {
    return -1;
  }
  const std::int32_t id = Field<std::int32_t>(proto, 0x04);
  const auto found = g_protoAim.find(id);
  if (found != g_protoAim.end()) {
    return found->second;
  }
  const char* name = Field<const char*>(proto, 0x10);
  int index = -1;
  for (std::size_t i = 0; name != nullptr && i < g_aims.size(); ++i) {
    if (_stricmp(g_aims[i].proto.c_str(), name) == 0) {
      index = static_cast<int>(i);
    }
  }
  g_protoAim[id] = index;
  return index;
}

struct Turret {
  const char* unitAction;
  float arc;   // degrees each side of the rest yaw
  float rate;  // degrees a second
};

float HomeOf(int aim) { return aim >= 0 && aim < static_cast<int>(g_aims.size()) ? g_aims[aim].home : 0.0f; }

// The action, or one of its children [action+40h] (the same list layout as the manager's), is `ua`.
bool Holds(const char* action, const char* ua, int depth) {
  if (action == nullptr || depth > 4) {
    return false;
  }
  if (action == ua) {
    return true;
  }
  const char* list = action + 0x40;
  const std::int32_t count = Field<std::int32_t>(list, 0);
  const char* const* actions = Field<const char* const*>(list, 8);
  for (std::int32_t i = 0; actions != nullptr && i < count && i < 64; ++i) {
    if (Holds(actions[i], ua, depth + 1)) {
      return true;
    }
  }
  return false;
}

// The unit's attack action (an action of its manager's list [[unit+58h]+14h] {count +0, data +8} or their children
// [action+40h], as src/modifiers.h walks them) whose tactics action has the turret (bit 25 and an arc). The list,
// not the current action [manager+24h]: the attack faces its target before it becomes the current action.
const char* FindAttack(const char* list, int depth) {
  if (list == nullptr || depth > 4) {
    return nullptr;
  }
  const std::int32_t count = Field<std::int32_t>(list, 0);
  const char* const* actions = Field<const char* const*>(list, 8);
  for (std::int32_t i = 0; actions != nullptr && i < count && i < 64; ++i) {
    const char* a = actions[i];
    if (a == nullptr) {
      continue;
    }
    if (uhc::IsAttackAction(a)) {  // by its type byte: another UHC.dll gives attacks a vtable of its own
      return a;
    }
    if (const char* inner = FindAttack(a + 0x40, depth + 1)) {
      return inner;
    }
  }
  return nullptr;
}

bool TurretOf(const char* unit, Turret* out) {
  const char* manager = Field<const char*>(unit, 0x58);
  const char* ua = manager == nullptr ? nullptr : FindAttack(manager + 0x14, 0);
  if (ua == nullptr) {
    return false;
  }
  const char* action = Field<const char*>(ua, 0x04);
  if (action == nullptr || Field<std::uint32_t>(action, 0x68) <= 25 ||
      (Field<const std::uint8_t*>(action, 0x64)[3] & 2) == 0) {
    return false;
  }
  const std::int32_t arc = Field<std::int32_t>(action, 0x94);
  if (arc <= 0) {
    return false;
  }
  const float rate = Field<float>(action, 0x98) * 180.0f / kPi;
  *out = Turret{ua, static_cast<float>(arc > 180 ? 180 : arc), rate > 0.0f ? rate : kDefaultRate};
  return true;
}

// The angle from the unit's forward to the point, about its up, degrees: positive toward its right [unit+38h].
float AngleTo(const char* unit, const float* point) {
  const float* pos = reinterpret_cast<const float*>(unit + 0x14);
  const float* fwd = reinterpret_cast<const float*>(unit + 0x20);
  const float* right = reinterpret_cast<const float*>(unit + 0x38);
  const float dx = point[0] - pos[0], dy = point[1] - pos[1], dz = point[2] - pos[2];
  const float f = dx * fwd[0] + dy * fwd[1] + dz * fwd[2];
  const float r = dx * right[0] + dy * right[1] + dz * right[2];
  return std::atan2(r, f) * 180.0f / kPi;
}

float Clamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

// An angle brought into (-180, 180].
float Wrap(float a) {
  while (a > 180.0f) {
    a -= 360.0f;
  }
  while (a <= -180.0f) {
    a += 360.0f;
  }
  return a;
}

// The gun's reach: the tactics' arc each side of the rest yaw (the aim file's home, 0 before version 2), no farther
// than the aim file's table goes (a table from -30 to +90 gives -30..+90 under an arc of 90; one of +30..+150 with
// its rest at +90 gives +30..+150 under 60; a table of -90..+90 keeps the arc symmetric, as before).
void ArcOf(const Turret& turret, int aim, float* lo, float* hi) {
  const float home = HomeOf(aim);
  *lo = home - turret.arc;
  *hi = home + turret.arc;
  if (aim >= 0 && aim < static_cast<int>(g_aims.size())) {
    *lo = std::fmax(*lo, g_aims[aim].lowest());
    *hi = std::fmin(*hi, g_aims[aim].highest());
  }
}

// The aim's yaw for an angle to the target: inside the arc, measured about the rest yaw so an arc that does not hold
// ahead is not cut where the angle wraps.
float AimYaw(float angle, float home, float lo, float hi) {
  return home + Clamp(Wrap(angle - home), lo - home, hi - home);
}

// The model's +z is the unit's forward and +x its right [unit+38h] (seen in game: a turn of +60 about the bones' y
// took the gun to the unit's right), so the aim files' yaw (a turn taking +z toward +x) is the game angle.
constexpr float kModelSense = 1.0f;

// ----- what the screen shows, per unit

struct Shown {
  std::int32_t unitId = -1;
  float gameYaw = 0.0f;        // the last aim (game angle, clamped)
  std::int32_t aimedAt = -1;   // game time of the last aim
  float rate = kDefaultRate;
  float shownYaw = 0.0f;       // what the bones show (game angle)
  LARGE_INTEGER lastReal{};
  int aim = -1;
  bool lastInside = false;     // for the log
  bool home = false;           // the gun or the gunner plays a reload or a death: the gun goes home
  float lastLogged = 0.0f;
  int dir = 0;                 // the way the gun last turned on screen: +1 the yaw growing, -1 shrinking
  float settle = 0.0f;         // 0..1: the gunner's step under way finished (the gun at rest), else stepping
  bool settleLogged = false;   // for the log: this rest's settling already told
};

// A turn of the body beyond the arc, shown at its own pace in game time (the simulation turns at the proto's
// TurnRate, at once for a camel): the model is turned back by the difference, so it rises, turns and settles, and the
// attack is held meanwhile. Simulation state: written by the facing and read by the attack update, both of which run
// the same on every machine; the screen only reads it. Not kept in a saved game (a turn under way then shows none).
struct Turn {
  std::int32_t start = -1;     // game ms, -1 none
  std::int32_t ms = 0;         // its length: the rise, the turn and the settling
  std::int32_t rise = 0;       // ms
  std::int32_t settle = 0;     // ms
  float from = 0.0f;           // the heading it starts from (degrees, atan2 of the forward's x and z)
  float by = 0.0f;             // the turn, signed (positive toward the unit's right)
  float step = 30.0f;          // degrees of turn per step: the planted feet are baked for exactly this
  int steps = 1;               // for the log: about how many steps (it may end mid-step; the settling puts it down)
};
std::map<std::int32_t, Turn> g_turns;  // unit ID -> its turn

// The pace of a turn: the aim file's TURN section, else a rise and a settling of 0.3 s and 90 degrees a second.
Turn TurnFor(int aim, float from, float by, std::int32_t now) {
  const bool own = aim >= 0 && aim < static_cast<int>(g_aims.size()) && g_aims[aim].hasTurn;
  const float rise = own ? g_aims[aim].turnRise : 0.3f, settle = own ? g_aims[aim].turnSettle : 0.3f;
  const float rate = own ? g_aims[aim].turnRate : 90.0f, step = own ? g_aims[aim].turnStep : 30.0f;
  Turn t;
  t.start = now;
  t.from = from;
  t.by = by;
  t.rise = static_cast<std::int32_t>(rise * 1000.0f + 0.5f);
  t.settle = static_cast<std::int32_t>(settle * 1000.0f + 0.5f);
  t.ms = t.rise + t.settle + static_cast<std::int32_t>(std::fabs(by) * 1000.0f / rate + 0.5f);
  t.step = step;
  t.steps = static_cast<int>(std::fabs(by) / step + 0.5f);
  if (t.steps < 1) {
    t.steps = 1;
  }
  return t;
}

bool Turning(const Turn& sh, std::int32_t now) {
  return sh.start >= 0 && now >= sh.start && now < sh.start + sh.ms;
}

const Turn* TurnOf(std::int32_t id) {
  const auto it = g_turns.find(id);
  return it == g_turns.end() ? nullptr : &it->second;
}

float Smooth(float x) { return x <= 0.0f ? 0.0f : x >= 1.0f ? 1.0f : x * x * (3.0f - 2.0f * x); }

// The heading the model shows at game time `now`; how far it is risen (0 lying, 1 risen, eased) and where it is in
// its step (0..1, 0 with every foot down): the angle turned so far over the step's, so a planted foot stays put
// whatever the turn (a turn that ends mid-step puts the lifted feet down as it settles).
float ShownHeading(const Turn& sh, std::int32_t now, float* lift, float* phase = nullptr) {
  const std::int32_t t = now - sh.start;
  const std::int32_t middle = sh.ms - sh.rise - sh.settle;
  float l = 0.0f, k = 0.0f;
  if (sh.start < 0 || t >= sh.ms || t < 0) {
    k = sh.start < 0 ? 0.0f : 1.0f;
  } else if (t < sh.rise) {
    l = Smooth(static_cast<float>(t) / static_cast<float>(sh.rise));
  } else if (t < sh.rise + middle) {
    l = 1.0f;
    k = middle > 0 ? static_cast<float>(t - sh.rise) / static_cast<float>(middle) : 1.0f;
  } else {
    l = sh.settle > 0 ? 1.0f - Smooth(static_cast<float>(t - sh.rise - middle) / static_cast<float>(sh.settle)) : 0.0f;
    k = 1.0f;
  }
  if (lift != nullptr) {
    *lift = l;
  }
  if (phase != nullptr) {
    const float s = std::fabs(sh.by) * k / sh.step;
    *phase = s - std::floor(s);
  }
  return sh.from + sh.by * k;
}

// A deployed unit walking (the aim file's WALK): display state only, kept per unit in game time by the world tick from
// the unit's position (the simulation moves it at its tactic's speed); the screen reads it.
struct Walk {
  int aim = -1;
  bool placed = false;          // x, z hold a position
  float x = 0.0f, z = 0.0f;     // the unit's position at the last tick
  std::int32_t lastMs = -1;     // game time of the last tick
  bool moving = false;          // it moved since the last tick
  float ramp = 0.0f;            // 0 kneeling .. 1 risen, in time (the shown lift is its smoothstep)
  float dist = 0.0f;            // the way gone since its step began (model units)
  float shown = 0.0f;           // the heading the model shows while deployed (degrees)
  bool shownSet = false;
  bool deployed = false;        // the body last sampled one of the walk's clips
  bool logged = false;          // for the log: this walk's start told
};
std::unordered_map<std::int32_t, Walk> g_walks;  // unit ID -> its walk (the units of a type with a WALK section)
std::int32_t g_walkScanMs = -1000000;

float WalkLift(const Walk& w) {
  const float x = w.ramp <= 0.0f ? 0.0f : w.ramp >= 1.0f ? 1.0f : w.ramp;
  return x * x * (3.0f - 2.0f * x);
}

const Walk* WalkOf(std::int32_t id) {
  const auto it = g_walks.find(id);
  return it == g_walks.end() ? nullptr : &it->second;
}

float WalkPhase(const Walk& w, const AimFile& aim) {
  const float s = w.dist / aim.walkStride;
  return s - std::floor(s);
}

// The walk may show on this clip (the deployed idle, the shot, the reload of the part).
bool IsWalkClip(const AimFile& aim, const char* name) {
  if (name == nullptr || !aim.hasWalk) {
    return false;
  }
  std::string s(name);
  for (char& ch : s) {
    ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  }
  for (const std::string& c : aim.walkClips) {
    if (c == s) {
      return true;
    }
  }
  return false;
}

std::unordered_map<std::int32_t, Shown> g_shown;  // unit ID -> its state

enum class Role { kBody, kGun, kGunner };
struct Instance {
  std::int32_t unitId;
  Role role;
};
std::unordered_map<const void*, Instance> g_instances;  // Granny model instance -> its unit and part

// ----- Granny, through granny2.dll's exports

struct GrannyTransform {
  std::uint32_t flags;
  float position[3];
  float orientation[4];
  float scaleShear[9];
};

using GetSourceModelFn = const char*(__stdcall*)(const void* instance);
using FindBoneFn = int(__stdcall*)(const void* skeleton, const char* name, int* index);
using LocalTransformFn = GrannyTransform*(__stdcall*)(void* pose, int bone);
using ControlsFn = void*(__stdcall*)(const void* instance);
using NextFn = void*(__stdcall*)(void* binding);
using ControlFn = void*(__stdcall*)(void* binding);
using FloatFn = float(__stdcall*)(void* control);
using AnimBindingFn = const char*(__stdcall*)(void* binding);

unsigned g_mapLines = 0;
float g_testYaw = 0.0f;  // "testyaw=<degrees>": every unit served shows this yaw (a check of the bones' sense)
bool g_testYawOn = false;

GetSourceModelFn g_getSourceModel = nullptr;
FindBoneFn g_findBone = nullptr;
LocalTransformFn g_localTransform = nullptr;
ControlsFn g_controlsBegin = nullptr, g_controlsEnd = nullptr;
NextFn g_controlsNext = nullptr;
ControlFn g_controlFromBinding = nullptr;
FloatFn g_rawClock = nullptr, g_weight = nullptr;
AnimBindingFn g_animBinding = nullptr;

bool LoadGranny() {
  const char* who = "turretArc";
  g_getSourceModel = reinterpret_cast<GetSourceModelFn>(uhc::GrannyExport("_GrannyGetSourceModel@4", who));
  g_findBone = reinterpret_cast<FindBoneFn>(uhc::GrannyExport("_GrannyFindBoneByName@12", who));
  g_localTransform = reinterpret_cast<LocalTransformFn>(uhc::GrannyExport("_GrannyGetLocalPoseTransform@8", who));
  g_controlsBegin = reinterpret_cast<ControlsFn>(uhc::GrannyExport("_GrannyModelControlsBegin@4", who));
  g_controlsEnd = reinterpret_cast<ControlsFn>(uhc::GrannyExport("_GrannyModelControlsEnd@4", who));
  g_controlsNext = reinterpret_cast<NextFn>(uhc::GrannyExport("_GrannyModelControlsNext@4", who));
  g_controlFromBinding = reinterpret_cast<ControlFn>(uhc::GrannyExport("_GrannyGetControlFromBinding@4", who));
  g_rawClock = reinterpret_cast<FloatFn>(uhc::GrannyExport("_GrannyGetControlRawLocalClock@4", who));
  g_weight = reinterpret_cast<FloatFn>(uhc::GrannyExport("_GrannyGetControlEffectiveWeight@4", who));
  g_animBinding =
      reinterpret_cast<AnimBindingFn>(uhc::GrannyExport("_GrannyGetAnimationBindingFromControlBinding@4", who));
  return g_getSourceModel && g_findBone && g_localTransform && g_controlsBegin && g_controlsEnd && g_controlsNext &&
         g_controlFromBinding && g_rawClock && g_weight && g_animBinding;
}

// A Granny model: +0 its name, +4 its skeleton.
const void* SkeletonOf(const void* instance) {
  const char* model = g_getSourceModel(instance);
  return model == nullptr ? nullptr : Field<const void*>(model, 4);
}

// A Granny skeleton: +0 its name, +4 the bone count, +8 the bones (156 B each, +0 the name; read in game).
constexpr std::uint32_t kGrannyBoneSize = 156;

int BoneIndex(const void* skeleton, const std::string& name) {
  int index = -1;
  if (skeleton == nullptr || !g_findBone(skeleton, name.c_str(), &index)) {
    return -1;
  }
  // GrannyFindBoneByName also answers for a name it does not hold exactly: check the bone's own name
  const std::int32_t count = Field<std::int32_t>(skeleton, 4);
  const char* bones = Field<const char*>(skeleton, 8);
  if (index < 0 || index >= count || bones == nullptr) {
    return -1;
  }
  const char* own = Field<const char*>(bones, static_cast<std::uint32_t>(index) * kGrannyBoneSize);
  return own != nullptr && _stricmp(own, name.c_str()) == 0 ? index : -1;
}

// Bone indices per skeleton, cached: [aim][skeleton] -> gun bone, turret bone, the gunner's bones.
struct BoneMap {
  int gun = -1;
  int launch = -1, launchParent = -1;  // the gun's bone_launchpoint (no mesh: the shot's attached effects) and its parent
  int turret = -1;
  int root = -1;  // the skeleton's first bone with no parent (a Granny bone: +4 its parent index)
  std::vector<int> gunner;
  std::vector<int> turnBody, turnGunner;  // the aim file's TURN bones in this skeleton (-1 where it lacks one)
  bool anyTurnBody = false, anyTurnGunner = false;
  std::vector<int> walkBody, walkGunner, walkGun;  // the WALK parts' bones in this skeleton (-1 where it lacks one)
  bool anyWalkGunner = false;
};
std::map<std::pair<int, const void*>, BoneMap> g_boneMaps;

int ParentOf(const void* skeleton, int bone) {
  if (skeleton == nullptr || bone < 0 || bone >= Field<std::int32_t>(skeleton, 4)) {
    return -1;
  }
  return Field<std::int32_t>(Field<const char*>(skeleton, 8), static_cast<std::uint32_t>(bone) * kGrannyBoneSize + 4);
}

const BoneMap& BonesFor(int aim, const void* skeleton) {
  auto key = std::make_pair(aim, skeleton);
  auto found = g_boneMaps.find(key);
  if (found != g_boneMaps.end()) {
    return found->second;
  }
  BoneMap m;
  const AimFile& a = g_aims[aim];
  m.gun = BoneIndex(skeleton, a.gunBone);
  m.turret = BoneIndex(skeleton, a.turretBone);
  m.launch = BoneIndex(skeleton, "bone_launchpoint");
  if (m.launch >= 0) {
    m.launchParent =
        Field<std::int32_t>(Field<const char*>(skeleton, 8), static_cast<std::uint32_t>(m.launch) * kGrannyBoneSize + 4);
  }
  if (skeleton != nullptr) {
    const std::int32_t count = Field<std::int32_t>(skeleton, 4);
    const char* bones = Field<const char*>(skeleton, 8);
    for (std::int32_t i = 0; bones != nullptr && i < count && i < 512; ++i) {
      if (Field<std::int32_t>(bones, static_cast<std::uint32_t>(i) * kGrannyBoneSize + 4) == -1) {
        m.root = i;
        break;
      }
    }
  }
  bool all = !a.bones.empty();
  for (const std::string& b : a.bones) {
    m.gunner.push_back(BoneIndex(skeleton, b));
    all = all && m.gunner.back() >= 0;
  }
  if (!all) {
    m.gunner.clear();
  }
  for (const std::string& b : a.turnBody.bones) {
    m.turnBody.push_back(BoneIndex(skeleton, b));
    m.anyTurnBody = m.anyTurnBody || m.turnBody.back() >= 0;
  }
  for (const std::string& b : a.turnGunner.bones) {
    m.turnGunner.push_back(BoneIndex(skeleton, b));
    m.anyTurnGunner = m.anyTurnGunner || m.turnGunner.back() >= 0;
  }
  for (const std::string& b : a.walkBody.bones) {
    m.walkBody.push_back(BoneIndex(skeleton, b));
  }
  for (const std::string& b : a.walkGunner.bones) {
    m.walkGunner.push_back(BoneIndex(skeleton, b));
    m.anyWalkGunner = m.anyWalkGunner || m.walkGunner.back() >= 0;
  }
  for (const std::string& b : a.walkGun.bones) {
    m.walkGun.push_back(BoneIndex(skeleton, b));
  }
  return g_boneMaps.emplace(key, std::move(m)).first->second;
}

// The model instances of a unit's visual [unit+60h] and its attachments (MapVisual).
void MapNode(const char* node, std::int32_t id, int aim, int k);
constexpr std::uint32_t kModelNodeVtable = 0x00B964A0;  // a visual's model part (seen in game for all four)

bool Readable(const void* p, std::size_t size) {
  MEMORY_BASIC_INFORMATION mbi;
  if (p == nullptr || VirtualQuery(p, &mbi, sizeof mbi) == 0 || mbi.State != MEM_COMMIT ||
      (mbi.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE)) ==
          0) {
    return false;
  }
  const char* end = static_cast<const char*>(mbi.BaseAddress) + mbi.RegionSize;
  return static_cast<const char*>(p) + size <= end;
}

// The visual (and each attachment, a visual of the same layout): +1Ch its model part (vtable 0xB964A0, its Granny
// model instance at +24h), +24h its attachments (an array of visuals), +28h their count (seen in game: the body's
// visual holds the gunner and the gun; the gunner's, his hat).
void MapVisual(const char* visual, std::int32_t id, int aim, int depth, int* k) {
  if (visual == nullptr || depth > 3 || !Readable(visual, 0x2C)) {
    return;
  }
  MapNode(Field<const char*>(visual, 0x1C), id, aim, (*k)++);
  const char* const* children = Field<const char* const*>(visual, 0x24);
  const std::int32_t count = Field<std::int32_t>(visual, 0x28);
  if (children == nullptr || count <= 0 || count > kMaxChain || !Readable(children, 4 * count)) {
    return;
  }
  for (std::int32_t i = 0; i < count; ++i) {
    MapVisual(children[i], id, aim, depth + 1, k);
  }
}

void MapInstances(const char* unit, int aim) {
  int k = 0;
  MapVisual(Field<const char*>(unit, 0x60), Field<std::int32_t>(unit, 0x10), aim, 0, &k);
}

void MapNode(const char* node, std::int32_t id, int aim, int k) {
  {
    if (!Readable(node, 0x28) || Field<std::uint32_t>(node, 0) != kModelNodeVtable) {
      return;  // not a model part of the kind seen in game (the editor's visuals): nothing to turn there
    }
    const void* instance = Field<const void*>(node, 0x24);
    const void* skeleton = instance == nullptr ? nullptr : SkeletonOf(instance);
    if (skeleton == nullptr) {
      return;
    }
    const BoneMap& m = BonesFor(aim, skeleton);
    const Role role = m.gun >= 0 ? Role::kGun : m.turret >= 0 ? Role::kBody : Role::kGunner;
    if (m.gun < 0 && m.turret < 0 && m.gunner.empty() && !m.anyTurnGunner && !m.anyWalkGunner) {
      return;
    }
    if (g_log && g_mapLines < 24 && g_instances.find(instance) == g_instances.end()) {
      ++g_mapLines;
      uhc::Log(L"turretArc: unit %d part %d %hs: %ls (gun bone %d, turret bone %d, %u gunner bones)", id, k,
               Field<const char*>(g_getSourceModel(instance), 0),
               role == Role::kGun ? L"the gun" : role == Role::kBody ? L"the body" : L"the gunner", m.gun, m.turret,
               static_cast<unsigned>(m.gunner.size()));
    }
    g_instances[instance] = Instance{id, role};
  }
}

// ----- the bones

void QuatMul(const float* a, const float* b, float* out) {  // (x, y, z, w): a then b in a's frame
  const float x = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
  const float y = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
  const float z = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3];
  const float w = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
  out[0] = x;
  out[1] = y;
  out[2] = z;
  out[3] = w;
}

// The bone turned about its own y by `degrees`.
void TurnBone(void* pose, int bone, float degrees) {
  GrannyTransform* t = g_localTransform(pose, bone);
  if (t == nullptr) {
    return;
  }
  const float h = degrees * kPi / 360.0f;
  const float q[4] = {0.0f, std::sin(h), 0.0f, std::cos(h)};
  float o[4];
  if ((t->flags & 2) == 0) {
    t->orientation[0] = t->orientation[1] = t->orientation[2] = 0.0f;
    t->orientation[3] = 1.0f;
  }
  QuatMul(t->orientation, q, o);
  std::memcpy(t->orientation, o, sizeof o);
  t->flags |= 2;
}

// A rigid transform (orientation x, y, z, w; position) and its algebra, for a bone placed through its parent.
struct Rigid {
  float q[4];
  float p[3];
};

void Rotate(const float* q, const float* v, float* out) {
  const float t[3] = {2.0f * (q[1] * v[2] - q[2] * v[1]), 2.0f * (q[2] * v[0] - q[0] * v[2]),
                      2.0f * (q[0] * v[1] - q[1] * v[0])};
  out[0] = v[0] + q[3] * t[0] + (q[1] * t[2] - q[2] * t[1]);
  out[1] = v[1] + q[3] * t[1] + (q[2] * t[0] - q[0] * t[2]);
  out[2] = v[2] + q[3] * t[2] + (q[0] * t[1] - q[1] * t[0]);
}

Rigid Compose(const Rigid& a, const Rigid& b) {  // b in a's frame
  Rigid r;
  QuatMul(a.q, b.q, r.q);
  Rotate(a.q, b.p, r.p);
  for (int i = 0; i < 3; ++i) {
    r.p[i] += a.p[i];
  }
  return r;
}

Rigid Inverse(const Rigid& a) {
  Rigid r;
  r.q[0] = -a.q[0];
  r.q[1] = -a.q[1];
  r.q[2] = -a.q[2];
  r.q[3] = a.q[3];
  Rotate(r.q, a.p, r.p);
  for (float& v : r.p) {
    v = -v;
  }
  return r;
}

Rigid RigidOf(const GrannyTransform* t) {
  Rigid r = {{0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f}};
  if ((t->flags & 1) != 0) {
    std::memcpy(r.p, t->position, sizeof r.p);
  }
  if ((t->flags & 2) != 0) {
    std::memcpy(r.q, t->orientation, sizeof r.q);
  }
  return r;
}

// The gun's launch bone shown as if the gun were already turned `degrees` further about its yaw bone's y: the bone
// carries no mesh, only the shot's attached effects (smoke, flash, sparks). A particle system attached on a bone takes
// the bone's direction when its anim starts, not when it emits (seen in game 2026-11-28: the zamburak's shot smoke, due
// 1.4 s into its fire clip, left the way the gun pointed when the clip began, at its rest after the reload, while a gun
// held turned the whole time sent it down the barrel), so the bone points at the aim from the clip's first frame.
// Its parent must hang on the yaw bone (the cannon on the swivel: the launch bone, the cannon and the yaw bone).
void AimLaunchBone(void* pose, int parent, int launch, float degrees) {
  GrannyTransform* c = g_localTransform(pose, parent);
  GrannyTransform* l = g_localTransform(pose, launch);
  if (c == nullptr || l == nullptr) {
    return;
  }
  const float h = degrees * kPi / 360.0f;
  const Rigid turn = {{0.0f, std::sin(h), 0.0f, std::cos(h)}, {0.0f, 0.0f, 0.0f}};
  const Rigid cr = RigidOf(c);
  const Rigid out = Compose(Compose(Compose(Inverse(cr), turn), cr), RigidOf(l));
  std::memcpy(l->position, out.p, sizeof out.p);
  std::memcpy(l->orientation, out.q, sizeof out.q);
  l->flags |= 3;
}

// A root bone turned about the model's up (y) by `degrees` (+ toward the unit's right), about the model's origin: the
// rotation comes first in the parent's (the model's) frame, and the bone's position turns with it.
void TurnRoot(void* pose, int bone, float degrees) {
  GrannyTransform* t = g_localTransform(pose, bone);
  if (t == nullptr) {
    return;
  }
  const float h = degrees * kPi / 360.0f;
  const float q[4] = {0.0f, std::sin(h), 0.0f, std::cos(h)};
  if ((t->flags & 2) == 0) {
    t->orientation[0] = t->orientation[1] = t->orientation[2] = 0.0f;
    t->orientation[3] = 1.0f;
  }
  float o[4];
  QuatMul(q, t->orientation, o);
  std::memcpy(t->orientation, o, sizeof o);
  if ((t->flags & 1) != 0) {
    const float a = degrees * kPi / 180.0f;
    const float x = t->position[0], z = t->position[2];
    t->position[0] = x * std::cos(a) + z * std::sin(a);
    t->position[2] = -x * std::sin(a) + z * std::cos(a);
  }
  t->flags |= 2;
}

// The clip the instance shows most and its time in it.
const char* PlayingClip(const void* instance, float* clock) {
  void* end = g_controlsEnd(instance);
  const char* best = nullptr;
  float bestWeight = -1.0f;
  int guard = 0;
  for (void* b = g_controlsBegin(instance); b != nullptr && b != end && guard < 16; b = g_controlsNext(b), ++guard) {
    void* control = g_controlFromBinding(b);
    const char* binding = g_animBinding(b);
    const char* animation = binding == nullptr ? nullptr : Field<const char*>(binding, 0);  // ID.Animation
    const char* name = animation == nullptr ? nullptr : Field<const char*>(animation, 0);
    if (control == nullptr || name == nullptr) {
      continue;
    }
    const float w = g_weight(control);
    if (w > bestWeight) {
      bestWeight = w;
      best = name;
      *clock = g_rawClock(control);
    }
  }
  return best;
}

// A clip in which the gun stays home: its name holds "reload", "death" or "deploy" (and so "undeploy"), any case.
bool IsHomeClip(const char* name) {
  if (name == nullptr) {
    return false;
  }
  std::string s(name);
  for (char& ch : s) {
    ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  }
  return s.find("reload") != std::string::npos || s.find("death") != std::string::npos ||
         s.find("deploy") != std::string::npos;
}

bool IsDeathClip(const char* name) {
  if (name == nullptr) {
    return false;
  }
  std::string s(name);
  for (char& ch : s) {
    ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  }
  return s.find("death") != std::string::npos;
}

void PoseGunner(void* pose, int count, const AimFile& aim, const BoneMap& m, const char* clipName, float clock,
                float modelYaw, int dir, float settle) {
  const auto found = aim.clips.find(clipName);
  if (found == aim.clips.end()) {
    return;
  }
  const Clip& c = found->second;
  const Clip* settled = nullptr;  // his feet down at rest (the aim file's SETL), blended in by `settle`
  if (settle > 0.0f && dir != 0) {
    const auto s = aim.settled.find(clipName);
    if (s != aim.settled.end() && s->second.first.frames == c.frames) {
      settled = dir > 0 ? &s->second.first : &s->second.second;
    }
  }
  float t = c.length > 0.0f ? std::fmod(clock, c.length) : 0.0f;
  if (t < 0.0f) {
    t += c.length;
  }
  const float fpos = Clamp(t / c.length * static_cast<float>(c.frames - 1), 0.0f, static_cast<float>(c.frames - 1));
  const int f0 = static_cast<int>(fpos);
  const int f1 = f0 + 1 < c.frames ? f0 + 1 : f0;
  const float wf = fpos - static_cast<float>(f0);
  const int ny = static_cast<int>(aim.yaws.size());
  const float y = Clamp(modelYaw, aim.yaws.front(), aim.yaws.back());
  int y0 = 0;
  while (y0 + 1 < ny - 1 && aim.yaws[y0 + 1] <= y) {
    ++y0;
  }
  const int y1 = y0 + 1;
  const float wy = Clamp((y - aim.yaws[y0]) / (aim.yaws[y1] - aim.yaws[y0]), 0.0f, 1.0f);
  const std::size_t nb = aim.bones.size();
  auto at = [&](const Clip& cl, int f, int yy, std::size_t b) {
    return &cl.data[((static_cast<std::size_t>(f) * ny + yy) * nb + b) * 7];
  };
  const float ws = settled != nullptr ? settle : 0.0f;
  for (std::size_t b = 0; b < nb; ++b) {
    const int bone = m.gunner[b];
    if (bone < 0 || bone >= count) {
      continue;
    }
    const float* s[8] = {at(c, f0, y0, b), at(c, f0, y1, b), at(c, f1, y0, b), at(c, f1, y1, b)};
    float w[8] = {(1 - wf) * (1 - wy), (1 - wf) * wy, wf * (1 - wy), wf * wy};
    int n = 4;
    if (ws > 0.0f) {
      for (int k = 0; k < 4; ++k) {
        s[4 + k] = at(*settled, k < 2 ? f0 : f1, (k & 1) ? y1 : y0, b);
        w[4 + k] = w[k] * ws;
        w[k] *= 1.0f - ws;
      }
      n = 8;
    }
    float p[3] = {}, q[4] = {};
    for (int k = 0; k < n; ++k) {
      const float sign = (s[k][3] * s[0][3] + s[k][4] * s[0][4] + s[k][5] * s[0][5] + s[k][6] * s[0][6]) < 0 ? -1.f : 1.f;
      for (int i = 0; i < 3; ++i) {
        p[i] += w[k] * s[k][i];
      }
      for (int i = 0; i < 4; ++i) {
        q[i] += w[k] * sign * s[k][3 + i];
      }
    }
    const float len = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    GrannyTransform* tr = g_localTransform(pose, bone);
    if (tr == nullptr || len < 1e-6f) {
      continue;
    }
    std::memcpy(tr->position, p, sizeof p);
    for (int i = 0; i < 4; ++i) {
      tr->orientation[i] = q[i] / len;
    }
    tr->flags |= 3;
  }
}

// The aim file's TURN pose of one part at `phase` of a step, toward a growing heading (dir 0) or a shrinking one (1),
// shown `lift` of the way from the pose sampled so far (the clip's, 0) to the step's (1): the rise and the settling.
// With a RISE table the way runs through its poses (so the folded legs unfold as the body rises, not through the
// ground), each taking `lift` of the step point's offset from the step's first (a turn may settle mid-step); without
// one it is a straight blend.
void Nlerp(const float* a, const float* b, float w, float* out) {
  const float s = (a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3]) < 0 ? -1.0f : 1.0f;
  float len = 0.0f;
  for (int i = 0; i < 4; ++i) {
    out[i] = a[i] + w * (s * b[i] - a[i]);
    len += out[i] * out[i];
  }
  len = std::sqrt(len);
  for (int i = 0; i < 4; ++i) {
    out[i] = len > 1e-6f ? out[i] / len : (i == 3 ? 1.0f : 0.0f);
  }
}

void PoseTurnPart(void* pose, int first, int end, const AimFile& aim, const AimFile::TurnPart& part,
                  const std::vector<int>& bones, int dir, float phase, float lift) {
  const int np = aim.turnPhases;
  const std::size_t nb = part.bones.size();
  if (np < 2 || nb == 0 || bones.size() != nb || lift <= 0.0f) {
    return;
  }
  const float fp = phase * static_cast<float>(np);
  int p0 = static_cast<int>(fp);
  const float w = fp - static_cast<float>(p0);
  p0 %= np;
  const int p1 = (p0 + 1) % np;  // a step's last point runs into its first
  auto at = [&](int ph, std::size_t b) { return &part.data[((static_cast<std::size_t>(dir) * np + ph) * nb + b) * 7]; };
  const int K = aim.riseSteps;
  const bool table = K > 0 && part.rise.size() == 2u * static_cast<std::size_t>(K) * nb * 7 && lift < 1.0f;
  auto riseAt = [&](int kk, std::size_t b) {
    return &part.rise[((static_cast<std::size_t>(dir) * K + kk) * nb + b) * 7];
  };
  const float x = lift * static_cast<float>(K);
  int k = table ? static_cast<int>(x) : 0;
  if (k > K - 1) {
    k = K - 1;
  }
  const float wk = table ? x - static_cast<float>(k) : 0.0f;
  for (std::size_t b = 0; b < nb; ++b) {
    const int bone = bones[b];
    if (bone < first || bone >= end) {
      continue;
    }
    GrannyTransform* tr = g_localTransform(pose, bone);
    if (tr == nullptr) {
      continue;
    }
    // the step's pose at the phase, between its two nearest points
    const float* a = at(p0, b);
    const float* c = at(p1, b);
    float sp[3], sq[4];
    for (int i = 0; i < 3; ++i) {
      sp[i] = a[i] + w * (c[i] - a[i]);
    }
    Nlerp(a + 3, c + 3, w, sq);
    // what the clip has
    float cur[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    if ((tr->flags & 2) != 0) {
      std::memcpy(cur, tr->orientation, sizeof cur);
    }
    float curp[3] = {0.0f, 0.0f, 0.0f};
    if ((tr->flags & 1) != 0) {
      std::memcpy(curp, tr->position, sizeof curp);
    }
    float op[3], oq[4];
    if (!table) {
      for (int i = 0; i < 3; ++i) {
        op[i] = curp[i] + lift * (sp[i] - curp[i]);
      }
      Nlerp(cur, sq, lift, oq);
    } else {
      const float* from = k == 0 ? nullptr : riseAt(k - 1, b);
      const float* to = riseAt(k, b);
      const float* fp3 = from == nullptr ? curp : from;
      const float* fq = from == nullptr ? cur : from + 3;
      float bp[3], bq[4];
      for (int i = 0; i < 3; ++i) {
        bp[i] = fp3[i] + wk * (to[i] - fp3[i]);
      }
      Nlerp(fq, to + 3, wk, bq);
      // and `lift` of the step point's offset from the step's first
      const float* z = at(0, b);
      for (int i = 0; i < 3; ++i) {
        op[i] = bp[i] + lift * (sp[i] - z[i]);
      }
      const float zc[4] = {-z[3], -z[4], -z[5], z[6]};
      float d[4], id[4] = {0.0f, 0.0f, 0.0f, 1.0f}, dl[4];
      QuatMul(sq, zc, d);
      Nlerp(id, d, lift, dl);
      QuatMul(dl, bq, oq);
      const float len = std::sqrt(oq[0] * oq[0] + oq[1] * oq[1] + oq[2] * oq[2] + oq[3] * oq[3]);
      for (int i = 0; i < 4 && len > 1e-6f; ++i) {
        oq[i] /= len;
      }
    }
    std::memcpy(tr->position, op, sizeof op);
    std::memcpy(tr->orientation, oq, sizeof oq);
    tr->flags |= 3;
  }
}

// The aim file's WALK pose of one part at `phase` of a cycle and `lift`: risen, the point at the phase; rising or
// settling, the part's rise poses (from the clip's) and a share of the point's offset from point 0 (rising: none until
// walkFrom, all at 1, so the legs unfold before they step; settling: the lift's, so the stride folds over the settle).
void PoseWalkPart(void* pose, int first, int end, const AimFile& aim, const AimFile::WalkPart& part,
                  const std::vector<int>& bones, float phase, float lift, bool settling) {
  const int np = aim.walkPoints, K = aim.walkK;
  const std::size_t nb = part.bones.size();
  if (np < 2 || K < 1 || nb == 0 || bones.size() != nb || lift <= 0.0f ||
      part.data.size() != static_cast<std::size_t>(np) * nb * 7 || part.rise.size() != static_cast<std::size_t>(K) * nb * 7) {
    return;
  }
  const float fp = phase * static_cast<float>(np);
  int p0 = static_cast<int>(fp);
  const float w = fp - static_cast<float>(p0);
  p0 = ((p0 % np) + np) % np;
  const int p1 = (p0 + 1) % np;
  auto at = [&](int ph, std::size_t b) { return &part.data[(static_cast<std::size_t>(ph) * nb + b) * 7]; };
  auto riseAt = [&](int kk, std::size_t b) { return &part.rise[(static_cast<std::size_t>(kk) * nb + b) * 7]; };
  const bool risen = lift >= 1.0f;
  const float x = lift * static_cast<float>(K);
  int k = static_cast<int>(x);
  if (k > K - 1) {
    k = K - 1;
  }
  const float wk = x - static_cast<float>(k);
  const float ow = risen ? 1.0f : settling ? lift : Smooth((lift - aim.walkFrom) / (1.0f - aim.walkFrom));
  for (std::size_t b = 0; b < nb; ++b) {
    const int bone = bones[b];
    if (bone < first || bone >= end) {
      continue;
    }
    GrannyTransform* tr = g_localTransform(pose, bone);
    if (tr == nullptr) {
      continue;
    }
    const float* a = at(p0, b);
    const float* c = at(p1, b);
    float sp[3], sq[4];
    for (int i = 0; i < 3; ++i) {
      sp[i] = a[i] + w * (c[i] - a[i]);
    }
    Nlerp(a + 3, c + 3, w, sq);
    float op[3], oq[4];
    if (risen) {
      std::memcpy(op, sp, sizeof op);
      std::memcpy(oq, sq, sizeof oq);
    } else {
      float cur[4] = {0.0f, 0.0f, 0.0f, 1.0f}, curp[3] = {0.0f, 0.0f, 0.0f};
      if ((tr->flags & 2) != 0) {
        std::memcpy(cur, tr->orientation, sizeof cur);
      }
      if ((tr->flags & 1) != 0) {
        std::memcpy(curp, tr->position, sizeof curp);
      }
      const float* from = k == 0 ? nullptr : riseAt(k - 1, b);
      const float* to = riseAt(k, b);
      const float* fp3 = from == nullptr ? curp : from;
      const float* fq = from == nullptr ? cur : from + 3;
      float bp[3], bq[4];
      for (int i = 0; i < 3; ++i) {
        bp[i] = fp3[i] + wk * (to[i] - fp3[i]);
      }
      Nlerp(fq, to + 3, wk, bq);
      const float* z = at(0, b);
      for (int i = 0; i < 3; ++i) {
        op[i] = bp[i] + ow * (sp[i] - z[i]);
      }
      const float zc[4] = {-z[3], -z[4], -z[5], z[6]};
      float d[4], id[4] = {0.0f, 0.0f, 0.0f, 1.0f}, dl[4];
      QuatMul(sq, zc, d);
      Nlerp(id, d, ow, dl);
      QuatMul(dl, bq, oq);
      const float len = std::sqrt(oq[0] * oq[0] + oq[1] * oq[1] + oq[2] * oq[2] + oq[3] * oq[3]);
      for (int i = 0; i < 4 && len > 1e-6f; ++i) {
        oq[i] /= len;
      }
    }
    std::memcpy(tr->position, op, sizeof op);
    std::memcpy(tr->orientation, oq, sizeof oq);
    tr->flags |= 3;
  }
}

double Seconds(const LARGE_INTEGER& from, const LARGE_INTEGER& to) {
  static LARGE_INTEGER freq{};
  if (freq.QuadPart == 0) {
    QueryPerformanceFrequency(&freq);
  }
  return static_cast<double>(to.QuadPart - from.QuadPart) / static_cast<double>(freq.QuadPart);
}

unsigned g_poseLines = 0;

// A forward's heading: degrees about the vertical, 0 along +z, growing toward +x (the unit's right).
float HeadingOf(const float* v) { return std::atan2(v[0], v[2]) * 180.0f / kPi; }

void AfterSample(void* instance, int first, int count, void* pose) {
  if (g_instances.empty()) {
    return;
  }
  const auto found = g_instances.find(instance);
  if (found == g_instances.end()) {
    return;
  }
  auto s = g_shown.find(found->second.unitId);
  if (s == g_shown.end() || s->second.aim < 0) {
    return;
  }
  Shown& sh = s->second;
  // the shown yaw follows the aim (or goes home after it) at the turn rate, in real time: display only
  const char* world = World();
  // a reload, a death or a (un)deploy clip brings the gun home whatever the aim: the full magazine comes from the
  // gunner's pocket to where the hopper is at yaw 0, and the dead unit's model shows the gun at rest
  if (found->second.role != Role::kBody) {
    float c = 0.0f;
    sh.home = IsHomeClip(PlayingClip(instance, &c));
  }
  const float rest = HomeOf(sh.aim);
  const std::int32_t gameNow = Now(world);
  const Turn* bodyTurn = TurnOf(sh.unitId);
  const bool turning = bodyTurn != nullptr && Turning(*bodyTurn, gameNow);  // the body turns on screen: the gun rests
  const float target =
      (!turning && !sh.home && sh.aimedAt >= 0 && gameNow - sh.aimedAt <= kAimHoldMs) ? sh.gameYaw : rest;
  LARGE_INTEGER now;
  QueryPerformanceCounter(&now);
  const double dt = sh.lastReal.QuadPart == 0 ? 0.0 : Seconds(sh.lastReal, now);
  sh.lastReal = now;
  const float step = static_cast<float>(sh.rate * (dt > 0.25 ? 0.25 : dt));
  const float before = sh.shownYaw;
  sh.shownYaw = std::fabs(target - sh.shownYaw) <= step ? target : sh.shownYaw + (target > sh.shownYaw ? step : -step);
  // the gunner's feet: while the gun turns he steps with it (the table at the shown yaw); at rest the step under
  // way finishes in kSettleSeconds (the settled table), his hands staying on the grips
  const float settleStep = static_cast<float>((dt > 0.25 ? 0.25 : dt) / kSettleSeconds);
  if (sh.shownYaw != before) {
    sh.dir = sh.shownYaw > before ? 1 : -1;
    sh.settle = std::fmax(0.0f, sh.settle - settleStep);
    sh.settleLogged = false;
  } else {
    sh.settle = std::fmin(1.0f, sh.settle + settleStep);
    static unsigned settleLines = 0;
    if (g_log && sh.settle >= 1.0f && !sh.settleLogged && settleLines < 60 && sh.aim >= 0) {
      sh.settleLogged = true;
      const float y = kModelSense * sh.shownYaw;
      for (const auto& band : g_aims[sh.aim].bands) {
        if (y > band.first && y < band.second) {
          ++settleLines;
          uhc::Log(L"turretArc: unit %d: the gun rests at %.1f degrees, inside the step band %.0f..%.0f: the gunner's "
                   L"step finishes (settled pose, the gun having turned toward %ls yaw)", sh.unitId,
                   static_cast<double>(y), static_cast<double>(band.first), static_cast<double>(band.second),
                   sh.dir > 0 ? L"a growing" : L"a shrinking");
          break;
        }
      }
    }
  }
  const float modelYaw = kModelSense * (g_testYawOn ? g_testYaw : sh.shownYaw);
  // the clips show the gun (and the camel's turret bone) at the rest yaw: the bones turn by the rest of the way
  const float turn = modelYaw - kModelSense * rest;
  const void* skeleton = SkeletonOf(instance);
  const BoneMap& m = BonesFor(sh.aim, skeleton);
  const int end = first + count;
  switch (found->second.role) {
    case Role::kGun: {
      if (m.gun >= first && m.gun < end && turn != 0.0f) {
        TurnBone(pose, m.gun, turn);
      }
      // the launch bone already at the aim while the gun turns to it (AimLaunchBone): its effects leave down the barrel
      const float ahead = g_testYawOn ? 0.0f : kModelSense * target - modelYaw;
      if (!sh.home && ahead != 0.0f && m.launch >= first && m.launch < end && m.launchParent >= first &&
          m.launchParent < end && m.gun >= 0 && ParentOf(skeleton, m.launchParent) == m.gun) {
        AimLaunchBone(pose, m.launchParent, m.launch, ahead);
      }
      const Walk* wk = WalkOf(sh.unitId);
      float clock = 0.0f;
      if (wk != nullptr && !turning && !m.walkGun.empty() && IsWalkClip(g_aims[sh.aim], PlayingClip(instance, &clock))) {
        PoseWalkPart(pose, first, end, g_aims[sh.aim], g_aims[sh.aim].walkGun, m.walkGun,
                     WalkPhase(*wk, g_aims[sh.aim]), WalkLift(*wk), !wk->moving);
      }
      break;
    }
    case Role::kBody: {
      // the turn beyond the arc: the model shows the heading of the shown turn, the simulation's being ahead of it
      const char* unit = turning ? UnitById(world, sh.unitId) : nullptr;
      if (unit != nullptr) {
        float lift = 0.0f, phase = 0.0f;
        const float shown = ShownHeading(*bodyTurn, gameNow, &lift, &phase);
        float bodyClock = 0.0f;
        if (IsDeathClip(PlayingClip(instance, &bodyClock))) {
          lift = 0.0f;  // killed while it turns: its death plays as it is, only the heading still eases round
        }
        PoseTurnPart(pose, first, end, g_aims[sh.aim], g_aims[sh.aim].turnBody, m.turnBody, bodyTurn->by < 0.0f,
                     phase, lift);
        if (m.root >= first && m.root < end) {
          const float sim = HeadingOf(reinterpret_cast<const float*>(unit + 0x20));
          const float fix = Wrap(shown - sim);
          if (fix != 0.0f) {
            TurnRoot(pose, m.root, kModelSense * fix);
          }
        }
      }
      // the deployed walk: the body rises and steps by the way gone while the unit moves, and the model's heading
      // follows a new course at the walk's rate
      if (unit == nullptr) {
        auto w = g_walks.find(sh.unitId);
        float clock = 0.0f;
        const bool on = w != g_walks.end() && IsWalkClip(g_aims[sh.aim], PlayingClip(instance, &clock));
        if (w != g_walks.end()) {
          w->second.deployed = on;
        }
        if (on) {
          const Walk& wk = w->second;
          PoseWalkPart(pose, first, end, g_aims[sh.aim], g_aims[sh.aim].walkBody, m.walkBody,
                       WalkPhase(wk, g_aims[sh.aim]), WalkLift(wk), !wk.moving);
          const char* u = UnitById(world, sh.unitId);
          if (u != nullptr && wk.shownSet && m.root >= first && m.root < end) {
            const float fix = Wrap(wk.shown - HeadingOf(reinterpret_cast<const float*>(u + 0x20)));
            if (fix != 0.0f) {
              TurnRoot(pose, m.root, kModelSense * fix);
            }
          }
        }
      }
      if (m.turret >= first && m.turret < end && turn != 0.0f) {
        TurnBone(pose, m.turret, turn);
      }
      break;
    }
    case Role::kGunner: {
      float clock = 0.0f;
      const char* clip = PlayingClip(instance, &clock);
      if (clip != nullptr && !m.gunner.empty()) {
        if (g_log && g_poseLines < 40 && turn != 0.0f) {
          ++g_poseLines;
          uhc::Log(L"turretArc: unit %d gunner clip %hs at %.2f s, yaw %.1f", sh.unitId, clip, clock, modelYaw);
        }
        PoseGunner(pose, end, g_aims[sh.aim], m, clip, clock, modelYaw, sh.dir, sh.settle);
      }
      const Walk* wk = WalkOf(sh.unitId);
      if (wk != nullptr && !turning && IsWalkClip(g_aims[sh.aim], clip)) {  // he walks beside it, pushing
        PoseWalkPart(pose, first, end, g_aims[sh.aim], g_aims[sh.aim].walkGunner, m.walkGunner,
                     WalkPhase(*wk, g_aims[sh.aim]), WalkLift(*wk), !wk->moving);
      }
      if (turning && !IsDeathClip(clip)) {  // he steps round with the body
        float lift = 0.0f, phase = 0.0f;
        ShownHeading(*bodyTurn, gameNow, &lift, &phase);
        PoseTurnPart(pose, first, end, g_aims[sh.aim], g_aims[sh.aim].turnGunner, m.turnGunner, bodyTurn->by < 0.0f,
                     phase, lift);
      }
      break;
    }
  }
}

// A turn beyond the arc begins (from the facing, in the simulation: the same on every machine): the body is shown
// rising, turning at its pace and settling, and the attack is held meanwhile (UhcTurretHold). A call during the same
// turn (the same heading wanted) changes nothing; a new target during the shown turn turns on from the shown heading.
void StartTurn(const char* unit, std::int32_t id, int aim, float by) {
  const std::int32_t now = Now(World());
  const float heading = HeadingOf(reinterpret_cast<const float*>(unit + 0x20));
  const float to = heading + by;
  Turn& sh = g_turns[id];
  const bool under = Turning(sh, now);
  if (under && std::fabs(Wrap(to - (sh.from + sh.by))) < 3.0f) {
    return;
  }
  const float from = under ? ShownHeading(sh, now, nullptr) : heading;
  sh = TurnFor(aim, from, Wrap(to - from), now);
  g_uhcTurnCount = static_cast<std::int32_t>(g_turns.size());
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    uhc::Log(L"turretArc: %d ms, unit %d turns its body %+.1f degrees (from %.1f, %d steps): shown in %d ms, its "
             L"attack held until %d ms", now, id, static_cast<double>(sh.by), static_cast<double>(from), sh.steps,
             sh.ms, now + sh.ms);
  }
}

// The deployed walk's state of each unit of a type with a WALK section, from its position (display only).
constexpr std::int32_t kWalkScanMs = 1000;  // new units of those types are found this often (game time)

void TickWalks(char* world, std::int32_t now) {
  bool any = false;
  for (const AimFile& a : g_aims) {
    any = any || a.hasWalk;
  }
  if (!any || world == nullptr) {
    return;
  }
  if (now < g_walkScanMs || now - g_walkScanMs >= kWalkScanMs) {  // find them (a new game restarts the clock)
    g_walkScanMs = now;
    const std::int32_t count = Field<std::int32_t>(world, 0x10);
    const char* const* units = Field<const char* const*>(world, 0x0C);
    for (std::int32_t i = 0; units != nullptr && i < count && i < 0x40000; ++i) {
      const char* unit = units[i];
      if (unit == nullptr) {
        continue;
      }
      const int aim = AimOf(unit);
      if (aim >= 0 && g_aims[aim].hasWalk) {
        Walk& w = g_walks[Field<std::int32_t>(unit, 0x10)];
        if (w.aim != aim) {
          w = Walk{};
          w.aim = aim;
        }
      }
    }
  }
  for (auto it = g_walks.begin(); it != g_walks.end();) {
    const char* unit = UnitById(world, it->first);
    Walk& w = it->second;
    if (unit == nullptr || AimOf(unit) != w.aim || (w.lastMs >= 0 && now < w.lastMs)) {
      it = g_walks.erase(it);
      continue;
    }
    const AimFile& a = g_aims[w.aim];
    const float* pos = reinterpret_cast<const float*>(unit + 0x14);
    const float dt = w.lastMs < 0 ? 0.0f : static_cast<float>(now - w.lastMs) / 1000.0f;
    const float d = w.placed ? std::hypot(pos[0] - w.x, pos[2] - w.z) : 0.0f;
    const float course = w.placed && d > 1e-4f ? std::atan2(pos[0] - w.x, pos[2] - w.z) * 180.0f / kPi : 0.0f;
    w.lastMs = now;
    w.x = pos[0];
    w.z = pos[2];
    w.placed = true;
    if (dt <= 0.0f) {
      ++it;
      continue;
    }
    w.moving = d > 1e-4f && d < 5.0f && w.deployed;  // a jump (a teleport) is not a walk
    if (w.moving) {
      w.ramp = a.walkRise > 0.0f ? std::fmin(1.0f, w.ramp + dt / a.walkRise) : 1.0f;
      if (WalkLift(w) >= a.walkFrom) {
        w.dist += d;   // the step counts the way gone once the legs have unfolded
      }
    } else {
      w.ramp = a.walkSettle > 0.0f ? std::fmax(0.0f, w.ramp - dt / a.walkSettle) : 0.0f;
      if (w.ramp <= 0.0f) {
        w.dist = 0.0f;
      }
    }
    // the shown heading: the turn's while it turns; deployed, it follows the simulation's at the walk's rate
    const float sim = HeadingOf(reinterpret_cast<const float*>(unit + 0x20));
    const Turn* turn = TurnOf(it->first);
    if (turn != nullptr && Turning(*turn, now)) {
      w.shown = ShownHeading(*turn, now, nullptr);
      w.shownSet = true;
    } else if (!w.shownSet || !w.deployed) {
      w.shown = sim;
      w.shownSet = true;
    } else {
      const float diff = Wrap(sim - w.shown), step = a.walkRate * dt;
      w.shown = std::fabs(diff) <= step ? sim : Wrap(w.shown + (diff > 0.0f ? step : -step));
    }
    static unsigned walkLines = 0;
    if (g_log && w.moving && walkLines < 120 && (now / 500) != ((now - static_cast<std::int32_t>(dt * 1000.0f)) / 500)) {
      ++walkLines;
      uhc::Log(L"turretArc: %d ms, unit %d walking: %.3f this tick along %.1f, heading %.1f (shown %.1f), lift %.2f, phase %.2f",
               now, it->first, static_cast<double>(d), static_cast<double>(course), static_cast<double>(sim), static_cast<double>(w.shown),
               static_cast<double>(WalkLift(w)), static_cast<double>(WalkPhase(w, a)));
    }
    const bool active = w.ramp > 0.0f || std::fabs(Wrap(w.shown - sim)) > 0.01f || w.moving;
    // the unit's parts are posed only while it has a display state (as an aiming unit has); a deployed unit keeps one
    // so its body's clip is seen (w.deployed)
    Shown& sh = g_shown[it->first];
    if (sh.unitId < 0 || sh.aim != w.aim) {
      sh = Shown{};
      sh.unitId = it->first;
      sh.aim = w.aim;
      sh.shownYaw = HomeOf(w.aim);
    }
    if (active) {
      if (g_log && !w.logged && w.moving && g_logLines < kMaxLogLines) {
        ++g_logLines;
        w.logged = true;
        uhc::Log(L"turretArc: %d ms, unit %d walks deployed: it rises in %.2f s and steps %.2f a cycle", now,
                 it->first, static_cast<double>(a.walkRise), static_cast<double>(a.walkStride));
      }
    } else {
      w.logged = false;
    }
    ++it;
  }
}

// Each world update: the units the key serves keep their instances mapped (a death or a transform changes them);
// a unit gone, or back home and not aiming for a while, leaves.
void Tick(char* world, std::int32_t) {
  g_instances.clear();
  const std::int32_t now = Now(world);
  TickWalks(world, now);
  for (auto it = g_shown.begin(); it != g_shown.end();) {
    const char* unit = UnitById(world, it->first);
    const bool idle = it->second.aimedAt < 0 || now - it->second.aimedAt > 4 * kAimHoldMs;
    const Turn* turn = TurnOf(it->first);
    const bool walker = WalkOf(it->first) != nullptr;  // a unit of a walking type keeps its state (its walk shows)
    if (unit == nullptr || (idle && !walker && it->second.shownYaw == HomeOf(it->second.aim) &&
                            (turn == nullptr || !Turning(*turn, now)))) {
      it = g_shown.erase(it);
      continue;
    }
    MapInstances(unit, it->second.aim);
    ++it;
  }
  for (auto it = g_turns.begin(); it != g_turns.end();) {  // simulation state: by game time and unit only
    // ended, the unit gone, or from another game (a game time before its start)
    it = (now >= it->second.start + it->second.ms || now < it->second.start || UnitById(world, it->first) == nullptr)
             ? g_turns.erase(it)
             : std::next(it);
  }
  g_uhcTurnCount = static_cast<std::int32_t>(g_turns.size());
  g_uhcTurretOn = g_aims.empty() ? 0 : 1;
}

}  // namespace

extern "C" {

float g_uhcTurretPoint[3] = {};  // the point the stock facing gets instead (return 2), so the target ends at the rest yaw

// From the head of FUN_0048AA9F: 1 keeps the unit's facing (the point is inside its turret's arc); 2 runs the stock
// turn toward g_uhcTurretPoint (an arc about a rest yaw that is not ahead: the unit turns until the point sits at the
// rest yaw); 0 runs it as it was.
std::int32_t __stdcall UhcTurretFace(const char* unit, const float* point) {
  if (unit == nullptr || point == nullptr) {
    return 0;
  }
  const int aim = AimOf(unit);
  if (aim < 0) {
    return 0;
  }
  const char* world = World();
  const std::int32_t id = Field<std::int32_t>(unit, 0x10);
  Turret turret;
  if (!TurretOf(unit, &turret)) {
    if (g_log && g_logLines < kMaxLogLines) {
      ++g_logLines;
      uhc::Log(L"turretArc: %d ms, unit %d faces a point with no turret attack in its action list: the unit turns",
               Now(world), id);
    }
    return 0;
  }
  const float angle = AngleTo(unit, point);
  const float home = HomeOf(aim);
  float lo, hi;
  ArcOf(turret, aim, &lo, &hi);
  const float rel = Wrap(angle - home);
  const bool inside = rel >= lo - home - 0.5f && rel <= hi - home + 0.5f;  // a target on the arc's edge: the gun
  Shown& sh = g_shown[id];
  if (sh.unitId < 0 || sh.aim != aim) {   // new, or the unit changed type (another aim file)
    sh = Shown{};
    sh.unitId = id;
    sh.aim = aim;
    sh.shownYaw = home;
    MapInstances(unit, aim);
  }
  // beyond an arc about a rest yaw that is not ahead, the unit turns until the point sits at that yaw: the stock turn
  // gets the point turned by minus the rest yaw about the unit (its attack must be the current action
  // [[unit+58h]+24h], so no other caller of the turn is redirected)
  bool redirect = false;
  if (!inside && home != 0.0f) {
    const char* manager = Field<const char*>(unit, 0x58);
    redirect = manager != nullptr && Holds(Field<const char*>(manager, 0x24), turret.unitAction, 0);
    if (redirect) {
      const float* pos = reinterpret_cast<const float*>(unit + 0x14);
      const float* fwd = reinterpret_cast<const float*>(unit + 0x20);
      const float* up = reinterpret_cast<const float*>(unit + 0x2C);
      const float* right = reinterpret_cast<const float*>(unit + 0x38);
      const float d[3] = {point[0] - pos[0], point[1] - pos[1], point[2] - pos[2]};
      const float f = d[0] * fwd[0] + d[1] * fwd[1] + d[2] * fwd[2];
      const float r = d[0] * right[0] + d[1] * right[1] + d[2] * right[2];
      const float u = d[0] * up[0] + d[1] * up[1] + d[2] * up[2];
      const float a = -home * kPi / 180.0f;
      const float nf = f * std::cos(a) - r * std::sin(a);
      const float nr = f * std::sin(a) + r * std::cos(a);
      for (int i = 0; i < 3; ++i) {
        g_uhcTurretPoint[i] = pos[i] + nf * fwd[i] + nr * right[i] + u * up[i];
      }
      StartTurn(unit, id, aim, Wrap(angle - home));
    }
  }
  const bool logIt = g_log && g_logLines < kMaxLogLines &&
                     (sh.aimedAt < 0 || inside != sh.lastInside || std::fabs(angle - sh.lastLogged) > 5.0f);
  sh.gameYaw = AimYaw(angle, home, lo, hi);
  sh.aimedAt = Now(world);
  sh.rate = turret.rate;
  sh.lastInside = inside;
  if (logIt) {
    ++g_logLines;
    sh.lastLogged = angle;
    uhc::Log(L"turretArc: %d ms, unit %d aims at %.1f degrees (arc %+.0f..%+.0f, rest %+.0f): %ls", Now(world), id,
             static_cast<double>(angle), static_cast<double>(lo), static_cast<double>(hi), static_cast<double>(home),
             inside ? L"the gun turns"
                    : redirect ? L"the unit turns until it sits at the rest yaw"
                               : home != 0.0f ? L"the unit turns (its attack is not the current action yet)"
                                              : L"the unit turns");
  }
  return inside ? 1 : (redirect ? 2 : 0);
}

// From the attack update's state switch 0x48A65A, in state 1 (firing): 1 holds the attack (the stock wait of a slow
// turner, back to state 0) while the unit's body turns beyond its turret's arc on screen.
std::int32_t __stdcall UhcTurretHold(const char* unitAction) {
  const char* unit = unitAction == nullptr ? nullptr : Field<const char*>(unitAction, 0x10);
  if (unit == nullptr) {
    return 0;
  }
  const std::int32_t id = Field<std::int32_t>(unit, 0x10);
  const Turn* turn = TurnOf(id);
  const std::int32_t now = Now(World());
  if (turn == nullptr || !Turning(*turn, now)) {
    return 0;
  }
  static std::int32_t loggedStart = -1;
  if (g_log && g_logLines < kMaxLogLines && loggedStart != turn->start) {
    ++g_logLines;
    loggedStart = turn->start;
    uhc::Log(L"turretArc: %d ms, unit %d: its attack waits for its turn (until %d ms)", now, id,
             turn->start + turn->ms);
  }
  return 1;
}

// From 0x4995D5 in the projectile launch: the shot's start (world) turned about the turret's pivot by the gun's yaw.
void __stdcall UhcTurretLaunch(const char* unitAction, const char* unit, float* start, const float* aimPoint) {
  if (unit == nullptr || start == nullptr || aimPoint == nullptr) {
    return;
  }
  const int aim = AimOf(unit);
  Turret turret;
  if (aim < 0 || !TurretOf(unit, &turret) || turret.unitAction != unitAction) {
    return;
  }
  float lo, hi;
  ArcOf(turret, aim, &lo, &hi);
  const float home = HomeOf(aim);
  const float yaw = AimYaw(AngleTo(unit, aimPoint), home, lo, hi);
  const float* pos = reinterpret_cast<const float*>(unit + 0x14);
  const float* fwd = reinterpret_cast<const float*>(unit + 0x20);
  const float* up = reinterpret_cast<const float*>(unit + 0x2C);
  const float* right = reinterpret_cast<const float*>(unit + 0x38);
  const float* pv = g_aims[aim].pivot;
  // the model's +x is the unit's right (kModelSense), +y its up, +z its forward
  float pivot[3];
  for (int i = 0; i < 3; ++i) {
    pivot[i] = pos[i] + kModelSense * pv[0] * right[i] + pv[1] * up[i] + pv[2] * fwd[i];
  }
  // the muzzle (model space, at the rest yaw) turned about the pivot by the rest of the way: the start of the shot
  const float* mz = g_aims[aim].muzzle;
  const float mf = mz[2] - pv[2];
  const float mr = kModelSense * (mz[0] - pv[0]);
  const float mu = mz[1] - pv[1];
  const float a = (yaw - home) * kPi / 180.0f;
  const float nf = mf * std::cos(a) - mr * std::sin(a);
  const float nr = mf * std::sin(a) + mr * std::cos(a);
  static unsigned launchLines = 0;
  if (g_log && launchLines < 400) {
    ++launchLines;
    const float d[3] = {start[0] - pivot[0], start[1] - pivot[1], start[2] - pivot[2]};
    uhc::Log(L"turretArc: %d ms, unit %d shot, yaw %.1f: the game's start (forward %.2f, right %.2f, up %.2f) from "
             L"the pivot, the turned muzzle's (%.2f, %.2f, %.2f)", Now(World()), Field<std::int32_t>(unit, 0x10),
             static_cast<double>(yaw), static_cast<double>(d[0] * fwd[0] + d[1] * fwd[1] + d[2] * fwd[2]),
             static_cast<double>(d[0] * right[0] + d[1] * right[1] + d[2] * right[2]),
             static_cast<double>(d[0] * up[0] + d[1] * up[1] + d[2] * up[2]), static_cast<double>(nf),
             static_cast<double>(nr), static_cast<double>(mu));
  }
  for (int i = 0; i < 3; ++i) {
    start[i] = pivot[i] + nf * fwd[i] + nr * right[i] + mu * up[i];
  }
}
}  // extern "C"

namespace uhc {

Outcome ApplyTurretArc(const Config& config) {
  const Config::Args* args = config.First("turretArc");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  wchar_t exe[MAX_PATH];
  GetModuleFileNameW(nullptr, exe, MAX_PATH);
  std::wstring dir(exe);
  dir = dir.substr(0, dir.find_last_of(L"\\/") + 1);
  std::vector<std::string> words;
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else if (_strnicmp(arg.c_str(), "testyaw=", 8) == 0) {
      g_testYaw = static_cast<float>(std::atof(arg.c_str() + 8));
      g_testYawOn = true;
    } else {
      words.push_back(arg);
    }
  }
  if (words.empty() || words.size() % 2 != 0) {
    Log(L"turretArc: expected <Proto> <aim file> pairs [log]; feature not applied");
    return Outcome::kFailed;
  }
  for (std::size_t i = 0; i < words.size(); i += 2) {
    AimFile aim;
    aim.proto = words[i];
    wchar_t wide[MAX_PATH] = {};
    MultiByteToWideChar(CP_ACP, 0, words[i + 1].c_str(), -1, wide, MAX_PATH);
    const std::wstring path(wide);
    aim.path = (path.size() > 1 && path[1] == L':') ? path : dir + path;
    if (!ReadAim(aim)) {
      Log(L"turretArc: %ls could not be read; feature not applied", aim.path.c_str());
      return Outcome::kFailed;
    }
    Log(L"turretArc: %hs: %ls (gun bone %hs, turret bone %hs, pivot %.2f %.2f %.2f, %u gunner bones, %u clips, "
        L"yaws %.0f..%.0f, rest %.0f, %u step bands, %u settled clips)",
        aim.proto.c_str(), aim.path.c_str(), aim.gunBone.c_str(), aim.turretBone.c_str(),
        static_cast<double>(aim.pivot[0]), static_cast<double>(aim.pivot[1]), static_cast<double>(aim.pivot[2]),
        static_cast<unsigned>(aim.bones.size()), static_cast<unsigned>(aim.clips.size()),
        static_cast<double>(aim.yaws.front()), static_cast<double>(aim.yaws.back()), static_cast<double>(aim.home),
        static_cast<unsigned>(aim.bands.size()), static_cast<unsigned>(aim.settled.size()));
    if (aim.hasTurn) {
      Log(L"turretArc: %hs: a turn beyond the arc rises in %.2f s, turns %.0f degrees a second in steps of %.0f "
          L"degrees (%d points a step; %u body bones, %u gunner bones) and settles in %.2f s",
          aim.proto.c_str(), static_cast<double>(aim.turnRise), static_cast<double>(aim.turnRate),
          static_cast<double>(aim.turnStep), aim.turnPhases, static_cast<unsigned>(aim.turnBody.bones.size()),
          static_cast<unsigned>(aim.turnGunner.bones.size()), static_cast<double>(aim.turnSettle));
      if (aim.riseSteps > 0) {
        Log(L"turretArc: %hs: it rises and settles through %d poses", aim.proto.c_str(), aim.riseSteps);
      }
    }
    if (aim.hasWalk) {
      Log(L"turretArc: %hs: deployed, it walks: rises in %.2f s, steps %.2f a cycle (%d points; %u body, %u gunner, %u "
          L"gun bones), its heading follows %.0f degrees a second, settles in %.2f s, on %u clips",
          aim.proto.c_str(), static_cast<double>(aim.walkRise), static_cast<double>(aim.walkStride), aim.walkPoints,
          static_cast<unsigned>(aim.walkBody.bones.size()), static_cast<unsigned>(aim.walkGunner.bones.size()),
          static_cast<unsigned>(aim.walkGun.bones.size()), static_cast<double>(aim.walkRate),
          static_cast<double>(aim.walkSettle), static_cast<unsigned>(aim.walkClips.size()));
    }
    g_aims.push_back(std::move(aim));
  }
  if (!LoadGranny()) {
    return Outcome::kFailed;
  }
  if (!VerifyAll("turretArc", {&sites::kTurretFaceHead, &sites::kTurretLaunchStart, &sites::kTurretAttackState,
                               &sites::kTurretAttackWait}) ||
      !OnDatabaseLoad(&ResetForDataLoad) || !AddWorldTick(&Tick) ||
      !AddGrannySampleObserver(&AfterSample, "turretArc")) {
    return Outcome::kFailed;
  }
  if (!WriteJmp(sites::kTurretFaceHead.va, reinterpret_cast<const void*>(&UhcTurretFaceHook), 6) ||
      !WriteJmp(sites::kTurretLaunchStart.va, reinterpret_cast<const void*>(&UhcTurretLaunchHook), 9) ||
      !WriteJmp(sites::kTurretAttackState.va, reinterpret_cast<const void*>(&UhcTurretStateHook), 7)) {
    return Outcome::kFailed;
  }
  g_uhcTurretOn = 1;
  Log(L"turretArc: %u unit type(s): an attack with <Turret tracking=\"always\"> turns the gun, not the unit, toward a "
      L"target inside its arc%ls (multiplayer unverified)", static_cast<unsigned>(g_aims.size()),
      g_log ? L"; aims and shots logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/turretarc_hooks.asm

```asm
; turretArc (features/turretarc.cpp): the unit's turn toward what it attacks, and the start of its shots. Entered through
; jmps written over the stock code, left through explicit jmps to verified continuations.
.686
.model flat, c
option casemap :none

include common.inc

UhcTurretFace PROTO STDCALL :DWORD, :DWORD
UhcTurretLaunch PROTO STDCALL :DWORD, :DWORD, :DWORD, :DWORD
UhcTurretHold PROTO STDCALL :DWORD

EXTERNDEF g_uhcTurretOn:DWORD    ; above 0 while the key has a unit to serve
EXTERNDEF g_uhcTurnCount:DWORD   ; turns beyond the arc under way
EXTERNDEF g_uhcTurretPoint:DWORD ; the point the stock turn gets instead when UhcTurretFace returns 2

.data
faceContinue    dd 0048AAA5h    ; mov eax,[esi]: the stock body after the three instructions re-executed here
launchContinue  dd 004995DEh    ; fsub dword ptr [esp+20h]: the shot's direction, after the two re-executed here
stateContinue   dd 0048A661h    ; ja 48A728h: the state switch, on the flags of the cmp re-executed here
stateWait       dd 0048BFC7h    ; the stock wait of a slow turner: vtable+34h(0), then the update's epilogue

.code

; Replaces sub esp,18h / push esi / mov esi,ecx (6 bytes) at 0x48AA9F, the head of FUN_0048AA9F, bool thiscall(unit,
; Vector* point), ret 4: the unit turns to face the point (0x48AB4A stores the wanted forward at [[unit+4Ch]+18h]) and
; returns 1. The attack update calls it on every update (through 0x48AA5D for a unit target). UhcTurretFace returns 1
; when the unit's attack has the key's turret and the point is inside its arc: then the body keeps its facing and the
; function returns 1 as the stock one does; 2 when the arc is about a rest yaw that is not ahead and the point is beyond
; it: the stock function runs with its argument replaced by g_uhcTurretPoint (the point turned by minus the rest yaw,
; so the unit turns until the target sits at the rest yaw; the argument slot is the caller's, dead after the call,
; ret 4); otherwise the stock function runs.
UhcTurretFaceHook PROC
    TRACE_ONCE "turretArc facing (0x48AA9F)"
    cmp g_uhcTurretOn, 0
    je stock
    push ecx
    push edx
    push dword ptr [esp+0Ch]            ; the point (the stock argument, above the return address and the two pushes)
    push ecx                            ; the unit
    call UhcTurretFace
    pop edx
    pop ecx
    test eax, eax
    je stock
    cmp eax, 2
    je redirect
    mov al, 1
    ret 4
redirect:
    mov dword ptr [esp+4], OFFSET g_uhcTurretPoint
stock:
    sub esp, 18h
    push esi
    mov esi, ecx
    jmp faceContinue
UhcTurretFaceHook ENDP

; Replaces fld dword ptr [esp+28h] / push 40A00000h (9 bytes) at 0x4995D5 in FUN_00499422, the projectile launch
; (thiscall(attack unit action, unit, target, ...)), where every way of placing the shot's start meets: EBX = the attack
; unit action, EDI = the unit, the start (world) at [esp+1Ch], the aim point at [esp+28h]. UhcTurretLaunch turns the
; start about the unit's turret pivot by the gun's yaw; then the two instructions run as they were.
UhcTurretLaunchHook PROC
    TRACE_ONCE "turretArc launch (0x4995D5)"
    cmp g_uhcTurretOn, 0
    je stock
    pushad
    lea eax, [esp+20h+28h]              ; the aim point (pushad moved esp by 20h)
    push eax
    lea eax, [esp+24h+1Ch]              ; the start (and the push above)
    push eax
    push edi
    push ebx
    call UhcTurretLaunch
    popad
stock:
    fld dword ptr [esp+28h]
    push 40A00000h
    jmp launchContinue
UhcTurretLaunchHook ENDP

; Replaces movzx eax,byte ptr [esi+61h] / cmp eax,16h (7 bytes) at 0x48A65A, the state switch of the attack update
; FUN_0048A330 (ESI = the attack unit action, [esi+61h] its state, [esi+10h] its unit). In state 1 (firing), while the
; unit's body turns beyond its turret's arc on screen, UhcTurretHold returns 1 and the update leaves through the stock
; wait 0x48BFC7, which a slow turner takes in the same frame (0x4B3382): the action goes back to state 0 and the attack
; starts again once the turn has settled. Otherwise the two instructions run as they were (the ja at 0x48A661 reads
; the cmp's flags). ECX and EDX are kept for the switch's cases.
UhcTurretStateHook PROC
    TRACE_ONCE "turretArc attack state (0x48A65A)"
    cmp g_uhcTurnCount, 0
    je stock
    cmp byte ptr [esi+61h], 1
    jne stock
    push ecx
    push edx
    push esi
    call UhcTurretHold
    pop edx
    pop ecx
    test eax, eax
    je stock
    jmp stateWait
stock:
    movzx eax, byte ptr [esi+61h]
    cmp eax, 16h
    jmp stateContinue
UhcTurretStateHook ENDP

END
```

## accuracyTechs

Contract: [accuracyTechs](../porting-to-another-dll.md#accuracytechs).

Besides the core helpers, it needs: [`techsubtypes.h`](helpers.md#tech-subtypes).

### src/features/accuracy.cpp

```cpp
// accuracyTechs: a tech effect type="Data" subtype="Accuracy" changes an action's <Accuracy>.
//
// Stock keeps the tag in the action's [+38h], default 1, and reads it at the projectile launch: the
// hit chance is accuracy x 100 - d / 2, d the distance. No Data subtype reaches the field, so the
// effect is a new one on the action (techsubtypes.h), applied through the stock value function 0x7F892A,
// which gives it every relativity and its removal.
#include <cstdint>
#include <cstdlib>
#include <string>

#include "../features.h"
#include "../log.h"
#include "../techsubtypes.h"

namespace {

constexpr std::size_t kAccuracy = 0x38;
constexpr int kMaxLogLines = 200;

using EffectValueFn = void(__cdecl*)(std::uint8_t relativity, float* target, float base, float amount, bool unapply);
const auto kEffectValue = reinterpret_cast<EffectValueFn>(0x007F892A);

bool g_log = false;
int g_logLines = 0;

void ChangeAccuracy(char* action, const char* baseAction, const char*, float amount, std::uint8_t relativity,
                    bool unapply) {
  auto* value = reinterpret_cast<float*>(action + kAccuracy);
  const float before = *value;
  const float base = baseAction != nullptr ? *reinterpret_cast<const float*>(baseAction + kAccuracy) : 1.0f;
  kEffectValue(relativity, value, base, amount, unapply);
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    uhc::Log(L"accuracyTechs: action %d, relativity %u, amount %g%ls: %g -> %g",
             *reinterpret_cast<const std::int32_t*>(action + 4), relativity, static_cast<double>(amount),
             unapply ? L" (removed)" : L"", static_cast<double>(before), static_cast<double>(*value));
  }
}

}  // namespace

namespace uhc {

Outcome ApplyAccuracyTechs(const Config& config) {
  const Config::Args* args = config.First("accuracyTechs");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") != 0) {
      Log(L"accuracyTechs: unknown option %hs; feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
    g_log = true;
  }
  if (!AddTechActionSubtype("Accuracy", &ChangeAccuracy)) {
    return Outcome::kFailed;
  }
  Log(L"accuracyTechs: the Data subtype Accuracy is on");
  return Outcome::kApplied;
}

}  // namespace uhc
```

## broadsideMuzzleLimit

Contract: [broadsideMuzzleLimit](../porting-to-another-dll.md#broadsidemuzzlelimit).

Besides the core helpers, it needs: [`actiontags.h`](helpers.md#action-tags), [`unittypes.h`](helpers.md#extra-abstract-unit-types).

Sites: `ArrayResize` `0x401113` (24 B), `BroadsideInitHead` `0x50339A` (53 B), `BroadsideMuzzleCap` `0x5033CF` (17 B), `BroadsideMuzzleClampR` `0x503447` (12 B), `BroadsideMuzzleReload` `0x5034B3` (13 B), `BroadsideMuzzleClampL` `0x5034E2` (12 B), `BroadsideSingleUseCap` `0x6A8236` (17 B), `BroadsideClampCold` `0x6A8247` (22 B), `BroadsideSetupSlot` `0xB962EC` (4 B).

### src/features/broadside.cpp

```cpp
// broadsideMuzzleLimit: more cannons per side in a ship's broadside.
//
// A BroadsideAttack action (protoaction type 29h: the normal ranged attack of most ships, and the
// actions of PowerBroadside and the ironclad's long-range power) gives each muzzle of its owner's
// model a firing slot when the action is set up, in FUN_0050339A: one slot per MuzzleR attach
// point, then one per MuzzleL point. Each group is clamped to 6 (`mov esi,6` at 0x5033D5), or to
// 1 when the action has <SingleUsePlayer> (cold block 0x6A8236). A volley fires one projectile per
// slot, so a stock ship fires at most 6 per side whatever its model has (the Tekkousen's has 10).
//
// broadsideMuzzleLimit <N> [<UnitType>] [log] replaces the 6 with N (1..255: the muzzle index is
// passed on as a byte) for ships whose proto has <UnitType> (a marker, a stock type or a proto
// name), or for every ship when no type is given. The model still decides how many muzzles there
// are, and <SingleUsePlayer> actions keep 1. The hooks are in hooks/broadside_hooks.asm.
//
// More projectiles than muzzles: a BroadsideAttack action with <NumberProjectiles>P</NumberProjectiles> (or
// <NumberOfProjectiles>; a tag stock does not read) gets P firing slots per side when the model has fewer, the
// muzzles taken in turn (slot i fires from muzzle i mod the side's count). This is how an ability (a power that
// runs a BroadsideAttack, such as a long-range bombardment) fires more shots than its ship has cannons; a smaller P
// changes nothing. The set-up FUN_0050339A is reached only through its vtable slot 0xB962EC (BroadsideAttack's
// slot 1), which points at a wrapper: the stock set-up, then the slots are added with the arrays' own resize
// (0x401113) to the muzzle array [+68h] and the fire-time array [+74h], and [+80h], the right side's count, grows.
// The schedule 0x4CEE48 gives slot i and slot i + [+80h] the same time, so both sides get P.
#include <charconv>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "../actiontags.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../unittypes.h"

namespace {

constexpr int kMinLimit = 1;
constexpr int kMaxLimit = 255;  // 0x4A98F8 reads the muzzle index of a slot as a byte
constexpr int kMaxLogLines = 500;

int g_logLines = 0;
bool g_log = false;

constexpr std::uint32_t kSetupSlot = 0x00B962EC;  // BroadsideAttack's vtable slot 1: the set-up FUN_0050339A
using SetupFn = void(__thiscall*)(char* action, std::int32_t arg);
const auto kSetup = reinterpret_cast<SetupFn>(0x0050339A);
using ResizeFn = bool(__thiscall*)(char* array, std::int32_t count, std::uint8_t keep);
const auto kResize = reinterpret_cast<ResizeFn>(0x00401113);
using ProtoIsTypeFn = bool(__thiscall*)(const char* proto, std::int32_t typeId);
const auto kProtoIsType = reinterpret_cast<ProtoIsTypeFn>(0x0044D7FA);

// <NumberProjectiles> per {proto ID, action name index}, as numberOfShots keys its tags; filled while the data loads.
std::map<std::pair<std::int32_t, std::int32_t>, std::int32_t> g_projectiles;

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

const char* ProtoName(const char* unit) {
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name == nullptr ? "?" : name;
}

bool ParseLimit(const std::string& text, std::int32_t* limit) {
  int value = 0;
  const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
  if (ec != std::errc() || end != text.data() + text.size() || value < kMinLimit || value > kMaxLimit) {
    return false;
  }
  *limit = value;
  return true;
}

}  // namespace

extern "C" {
extern std::int32_t g_uhcBroadsideType;
extern std::int32_t g_uhcBroadsideAll;
}

namespace {

void ForgetProjectiles(char*) { g_projectiles.clear(); }

void ReadProjectiles(const uhc::ActionTag& tag) {
  if (_wcsicmp(tag.name, L"NumberProjectiles") != 0 && _wcsicmp(tag.name, L"NumberOfProjectiles") != 0) {
    return;
  }
  const std::int32_t name = Field<std::int32_t>(tag.action, 0x04);
  if (name < 0 || tag.text == nullptr) {
    return;
  }
  wchar_t* end = nullptr;
  const long value = std::wcstol(tag.text, &end, 10);
  while (end != nullptr && (*end == L' ' || *end == L'\t' || *end == L'\r' || *end == L'\n')) {
    ++end;
  }
  if (end == tag.text || end == nullptr || *end != L'\0' || value < 1 || value > kMaxLimit) {
    if (g_log && g_logLines < kMaxLogLines) {
      ++g_logLines;
      uhc::Log(L"broadsideMuzzleLimit: proto %d, action %d: <%ls>%ls</%ls> is not a whole number from 1 to %d; ignored",
               Field<std::int32_t>(tag.proto, 0x04), name, tag.name, tag.text, tag.name, kMaxLimit);
    }
    return;
  }
  g_projectiles[{Field<std::int32_t>(tag.proto, 0x04), name}] = static_cast<std::int32_t>(value);
}

// The muzzle indices of one side's slots, taken in turn up to `want` slots.
std::vector<std::int32_t> Side(const std::int32_t* muzzles, std::int32_t count, std::int32_t want) {
  std::vector<std::int32_t> out;
  for (std::int32_t i = 0; count > 0 && i < (want > count ? want : count); ++i) {
    out.push_back(muzzles[i % count]);
  }
  return out;
}

// After the stock set-up: P slots per side for an action of a ship the limit applies to.
void AddSlots(char* action) {
  if (g_projectiles.empty()) {
    return;
  }
  const char* protoAction = Field<const char*>(action, 0x04);
  const char* unit = Field<const char*>(action, 0x10);
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  // The ships the limit applies to, as the limit hook decides (its g_uhcBroadsideAction is cleared by the log hook).
  if (protoAction == nullptr || proto == nullptr ||
      (g_uhcBroadsideAll == 0 && (g_uhcBroadsideType < 0 || !kProtoIsType(proto, g_uhcBroadsideType)))) {
    return;
  }
  const auto found = g_projectiles.find({Field<std::int32_t>(proto, 0x04), Field<std::int32_t>(protoAction, 0x04)});
  const std::int32_t total = Field<std::int32_t>(action, 0x6C);
  const std::int32_t right = Field<std::int32_t>(action, 0x80);
  const std::int32_t left = total - right;
  if (found == g_projectiles.end() || right < 0 || left < 0 || Field<std::int32_t>(action, 0x78) != total ||
      (found->second <= right && found->second <= left)) {
    return;
  }
  const std::int32_t* muzzles = Field<const std::int32_t*>(action, 0x68);
  const std::vector<std::int32_t> r = Side(muzzles, right, found->second);
  const std::vector<std::int32_t> l = Side(muzzles + right, left, found->second);
  // The schedule gives a left slot the time of the right slot with its index; a left side longer than the right
  // would leave its last slots without a time (never fired), as stock never makes one.
  const std::int32_t rightCount = static_cast<std::int32_t>(r.size());
  const std::int32_t leftCount = static_cast<std::int32_t>(l.size() <= r.size() ? l.size() : r.size());
  const std::int32_t newTotal = rightCount + leftCount;
  if (!kResize(action + 0x68, newTotal, 0) || !kResize(action + 0x74, newTotal, 0)) {
    return;
  }
  auto* slots = Field<std::int32_t*>(action, 0x68);
  auto* times = Field<std::int32_t*>(action, 0x74);
  for (std::int32_t i = 0; i < newTotal; ++i) {
    slots[i] = i < rightCount ? r[i] : l[i - rightCount];
    times[i] = 0;
  }
  *reinterpret_cast<std::int32_t*>(action + 0x80) = rightCount;
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    uhc::Log(L"broadsideMuzzleLimit: unit %d (%hs), action %d: %d projectiles per side over %d right and %d left muzzles: "
             L"%d and %d slots",
             Field<std::int32_t>(unit, 0x10), ProtoName(unit), Field<std::int32_t>(protoAction, 0x04), found->second,
             right, left, rightCount, leftCount);
  }
}

// BroadsideAttack's set-up, thiscall(action, arg), through its vtable slot.
void __fastcall SetupWrapper(char* action, void*, std::int32_t arg) {
  kSetup(action, arg);
  AddSlots(action);
}

}  // namespace

extern "C" {
std::int32_t g_uhcBroadsideType = -1;    // marker unittype ID, set on each database load
std::int32_t g_uhcBroadsideAll = 0;      // 1 when no UnitType is given: every ship
std::int32_t g_uhcBroadsideLimit = 6;    // muzzles per side
const char* g_uhcBroadsideAction = nullptr;  // the action whose limit the hook set last (for "log")

void UhcBroadsideLimitHook();
void UhcBroadsideLogHook();

// Called by the log hook at the MuzzleL clamp of an action whose limit the first hook set:
// [action+80h] already holds its MuzzleR slots; leftMuzzles is the model's MuzzleL count (0 or -1
// without a model) and limit the clamp it is about to get. An action is set up when it is created,
// but the lines are capped in case something sets actions up far more often.
void __stdcall UhcBroadsideLogSetup(const char* action, std::int32_t leftMuzzles, std::int32_t limit) {
  if (g_logLines > kMaxLogLines) {
    return;
  }
  if (++g_logLines > kMaxLogLines) {
    uhc::Log(L"broadsideMuzzleLimit: %d broadside set-ups logged; the next ones are not", kMaxLogLines);
    return;
  }
  const char* unit = Field<const char*>(action, 0x10);
  const std::int32_t left = leftMuzzles <= 0 ? 0 : (leftMuzzles < limit ? leftMuzzles : limit);
  uhc::Log(L"broadsideMuzzleLimit: unit %d (%hs) has %d right and %d left muzzle slots (limit %d per side)",
           unit == nullptr ? -1 : Field<std::int32_t>(unit, 0x10), ProtoName(unit), Field<std::int32_t>(action, 0x80),
           left, limit);
}
}

namespace uhc {

Outcome ApplyBroadsideMuzzleLimit(const Config& config) {
  const auto* lines = config.All("broadsideMuzzleLimit");
  if (lines == nullptr) {
    return Outcome::kNotConfigured;
  }
  if (lines->size() != 1) {
    Log(L"broadsideMuzzleLimit: %u lines, expected one; feature not applied", static_cast<unsigned>(lines->size()));
    return Outcome::kFailed;
  }
  const Config::Args& args = lines->front();
  std::int32_t limit = 0;
  if (args.empty() || !ParseLimit(args.front(), &limit)) {
    Log(L"broadsideMuzzleLimit: expected \"broadsideMuzzleLimit <N> [UnitType] [log]\" with N from %d to %d, "
        L"got \"%hs\"; feature not applied",
        kMinLimit, kMaxLimit, args.empty() ? "" : args.front().c_str());
    return Outcome::kFailed;
  }
  std::string typeName;
  bool log = false;
  for (std::size_t i = 1; i < args.size(); ++i) {
    if (_stricmp(args[i].c_str(), "log") == 0) {
      log = true;
      g_log = true;
    } else if (typeName.empty()) {
      typeName = args[i];
    } else {
      Log(L"broadsideMuzzleLimit: unexpected argument %hs (expected: <N> [UnitType] [log]); feature not applied",
          args[i].c_str());
      return Outcome::kFailed;
    }
  }

  if (!VerifyAll("broadsideMuzzleLimit",
                 {&sites::kBroadsideInitHead, &sites::kBroadsideMuzzleCap, &sites::kBroadsideMuzzleClampR,
                  &sites::kBroadsideMuzzleReload, &sites::kBroadsideMuzzleClampL, &sites::kBroadsideSingleUseCap,
                  &sites::kBroadsideClampCold, &sites::kBroadsideSetupSlot, &sites::kArrayResize})) {
    return Outcome::kFailed;
  }

  g_uhcBroadsideLimit = limit;
  g_uhcBroadsideAll = typeName.empty() ? 1 : 0;
  if (!typeName.empty() && !RequestAbstractUnitType(typeName.c_str(), &g_uhcBroadsideType)) {
    return Outcome::kFailed;
  }
  // mov esi,6 at 0x5033D5, six bytes into the site.
  if (!WriteJmp(sites::kBroadsideMuzzleCap.va + 6, reinterpret_cast<const void*>(&UhcBroadsideLimitHook), 5)) {
    return Outcome::kFailed;
  }
  // The MuzzleL clamp, cmp eax,esi / mov [esp+1Ch],eax (6 bytes) before the jg at 0x5034E8.
  if (log && !WriteJmp(sites::kBroadsideMuzzleClampL.va, reinterpret_cast<const void*>(&UhcBroadsideLogHook), 6)) {
    return Outcome::kFailed;
  }
  // <NumberProjectiles>: the tag, and the set-up's vtable slot.
  if (!OnDatabaseLoad(&ForgetProjectiles) || !AddActionTagHandler(&ReadProjectiles) ||
      !WriteDword(kSetupSlot, static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&SetupWrapper)))) {
    return Outcome::kFailed;
  }
  if (typeName.empty()) {
    Log(L"broadsideMuzzleLimit: every ship uses up to %d muzzles per side in a broadside (stock 6; "
        L"SingleUsePlayer attacks keep 1), and <NumberProjectiles> fires that many per side over its muzzles%ls "
        L"(multiplayer unverified)",
        limit, log ? L", every set-up logged" : L"");
  } else {
    Log(L"broadsideMuzzleLimit: ships of unittype %hs use up to %d muzzles per side in a broadside (stock 6; "
        L"SingleUsePlayer attacks keep 1), and <NumberProjectiles> fires that many per side over its muzzles%ls "
        L"(multiplayer unverified)",
        typeName.c_str(), limit, log ? L", every set-up logged" : L"");
  }
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/broadside_hooks.asm

```asm
; Hooks for broadsideMuzzleLimit. Entered through a jmp written over the stock code; each leaves
; through an explicit jmp to a verified continuation (docs/engine-symbols.md, "Broadside attacks").
.686
.model flat, c
option casemap :none

include common.inc

EXTERNDEF g_uhcBroadsideType:SDWORD     ; marker unittype ID, set on each database load; -1 before
EXTERNDEF g_uhcBroadsideAll:DWORD       ; 1 when no UnitType is given: every ship gets the limit
EXTERNDEF g_uhcBroadsideLimit:DWORD     ; muzzles per side, 1..255
EXTERNDEF g_uhcBroadsideAction:DWORD    ; the action whose limit the hook set last, else 0

UhcBroadsideLogSetup PROTO STDCALL action:DWORD, leftMuzzles:DWORD, limit:DWORD

.data
protoIsType     dd 0044D7FAh    ; bool thiscall(proto, int unitTypeId): proto IDs and abstract types
limitNext       dd 005033DAh    ; mov [esp+0Ch],esi (the limit, kept in a local) / je 503424h
clampLNext      dd 005034E8h    ; jg 6A8252h: more MuzzleL points than the limit -> count = limit

.code

; Replaces 0x5033D5 (mov esi,6) in FUN_0050339A, the set-up of a BroadsideAttack action, where ESI
; becomes the most muzzles per side that get a firing slot. EDI = the action; its owner unit
; [edi+10h] and the owner's proto were tested non-null, and the proto is a Ship (0x5033AA..0x5033C9).
; ECX = [edi+4], the proto action, and ZF comes from its test at 0x5033D2: the je at 0x5033DE and
; the mov edx,ecx at 0x5033E9 read them. The caller's ESI is already pushed (0x5033D4); EAX and EDX
; are written before they are read on both paths. A marked owner (or any ship, without a UnitType)
; gets the configured limit; any other owner keeps the stock 6. A <SingleUsePlayer> action still
; drops it to 1 after the continuation (0x5033E0 / 0x6A8236).
UhcBroadsideLimitHook PROC
    TRACE_ONCE "broadsideMuzzleLimit (0x5033D5)"
    mov esi, 6                      ; stolen 0x5033D5: the stock limit
    mov g_uhcBroadsideAction, 0
    cmp g_uhcBroadsideAll, 0
    jne setLimit
    cmp g_uhcBroadsideType, 0
    jl done                         ; marker not resolved yet: stock
    push ecx                        ; the proto action, read again after the continuation
    mov ecx, dword ptr [edi+10h]    ; owner unit
    test ecx, ecx
    je restore
    mov ecx, dword ptr [ecx+5Ch]    ; owner proto
    test ecx, ecx
    je restore
    push g_uhcBroadsideType
    call protoIsType                ; saves ESI; clobbers only EAX, ECX, EDX
    test al, al
    je restore
    pop ecx
setLimit:
    mov esi, g_uhcBroadsideLimit
    mov g_uhcBroadsideAction, edi
    jmp done
restore:
    pop ecx
done:
    test ecx, ecx                   ; the stock ZF of 0x5033D2, for the je at 0x5033DE
    jmp limitNext
UhcBroadsideLimitHook ENDP

; Replaces 0x5034E2..0x5034E7 (cmp eax,esi / mov [esp+1Ch],eax) in the same function, only with
; "log": the MuzzleL clamp. EAX = the MuzzleL points of the owner's model, ESI = the limit (1 for a
; <SingleUsePlayer> action), EDI = the action, whose MuzzleR slots are already counted in
; [edi+80h] (0x5034BA). For the action the hook above gave the configured limit, logs the set-up,
; then re-executes both instructions: the jg at 0x5034E8 reads the flags of the compare.
UhcBroadsideLogHook PROC
    TRACE_ONCE "broadsideMuzzleLimit log (0x5034E2)"
    cmp edi, g_uhcBroadsideAction
    jne stock
    pushad
    push esi                        ; the limit
    push eax                        ; MuzzleL points
    push edi                        ; the action
    call UhcBroadsideLogSetup
    popad
    mov g_uhcBroadsideAction, 0
stock:
    cmp eax, esi                    ; stolen 0x5034E2
    mov dword ptr [esp+1Ch], eax    ; stolen 0x5034E4: the MuzzleL count, in the argument slot
    jmp clampLNext
UhcBroadsideLogHook ENDP

END
```

## broadsideSoundSet

Contract: [broadsideSoundSet](../porting-to-another-dll.md#broadsidesoundset).

Besides the core helpers, it needs: [`actiontags.h`](helpers.md#action-tags), [`unittypes.h`](helpers.md#extra-abstract-unit-types).

Sites: `BroadsideSound` `0x4CECBD` (8 B), `BroadsideSoundName` `0xBA1D5C` (16 B).

### src/features/broadsidesound.cpp

```cpp
// broadsideSoundSet [log]: an attack of the broadside class (a tactics <type>BroadsideAttack</type>, ships' cannon
// volleys) plays the sound set its action names in <BroadsideSoundSet> at each shot, in place of "ShipCannonShoot".
//
// Stock: the broadside fire step calls FUN_004CEB37 (its only caller, 0x4CEA02) for the effect of each shot, just before
// the launch 0x4CEA43: the muzzle effect "NavelCannon" (0xBA1D6C) through 0x4828E6, then 0x4AA24C(game, position
// [unit+14h], "ShipCannonShoot" (0xBA1D5C, pushed at 0x4CECBD), extra), which plays a sound set by name. The name is
// the only one pushed there: every broadside shot of every ship sounds the same, whatever its projectile.
//
// The hook (hooks/broadsidesound_hooks.asm) replaces that push: UhcBroadsideSoundName(unit action) finds the tag of
// {[[ua+10h]+5Ch]+4 proto ID, [[ua+4]+4] action name index}, the pair every player's copy keeps, and gives its name,
// or the stock one. A mod's rocket ships can be Frigates whose home city card swaps their broadside actions for
// rocket ones (both of type BroadsideAttack): the action, not the proto, tells them apart, so the tag belongs to the
// action.
#include <windows.h>

#include <compare>
#include <cstdint>
#include <cwchar>
#include <map>
#include <string>

#include "../actiontags.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../unittypes.h"

extern "C" {
void UhcBroadsideSoundHook();  // hooks/broadsidesound_hooks.asm
}

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +140h database
const char* const kStockSound = reinterpret_cast<const char*>(0x00BA1D5C);  // "ShipCannonShoot"
constexpr std::size_t kMaxName = 63;
constexpr unsigned kMaxTagLines = 100;
constexpr unsigned kMaxInvalidLines = 50;
constexpr unsigned kMaxShotLines = 12;

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

const wchar_t* ActionName(std::int32_t index) {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  const char* database = game == nullptr ? nullptr : Field<const char*>(game, 0x140);
  if (database == nullptr || index < 0 || index >= Field<std::int32_t>(database, 0x1FDC)) {
    return L"?";
  }
  const wchar_t* name = Field<const wchar_t* const*>(database, 0x1FD8)[index];
  return name != nullptr ? name : L"?";
}

const char* ProtoName(const char* proto) {
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name != nullptr ? name : "?";
}

struct ActionKey {
  std::int32_t proto;
  std::int32_t name;
  auto operator<=>(const ActionKey&) const = default;
};

enum class Known { kUnchecked, kYes, kNo };

struct Entry {
  std::string sound;
  Known known = Known::kUnchecked;
  unsigned shotLines = 0;
};

// The sound manager's sets by name, as 0x597C56 (the play by name that 0x4AA24C reaches) looks one up: the manager
// [game+950h], its set table [+4], a BString of the name (0x401ECA, thiscall(this, const char*), ret 4; freed by
// 0x4010CA) and 0x468E7D (thiscall(table, const BString*), ret 4), the set or 0. kUnchecked when there is no table.
struct BString {
  void* text = nullptr;
};
using BStringFromFn = BString*(__thiscall*)(BString* self, const char* text);
using BStringFreeFn = void(__thiscall*)(BString* self);
using SoundSetFindFn = const void*(__thiscall*)(const void* table, const BString* name);
const auto kBStringFrom = reinterpret_cast<BStringFromFn>(0x00401ECA);
const auto kBStringFree = reinterpret_cast<BStringFreeFn>(0x004010CA);
const auto kSoundSetFind = reinterpret_cast<SoundSetFindFn>(0x00468E7D);

Known SoundSetKnown(const char* name) {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  const char* manager = game == nullptr ? nullptr : Field<const char*>(game, 0x950);
  const char* table = manager == nullptr ? nullptr : Field<const char*>(manager, 0x04);
  if (table == nullptr) {
    return Known::kUnchecked;
  }
  BString text;
  kBStringFrom(&text, name);
  const void* set = kSoundSetFind(table, &text);
  kBStringFree(&text);
  return set != nullptr ? Known::kYes : Known::kNo;
}

// Filled while the data loads (a later tag of the same action wins), read on the game thread at each broadside shot.
// The strings do not move while the game runs: the map only changes during a data load.
std::map<ActionKey, Entry> g_entries;
bool g_log = false;
unsigned g_tagLines = 0;
unsigned g_invalidLines = 0;
unsigned g_shotLines = 0;

void ResetForDataLoad(char*) {
  g_entries.clear();
  g_tagLines = 0;
  g_invalidLines = 0;
  g_shotLines = 0;
}

// A sound set name: printable ASCII, no spaces, as the sound set files write them.
bool ParseName(const wchar_t* text, std::string* out) {
  if (text == nullptr) {
    return false;
  }
  while (*text == L' ' || *text == L'\t' || *text == L'\r' || *text == L'\n') {
    ++text;
  }
  std::wstring word(text);
  while (!word.empty() && (word.back() == L' ' || word.back() == L'\t' || word.back() == L'\r' || word.back() == L'\n')) {
    word.pop_back();
  }
  if (word.empty() || word.size() > kMaxName) {
    return false;
  }
  std::string name;
  for (wchar_t c : word) {
    if (c <= L' ' || c > L'~') {
      return false;
    }
    name.push_back(static_cast<char>(c));
  }
  *out = name;
  return true;
}

void ActionTagRead(const uhc::ActionTag& tag) {
  if (_wcsicmp(tag.name, L"BroadsideSoundSet") != 0) {
    return;
  }
  const wchar_t* source = tag.source == uhc::ActionSource::kTactics ? L"tactics" : L"protoy";
  const wchar_t* text = tag.text == nullptr ? L"" : tag.text;
  const ActionKey key{Field<std::int32_t>(tag.proto, 0x04), Field<std::int32_t>(tag.action, 0x04)};
  if (key.name < 0) {
    if (g_invalidLines < kMaxInvalidLines) {
      ++g_invalidLines;
      uhc::Log(L"broadsideSoundSet: %hs (%ls): <BroadsideSoundSet> before the action's <name>; ignored (put <name> "
               L"first)", ProtoName(tag.proto), source);
    }
    return;
  }
  std::string name;
  if (!ParseName(text, &name)) {
    if (g_invalidLines < kMaxInvalidLines) {
      ++g_invalidLines;
      uhc::Log(L"broadsideSoundSet: %hs/%ls (%ls): <BroadsideSoundSet>%ls</BroadsideSoundSet> is not a sound set name "
               L"(1 to %u characters, no spaces); ignored", ProtoName(tag.proto), ActionName(key.name), source, text,
               static_cast<unsigned>(kMaxName));
    }
    return;
  }
  g_entries[key].sound = name;
  if (g_log && g_tagLines < kMaxTagLines) {
    ++g_tagLines;
    uhc::Log(L"broadsideSoundSet: %hs/%ls (%ls): %hs", ProtoName(tag.proto), ActionName(key.name), source,
             name.c_str());
  }
}

}  // namespace

extern "C" {

// From the hook at 0x4CECBD: the sound set of this broadside shot.
const char* __stdcall UhcBroadsideSoundName(const char* unitAction) {
  if (unitAction == nullptr || g_entries.empty()) {
    return kStockSound;
  }
  const char* action = Field<const char*>(unitAction, 0x04);
  const char* unit = Field<const char*>(unitAction, 0x10);
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  if (action == nullptr || proto == nullptr) {
    return kStockSound;
  }
  const auto found = g_entries.find(ActionKey{Field<std::int32_t>(proto, 0x04), Field<std::int32_t>(action, 0x04)});
  if (found == g_entries.end()) {
    return kStockSound;
  }
  Entry& entry = found->second;
  if (entry.known == Known::kUnchecked) {
    entry.known = SoundSetKnown(entry.sound.c_str());
    if (entry.known == Known::kNo) {
      uhc::Log(L"broadsideSoundSet: %hs/%ls: no sound set is named %hs; its broadsides play ShipCannonShoot",
               ProtoName(proto), ActionName(Field<std::int32_t>(action, 0x04)), entry.sound.c_str());
    }
  }
  if (entry.known == Known::kNo) {
    return kStockSound;
  }
  if (g_log && g_shotLines < kMaxShotLines && entry.shotLines < 3) {
    ++g_shotLines;
    ++entry.shotLines;
    uhc::Log(L"broadsideSoundSet: unit %d (%hs/%ls) fires: sound set %hs", Field<std::int32_t>(unit, 0x10),
             ProtoName(proto), ActionName(Field<std::int32_t>(action, 0x04)), entry.sound.c_str());
  }
  return entry.sound.c_str();
}

}  // extern "C"

namespace uhc {

Outcome ApplyBroadsideSoundSet(const Config& config) {
  const Config::Args* args = config.First("broadsideSoundSet");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else {
      Log(L"broadsideSoundSet: unexpected argument %hs (expected: [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll("broadsideSoundSet", {&sites::kBroadsideSound, &sites::kBroadsideSoundName}) ||
      !OnDatabaseLoad(&ResetForDataLoad) || !AddActionTagHandler(&ActionTagRead)) {
    return Outcome::kFailed;
  }
  // push 0BA1D5Ch (5 B) at 0x4CECBD, the name of the broadside shot's sound set.
  if (!WriteJmp(sites::kBroadsideSound.va, reinterpret_cast<const void*>(&UhcBroadsideSoundHook), 5)) {
    return Outcome::kFailed;
  }
  Log(L"broadsideSoundSet: broadside shots play their action's <BroadsideSoundSet> (default ShipCannonShoot)%ls",
      g_log ? L"; tags and the first shots logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/broadsidesound_hooks.asm

```asm
; The hook of broadsideSoundSet (features/broadsidesound.cpp): the sound set of a broadside shot, entered through a jmp
; written over the stock push of its name and left through an explicit jmp to the verified continuation.
.686
.model flat, c
option casemap :none

include common.inc

UhcBroadsideSoundName PROTO STDCALL :DWORD

.data
soundNext       dd 004CECC2h    ; add edx,14h: the unit's position, then push edx / call 4AA24Ch

.code

; Replaces push 0BA1D5Ch ("ShipCannonShoot", 5 bytes) at 0x4CECBD, in FUN_004CEB37, the broadside fire step's effect
; of one shot (its only caller 0x4CEA02, before the launch 0x4CEA43): EDI = the unit action (the ECX of the call),
; EDX = its unit [edi+10h], ECX = the game [0C66234h], the third argument of 0x4AA24C already pushed. The hook pushes
; the name UhcBroadsideSoundName gives (the stock one when the action has no <BroadsideSoundSet>) and goes on at
; 0x4CECC2, which writes EDX and pushes it, then calls 0x4AA24C(game, position, name, extra). EAX is not read before
; that call writes it; no x87 value is live (the angle was stored at 0x4CEC0D).
UhcBroadsideSoundHook PROC
    TRACE_ONCE "broadsideSoundSet (0x4CECBD)"
    push ecx
    push edx
    push edi
    call UhcBroadsideSoundName          ; EAX = the set's name, ASCII
    pop edx
    pop ecx
    push eax
    jmp soundNext
UhcBroadsideSoundHook ENDP

END
```

## broadsideArc and broadsideBothSides

Contract: [broadsideArc and broadsideBothSides](../porting-to-another-dll.md#broadsidearc-and-broadsidebothsides).

Besides the core helpers, it needs: [`actiontags.h`](helpers.md#action-tags), [`unittypes.h`](helpers.md#extra-abstract-unit-types).

Sites: `BroadsideSideEnd` `0x4C139A` (15 B), `BroadsideArcTest` `0x4CE9E3` (8 B).

### src/features/broadsidearc.cpp

```cpp
// broadsideArc [log] and broadsideBothSides [log]: a ship's broadside (an action of type BroadsideAttack, the normal
// ranged attack of most ships) fires each cannon only at what lies in front of it, and fires its other side too.
//
// Stock (FUN_004C1290, the fire step; the update 0x4C0EB6 / 0x4C0EDB): every update the ship is turned to put its
// target abeam (0x4C1020: the nearer beam, through 0x4C0FF8, gradual above 2 degrees), and the fire step runs at once,
// whatever the turn: it takes the side from the sign of cross(direction to the target, the unit's forward [unit+20h] /
// [unit+28h]) (>= 0: the MuzzleR slots 0..[ua+80h]-1, < 0: the MuzzleL slots after them) and fires every due slot of
// that side (time [ua+74h][i] != 0 and <= now) at its one target [ua+14h]: the muzzle's world position from 0x4A98C2,
// the shot's effect 0x4CEB37, the launch object's start [[ua+94h]+38h], the launch 0x499422, the time zeroed. A slot
// not yet due clears the "all fired" byte; when every slot of the side has fired, 0x4CEE48 times a new volley. There is
// no angle limit (a target dead ahead gets a full side, fired while the ship is still turning), and the other side
// never fires.
//
// broadsideArc: an action with <BroadsideArc>D</BroadsideArc> (degrees each side of square, 1 to 90) fires a cannon
// only when the line from its muzzle to the target is within D degrees of that side's beam. A cannon that does not bear
// keeps its slot due and clears the "all fired" byte (the stock path of a slot not yet due, 0x4C1388), so it fires as
// soon as the turn brings it to bear, and the next volley is timed only once the whole side has fired. Hook: the test
// of the muzzle lookup's result at 0x4CE9E3.
//
// broadsideBothSides: an action with <BroadsideBothSides>1</BroadsideBothSides> also fires the other side's due slots,
// after the stock side, at the best target on that side: the stock target finder [world+184h] (as the auto-attack and
// multiLaunchpoint use it) ranks the units near the ship; the first one this same action would attack, alive, seen,
// in range and on that side (within the action's <BroadsideArc> of the beam, when it has one) is taken. Each of its due
// slots fires as the stock side does (the same muzzle lookup, effect and launch, and broadsideArc per cannon). The two
// sides share the stock timing (0x4CEE48 gives slot i and slot i + [ua+80h] the same time). A side with no target
// waits 250 ms of game time before it looks again. Hook: the end of the side's loop, 0x4C139A.
//
// Everything is read from game state (unit IDs, game time, the action's arrays), the same on every machine.
#include <windows.h>

#include <cmath>
#include <compare>
#include <cstdint>
#include <cstdlib>
#include <cwchar>
#include <map>

#include "../actiontags.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../unittypes.h"

extern "C" {
void UhcBroadsideArcHook();   // hooks/broadsidearc_hooks.asm
void UhcBroadsideBothHook();  // hooks/broadsidearc_hooks.asm
}

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +140h database
constexpr std::uint32_t kMuzzleRTypeAddr = 0x00D6F6A8;  // ptr to int32 MuzzleR attach type (0x4CE94C)
constexpr std::uint32_t kMuzzleLTypeAddr = 0x00D6F6B0;  // ptr to int32 MuzzleL attach type (0x4CE9B6)
constexpr float kPi = 3.14159265358979323846f;
constexpr std::int32_t kRetryMs = 250;
constexpr float kSearchSlack = 12.0f;
constexpr unsigned kMaxTagLines = 200;
constexpr unsigned kMaxShotLines = 400;

struct IdList {
  std::int32_t* data;
  std::int32_t count;
  std::int32_t capacity;
};

// 0x4A98C2: thiscall(unit, attach type, muzzle index (a byte), out position, out, out, out, 1, 1), ret 20h.
using MuzzleFn = bool(__thiscall*)(char* unit, std::int32_t type, std::int32_t index, float* pos, float* a, float* b,
                                   float* c, std::int32_t one, std::int32_t one2);
// 0x4CEB37: thiscall(unit action, target, position, the 3rd, 2nd and 4th outs of the muzzle lookup), ret 14h.
using ShotEffectFn = void(__thiscall*)(char* unitAction, char* target, float* pos, float* b, float* a, float* c);
// 0x499422: thiscall(unit action, unit, target, 0, 0, launch object), ret 14h.
using LaunchFn = bool(__thiscall*)(char* unitAction, char* unit, char* target, std::int32_t, std::int32_t, char* obj);
using UnitsNearFn = std::int32_t(__thiscall*)(const char* world, const float* point, float radius, char precise,
                                             IdList* out);
using SeeableFn = bool(__thiscall*)(const char* unit, std::int32_t player);
using FinderResetFn = void(__thiscall*)(char* finder);
using FinderRunFn = bool(__thiscall*)(char* finder, IdList* candidates, const char* attacker);
using AliveFn = bool(__thiscall*)(const char* unit);
using InRangeFn = bool(__thiscall*)(const char* unit, const char* target, float range);

const auto kMuzzle = reinterpret_cast<MuzzleFn>(0x004A98C2);
const auto kShotEffect = reinterpret_cast<ShotEffectFn>(0x004CEB37);
const auto kLaunch = reinterpret_cast<LaunchFn>(0x00499422);
const auto kUnitsNear = reinterpret_cast<UnitsNearFn>(0x004A1C55);
const auto kIsSeeable = reinterpret_cast<SeeableFn>(0x0048A9EF);
const auto kFinderReset = reinterpret_cast<FinderResetFn>(0x00492716);
const auto kFinderRun = reinterpret_cast<FinderRunFn>(0x0049A098);

template <typename T>
T Field(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

template <typename T>
T& FieldMut(void* base, std::uint32_t offset) {
  return *reinterpret_cast<T*>(static_cast<char*>(base) + offset);
}

template <typename Fn>
Fn Virtual(const char* object, std::uint32_t slot) {
  return reinterpret_cast<Fn>(Field<const void* const*>(object, 0)[slot / 4]);
}

const char* Game() { return *reinterpret_cast<const char* const*>(kGameGlobal); }

const char* World() {
  const char* game = Game();
  return game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
}

const wchar_t* ActionName(std::int32_t index) {
  const char* game = Game();
  const char* db = game == nullptr ? nullptr : Field<const char*>(game, 0x140);
  if (db == nullptr || index < 0 || index >= Field<std::int32_t>(db, 0x1FDC)) {
    return L"?";
  }
  const wchar_t* name = Field<const wchar_t* const*>(db, 0x1FD8)[index];
  return name != nullptr ? name : L"?";
}

const char* ProtoName(const char* proto) {
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name != nullptr ? name : "?";
}

char* UnitById(const char* world, std::int32_t id) {
  if (world == nullptr || id < 0 || (id & 0x3FFFF) >= Field<std::int32_t>(world, 0x10)) {
    return nullptr;
  }
  char* unit = Field<char* const*>(world, 0x0C)[id & 0x3FFFF];
  return unit != nullptr && Field<std::int32_t>(unit, 0x10) == id ? unit : nullptr;
}

bool Alive(const char* unit) { return Virtual<AliveFn>(unit, 0xA4)(unit); }

bool Inside(const char* unit) {
  const char* manager = Field<const char*>(unit, 0x58);
  const char* current = manager == nullptr ? nullptr : Field<const char*>(manager, 0x24);
  return current != nullptr && Field<std::uint8_t>(current, 0x60) == 0x2B;
}

std::int32_t AttachType(std::uint32_t addr) {
  const std::int32_t* ptr = *reinterpret_cast<const std::int32_t* const*>(addr);
  return ptr != nullptr ? *ptr : -1;
}

// ----- Tags --------------------------------------------------------------------------------------------------

struct ActionKey {
  std::int32_t proto;
  std::int32_t name;
  auto operator<=>(const ActionKey&) const = default;
};

struct ArcLimit {
  float degrees = 0.0f;
  float cosine = 1.0f;
};

bool g_arcOn = false;
bool g_bothOn = false;
bool g_arcLog = false;
bool g_bothLog = false;
std::map<ActionKey, ArcLimit> g_arcs;           // filled while the data loads
std::map<ActionKey, bool> g_both;          // idem
std::map<std::int32_t, std::int32_t> g_retry;  // unit ID -> game time before which its other side does not look again
std::int32_t g_lastNow = -1;
IdList g_nearIds = {nullptr, 0, 0};
unsigned g_tagLines = 0;
unsigned g_arcLines = 0;
unsigned g_bothLines = 0;
bool g_resetAdded = false;
bool g_tagHandlerAdded = false;

void ResetForDataLoad(char*) {
  g_arcs.clear();
  g_both.clear();
  g_retry.clear();
  g_lastNow = -1;
  g_tagLines = 0;
  g_arcLines = 0;
  g_bothLines = 0;
}

bool ParseNumber(const wchar_t* text, float* out) {
  if (text == nullptr) {
    return false;
  }
  wchar_t* end = nullptr;
  const double value = std::wcstod(text, &end);
  if (end == text) {
    return false;
  }
  while (*end == L' ' || *end == L'\t' || *end == L'\r' || *end == L'\n') {
    ++end;
  }
  if (*end != L'\0') {
    return false;
  }
  *out = static_cast<float>(value);
  return true;
}

void ActionTagRead(const uhc::ActionTag& tag) {
  const bool isArc = _wcsicmp(tag.name, L"BroadsideArc") == 0;
  const bool isBoth = _wcsicmp(tag.name, L"BroadsideBothSides") == 0;
  if ((!isArc || !g_arcOn) && (!isBoth || !g_bothOn)) {
    return;
  }
  const wchar_t* source = tag.source == uhc::ActionSource::kTactics ? L"tactics" : L"protoy";
  const wchar_t* text = tag.text == nullptr ? L"" : tag.text;
  const ActionKey key{Field<std::int32_t>(tag.proto, 0x04), Field<std::int32_t>(tag.action, 0x04)};
  const wchar_t* keyName = isArc ? L"broadsideArc" : L"broadsideBothSides";
  if (key.name < 0) {
    if (g_tagLines < kMaxTagLines) {
      ++g_tagLines;
      uhc::Log(L"%ls: %hs (%ls): <%ls> before the action's <name>; ignored (put <name> first)", keyName,
               ProtoName(tag.proto), source, tag.name);
    }
    return;
  }
  float value = 0.0f;
  if (isArc) {
    if (!ParseNumber(text, &value) || !(value >= 1.0f && value <= 90.0f)) {
      if (g_tagLines < kMaxTagLines) {
        ++g_tagLines;
        uhc::Log(L"broadsideArc: %hs/%ls (%ls): <BroadsideArc>%ls</BroadsideArc> is not 1 to 90 degrees; ignored",
                 ProtoName(tag.proto), ActionName(key.name), source, text);
      }
      return;
    }
    ArcLimit arc;
    arc.degrees = value;
    arc.cosine = std::cos(value * kPi / 180.0f);
    g_arcs[key] = arc;
  } else {
    if (!ParseNumber(text, &value) || (value != 0.0f && value != 1.0f)) {
      if (g_tagLines < kMaxTagLines) {
        ++g_tagLines;
        uhc::Log(L"broadsideBothSides: %hs/%ls (%ls): <BroadsideBothSides>%ls</BroadsideBothSides> is not 0 or 1; "
                 L"ignored", ProtoName(tag.proto), ActionName(key.name), source, text);
      }
      return;
    }
    if (value == 1.0f) {
      g_both[key] = true;
    } else {
      g_both.erase(key);
    }
  }
  if ((isArc ? g_arcLog : g_bothLog) && g_tagLines < kMaxTagLines) {
    ++g_tagLines;
    uhc::Log(L"%ls: %hs/%ls (%ls): %ls", keyName, ProtoName(tag.proto), ActionName(key.name), source, text);
  }
}

ActionKey KeyOf(const char* unitAction) {
  const char* action = Field<const char*>(unitAction, 0x04);
  const char* unit = Field<const char*>(unitAction, 0x10);
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  if (action == nullptr || proto == nullptr) {
    return ActionKey{-1, -1};
  }
  return ActionKey{Field<std::int32_t>(proto, 0x04), Field<std::int32_t>(action, 0x04)};
}

const ArcLimit* ArcOf(const ActionKey& key) {
  if (!g_arcOn) {
    return nullptr;
  }
  const auto found = g_arcs.find(key);
  return found == g_arcs.end() ? nullptr : &found->second;
}

// ----- Geometry ----------------------------------------------------------------------------------------------

// The beam of a side, in the ground plane: the unit vector whose cross with the forward, as the fire step computes it
// (dx * fz - dz * fx), is +1 for the right side (MuzzleR) and -1 for the left.
void Beam(const char* unit, bool right, float* bx, float* bz) {
  float fx = Field<float>(unit, 0x20);
  float fz = Field<float>(unit, 0x28);
  const float len = std::sqrt(fx * fx + fz * fz);
  if (len > 1e-6f) {
    fx /= len;
    fz /= len;
  }
  *bx = right ? fz : -fz;
  *bz = right ? -fx : fx;
}

// The stock side choice of 0x4C1290: true for the right side (slots 0..[ua+80h]-1).
bool RightSide(const char* unit, const float* point) {
  const float dx = point[0] - Field<float>(unit, 0x14);
  const float dz = point[2] - Field<float>(unit, 0x1C);
  return dx * Field<float>(unit, 0x28) - dz * Field<float>(unit, 0x20) >= 0.0f;
}

// Cosine of the angle between the beam and the line from `from` to `to`, in the ground plane (1 when they coincide).
float BeamCosine(const char* unit, bool right, const float* from, const float* to) {
  float bx = 0.0f;
  float bz = 0.0f;
  Beam(unit, right, &bx, &bz);
  const float dx = to[0] - from[0];
  const float dz = to[2] - from[2];
  const float len = std::sqrt(dx * dx + dz * dz);
  if (len < 1e-3f) {
    return 1.0f;
  }
  return (dx * bx + dz * bz) / len;
}

float Degrees(float cosine) {
  if (cosine > 1.0f) cosine = 1.0f;
  if (cosine < -1.0f) cosine = -1.0f;
  return std::acos(cosine) * 180.0f / kPi;
}

// ----- broadsideBothSides ------------------------------------------------------------------------------------

// The stock fire step's power test (0x4CEF47): an ability's launch object fires one volley and stops.
bool IsPowerVolley(const char* obj) {
  if (obj == nullptr || Field<std::uint32_t>(obj, 0x30) <= 2) {
    return false;
  }
  const std::uint8_t* bits = Field<const std::uint8_t*>(obj, 0x2C);
  return bits != nullptr && (bits[0] & 4) != 0;
}

char* PickOtherSideTarget(const char* world, char* unit, char* unitAction, const char* mainTarget, bool right,
                          const ArcLimit* arc) {
  const char* player = Field<const char*>(unit, 0x44);
  const char* proto = Field<const char*>(unit, 0x5C);
  const char* tacticsAction = Field<const char*>(unitAction, 0x04);
  char* finder = Field<char*>(world, 0x184);
  if (player == nullptr || proto == nullptr || tacticsAction == nullptr || finder == nullptr) {
    return nullptr;
  }
  const std::int32_t playerId = Field<std::int32_t>(player, 0x00);
  float maxRange = Field<float>(unitAction, 0x24);
  if (!(maxRange > 0.0f)) {
    return nullptr;
  }
  const float obsX = Field<float>(proto, 0x88);
  const float obsZ = Field<float>(proto, 0x8C);
  const float queryRadius = maxRange + (obsX > obsZ ? obsX : obsZ) + kSearchSlack;
  const float* center = reinterpret_cast<const float*>(unit + 0x14);

  g_nearIds.count = 0;
  kUnitsNear(world, center, queryRadius, 1, &g_nearIds);
  if (g_nearIds.count <= 0) {
    return nullptr;
  }
  // The finder set up as the auto-attack does (0x492531..0x4A1523), as multiLaunchpoint does.
  kFinderReset(finder);
  FieldMut<std::uint8_t>(finder, 0x8C) = 1;
  FieldMut<std::uint8_t>(finder, 0x8E) = playerId > 0 ? 0 : 1;
  FieldMut<std::uint8_t>(finder, 0x93) = 1;
  kFinderRun(finder, &g_nearIds, unit);

  char* picked = nullptr;
  const std::int32_t count = Field<std::int32_t>(finder, 0x04);
  const char* entries = Field<const char*>(finder, 0x00);
  const std::int32_t actionIndex = Field<std::int32_t>(tacticsAction, 0x00);
  const std::int32_t selfId = Field<std::int32_t>(unit, 0x10);
  const auto inRange = Virtual<InRangeFn>(unit, 0xCC);
  for (std::int32_t i = 0; entries != nullptr && i < count; ++i) {
    const char* entry = entries + i * 0x38;
    const std::int32_t candId = Field<std::int32_t>(entry, 0x00);
    if (candId == selfId || Field<std::int32_t>(entry, 0x04) != actionIndex) {
      continue;
    }
    char* cand = UnitById(world, candId);
    if (cand == nullptr || cand == mainTarget || !Alive(cand) || Inside(cand)) {
      continue;
    }
    const float* cpos = reinterpret_cast<const float*>(cand + 0x14);
    if (RightSide(unit, cpos) != right) {
      continue;
    }
    if (arc != nullptr && BeamCosine(unit, right, center, cpos) < arc->cosine) {
      continue;
    }
    if (!inRange(unit, cand, maxRange) || !kIsSeeable(cand, playerId)) {
      continue;
    }
    picked = cand;
    break;
  }
  FieldMut<std::int32_t>(finder, 0x04) = 0;
  return picked;
}

}  // namespace

extern "C" {

// From the hook at 0x4CE9E3, after the muzzle lookup of slot `slot` succeeded: 1 to fire it, 0 to keep it due.
std::int32_t __stdcall UhcBroadsideArcAllows(char* unitAction, std::int32_t slot, char* target, const float* muzzle) {
  if (unitAction == nullptr || target == nullptr || muzzle == nullptr || g_arcs.empty()) {
    return 1;
  }
  const ArcLimit* arc = ArcOf(KeyOf(unitAction));
  if (arc == nullptr) {
    return 1;
  }
  const char* unit = Field<const char*>(unitAction, 0x10);
  const bool right = slot < Field<std::int32_t>(unitAction, 0x80);
  const float cosine = BeamCosine(unit, right, muzzle, reinterpret_cast<const float*>(target + 0x14));
  const bool fires = cosine >= arc->cosine;
  if (g_arcLog && g_arcLines < kMaxShotLines) {
    ++g_arcLines;
    const char* world = World();
    uhc::Log(L"broadsideArc: %d ms unit %d (%hs/%ls) slot %d (%ls) -> target %d: %.1f deg off the beam, arc %.0f: %ls",
             world != nullptr ? Field<std::int32_t>(world, 0x108) : 0, Field<std::int32_t>(unit, 0x10),
             ProtoName(Field<const char*>(unit, 0x5C)), ActionName(Field<std::int32_t>(Field<const char*>(unitAction, 0x04), 0x04)),
             slot, right ? L"right" : L"left", Field<std::int32_t>(target, 0x10), static_cast<double>(Degrees(cosine)),
             static_cast<double>(arc->degrees), fires ? L"fires" : L"holds");
  }
  return fires ? 1 : 0;
}

// From the hook at 0x4C139A, after the stock side's loop: the other side's due slots, at a target of their own.
void __stdcall UhcBroadsideOtherSide(char* unitAction, char* mainTarget) {
  if (!g_bothOn || unitAction == nullptr || mainTarget == nullptr || g_both.empty()) {
    return;
  }
  const ActionKey key = KeyOf(unitAction);
  if (g_both.find(key) == g_both.end()) {
    return;
  }
  char* unit = Field<char*>(unitAction, 0x10);
  char* obj = Field<char*>(unitAction, 0x94);
  const char* world = World();
  if (unit == nullptr || obj == nullptr || world == nullptr || IsPowerVolley(obj)) {
    return;
  }
  const std::int32_t now = Field<std::int32_t>(world, 0x108);
  if (now < g_lastNow) {
    g_retry.clear();  // a new game or a load
  }
  g_lastNow = now;

  const std::int32_t rightCount = Field<std::int32_t>(unitAction, 0x80);
  const std::int32_t muzzleCount = Field<std::int32_t>(unitAction, 0x6C);
  const std::int32_t timeCount = Field<std::int32_t>(unitAction, 0x78);
  const std::int32_t total = muzzleCount < timeCount ? muzzleCount : timeCount;
  const bool mainRight = RightSide(unit, reinterpret_cast<const float*>(mainTarget + 0x14));
  const bool right = !mainRight;
  const std::int32_t first = right ? 0 : rightCount;
  const std::int32_t last = right ? rightCount : total;  // exclusive
  std::uint32_t* times = Field<std::uint32_t*>(unitAction, 0x74);
  const std::uint8_t* muzzles = Field<const std::uint8_t*>(unitAction, 0x68);
  if (times == nullptr || muzzles == nullptr || first >= last) {
    return;
  }
  bool anyDue = false;
  for (std::int32_t i = first; i < last; ++i) {
    if (times[i] != 0 && times[i] <= static_cast<std::uint32_t>(now)) {
      anyDue = true;
      break;
    }
  }
  if (!anyDue) {
    return;
  }
  const std::int32_t unitId = Field<std::int32_t>(unit, 0x10);
  const auto retry = g_retry.find(unitId);
  if (retry != g_retry.end() && now < retry->second) {
    return;
  }
  const ArcLimit* arc = ArcOf(key);
  char* target = PickOtherSideTarget(world, unit, unitAction, mainTarget, right, arc);
  if (target == nullptr) {
    g_retry[unitId] = now + kRetryMs;
    return;
  }
  g_retry.erase(unitId);

  const std::int32_t type = AttachType(right ? kMuzzleRTypeAddr : kMuzzleLTypeAddr);
  int fired = 0;
  int held = 0;
  for (std::int32_t i = first; i < last; ++i) {
    if (times[i] == 0 || times[i] > static_cast<std::uint32_t>(now)) {
      continue;
    }
    float pos[3] = {};
    float a[3] = {};
    float b[3] = {};
    float c[3] = {};
    // The array holds ints; the fire step reads the muzzle index as a byte (0x4CE9C0).
    const std::int32_t index = muzzles[i * 4];
    if (!kMuzzle(unit, type, index, pos, a, b, c, 1, 1)) {
      continue;
    }
    if (arc != nullptr && BeamCosine(unit, right, pos, reinterpret_cast<const float*>(target + 0x14)) < arc->cosine) {
      ++held;
      continue;
    }
    kShotEffect(unitAction, target, pos, b, a, c);
    FieldMut<float>(obj, 0x38) = pos[0];
    FieldMut<float>(obj, 0x3C) = pos[1];
    FieldMut<float>(obj, 0x40) = pos[2];
    kLaunch(unitAction, unit, target, 0, 0, obj);
    times[i] = 0;
    ++fired;
  }
  // Due cannons left (held by the arc, or a failed muzzle): wait before the next search rather than search each update.
  if (held > 0 || fired == 0) {
    g_retry[unitId] = now + kRetryMs;
  }
  if (g_bothLog && g_bothLines < kMaxShotLines) {
    ++g_bothLines;
    const char* proto = Field<const char*>(unit, 0x5C);
    uhc::Log(L"broadsideBothSides: %d ms unit %d (%hs/%ls) main target %d on the %ls; %ls side -> target %d (%hs): "
             L"%d fired, %d held by the arc",
             now, unitId, ProtoName(proto), ActionName(key.name), Field<std::int32_t>(mainTarget, 0x10),
             mainRight ? L"right" : L"left", right ? L"right" : L"left", Field<std::int32_t>(target, 0x10),
             ProtoName(Field<const char*>(target, 0x5C)), fired, held);
  }
}

}  // extern "C"

namespace uhc {

namespace {

bool ParseLogArgs(const Config& config, const char* key, bool* log, bool* present) {
  const Config::Args* args = config.First(key);
  *present = args != nullptr;
  if (args == nullptr) {
    return true;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      *log = true;
    } else {
      Log(L"%hs: unexpected argument %hs (expected: [log]); feature not applied", key, arg.c_str());
      return false;
    }
  }
  return true;
}

bool AddSharedHandlers() {
  if (!g_resetAdded) {
    if (!OnDatabaseLoad(&ResetForDataLoad)) {
      return false;
    }
    g_resetAdded = true;
  }
  if (!g_tagHandlerAdded) {
    if (!AddActionTagHandler(&ActionTagRead)) {
      return false;
    }
    g_tagHandlerAdded = true;
  }
  return true;
}

}  // namespace

Outcome ApplyBroadsideArc(const Config& config) {
  bool present = false;
  if (!ParseLogArgs(config, "broadsideArc", &g_arcLog, &present)) {
    return Outcome::kFailed;
  }
  if (!present) {
    return Outcome::kNotConfigured;
  }
  if (!VerifyAll("broadsideArc", {&sites::kBroadsideArcTest}) || !AddSharedHandlers()) {
    return Outcome::kFailed;
  }
  // test al,al / je 4C138Dh (8 B) at 0x4CE9E3: the muzzle lookup's result, before the shot's effect.
  if (!WriteJmp(sites::kBroadsideArcTest.va, reinterpret_cast<const void*>(&UhcBroadsideArcHook), 8)) {
    return Outcome::kFailed;
  }
  g_arcOn = true;
  Log(L"broadsideArc: a BroadsideAttack action with <BroadsideArc>D</BroadsideArc> fires each cannon only within D "
      L"degrees of its beam%ls", g_arcLog ? L"; tags and shots logged" : L"");
  return Outcome::kApplied;
}

Outcome ApplyBroadsideBothSides(const Config& config) {
  bool present = false;
  if (!ParseLogArgs(config, "broadsideBothSides", &g_bothLog, &present)) {
    return Outcome::kFailed;
  }
  if (!present) {
    return Outcome::kNotConfigured;
  }
  if (!VerifyAll("broadsideBothSides", {&sites::kBroadsideSideEnd}) || !AddSharedHandlers()) {
    return Outcome::kFailed;
  }
  // cmp byte ptr [esp+13h],1 / pop ebp / je 4CEF3Dh (12 B) at 0x4C139A: the end of the side's loop.
  if (!WriteJmp(sites::kBroadsideSideEnd.va, reinterpret_cast<const void*>(&UhcBroadsideBothHook), 12)) {
    return Outcome::kFailed;
  }
  g_bothOn = true;
  Log(L"broadsideBothSides: a BroadsideAttack action with <BroadsideBothSides>1</BroadsideBothSides> fires its other "
      L"side at a target of its own%ls", g_bothLog ? L"; tags and volleys logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/broadsidearc_hooks.asm

```asm
; The hooks of broadsideArc and broadsideBothSides (features/broadsidearc.cpp), in FUN_004C1290, the broadside fire
; step. Each is entered through a jmp written over stock code and leaves through an explicit jmp to a verified
; continuation. The frame is the side loop's (EBP pushed at 0x4C1360): ESI = the unit action, EDI = the slot,
; EBX = the target unit, [esp+13h] = the "every slot of the side fired" byte.
.686
.model flat, c
option casemap :none

include common.inc

UhcBroadsideArcAllows PROTO STDCALL :DWORD, :DWORD, :DWORD, :DWORD
UhcBroadsideOtherSide PROTO STDCALL :DWORD, :DWORD

.data
arcFire         dd 004CE9EBh    ; lea ecx,[esp+24h]: the shot's effect, then the launch
arcNextSlot     dd 004C138Dh    ; mov ebp,1 / add edi,ebp: the next slot (the stock target of the je)
arcHoldSlot     dd 004C1388h    ; mov byte ptr [esp+13h],0: the slot is not fired, the next volley waits
bothVolley      dd 004CEF3Dh    ; every slot fired: the next volley is timed (the stock target of the je)
bothReturn      dd 004C13A6h    ; pop edi / pop ebx / pop esi / add esp,38h / ret

.code

; Replaces test al,al / je 4C138Dh (8 bytes) at 0x4CE9E3, the result of the muzzle lookup 0x4A98C2 of slot EDI, whose
; world position it wrote at [esp+18h]. A failed lookup goes to the next slot as stock does; otherwise
; UhcBroadsideArcAllows decides: fire (0x4CE9EB, which reloads ECX, EDX and EAX before it reads them) or hold (0x4C1388:
; the slot stays due and the side's next volley waits for it). No x87 value is live here.
UhcBroadsideArcHook PROC
    TRACE_ONCE "broadsideArc (0x4CE9E3)"
    test al, al
    jz arcLookupFailed
    lea eax, [esp+18h]
    push eax                            ; the muzzle's world position
    push ebx                            ; the target
    push edi                            ; the slot
    push esi                            ; the unit action
    call UhcBroadsideArcAllows          ; EAX = 1 fire, 0 hold; EBX, ESI, EDI, EBP kept
    test eax, eax
    jz arcHold
    jmp arcFire
arcHold:
    jmp arcHoldSlot
arcLookupFailed:
    jmp arcNextSlot
UhcBroadsideArcHook ENDP

; Replaces cmp byte ptr [esp+13h],1 / pop ebp / je 4CEF3Dh (12 bytes) at 0x4C139A, the end of the side's loop (also
; reached from 0x4DBA31 when no launch object could be made). UhcBroadsideOtherSide fires the other side's due slots;
; then the stock instructions run as they were: the byte tested, EBP popped, the next volley timed or the step left.
UhcBroadsideBothHook PROC
    TRACE_ONCE "broadsideBothSides (0x4C139A)"
    push ebx                            ; the main target
    push esi                            ; the unit action
    call UhcBroadsideOtherSide          ; EBX, ESI, EDI, EBP kept
    cmp byte ptr [esp+13h], 1
    pop ebp
    je bothTimed
    jmp bothReturn
bothTimed:
    jmp bothVolley
UhcBroadsideBothHook ENDP

END
```

## snareOnlyHitUnit

Contract: [snareOnlyHitUnit](../porting-to-another-dll.md#snareonlyhitunit).

Besides the core helpers, it needs: [`modifiers.h`](helpers.md#modifier-walk).

Sites: `SnareVelocityGetter` `0x487E27` (77 B), `SnareVelocityRecord` `0x488612` (30 B), `SnareCollector` `0x49F34B` (121 B), `SnareModifierSum` `0x4B3C48` (183 B), `SnareModifierInit` `0x4B3D44` (90 B), `SnareCreate` `0x4DD201` (44 B), `SnareModifierSumEnd` `0x4E2A8E` (27 B), `SnareUnitById` `0x4F9EB7` (68 B), `SnareSlotWait` `0x4FA172` (21 B), `SnareGroupPace` `0x4FD3FD` (29 B), `SnareGroupPaceStore` `0x4FD53A` (20 B), `SnareModifierSumTactic` `0x6A88D6` (34 B), `SnarePathWait` `0x6AA510` (13 B), `SnarePathCheck` `0x6AA537` (62 B).

### src/features/snare.cpp

```cpp
// snareOnlyHitUnit: a snared unit no longer slows the group it moves with.
//
// Stock: an attack whose tactics action has <TargetSpeedBoost> gives its target a velocity
// modifier (0x48FA07 -> 0x4DD1DE -> 0x4DD22D -> 0x4B3D9E): a unit action of type 2Ch that
// multiplies the velocity by 0.65 for 3000 ms and is exclusive. The target's max velocity (unit
// vtable slot 34h, 0x487E27) drops to 0.65x. A unit in a group does not set its own speed:
// 0x49F3D0 only marks the group dirty, and the group recompute FUN_004FD289 sets the group's pace
// [group+7Ch] to the slowest member's velocity, the snared one included. The group, and every
// member with it, then moves at 0.65x for 3 s. A member that falls more than 2.0 behind its
// formation slot also sets group bit 7 (0x4FA17D; 0x6AA514 and 0x6AA56A for a member with its own
// path), and the group then moves at 0.8333x its pace (0x4FAAA5) until the member is back.
//
// snareOnlyHitUnit: in the group recompute, a member with an active snare counts with its
// velocity without the snare (the stock modifier sum replayed with the snares left out); and
// while the snare lasts, the member does not set bit 7. The snared unit keeps its own 0.65x: a
// member never walks faster than its own velocity (0x4F9BCB). When the snare ends, the stock rule
// applies again: a unit still more than 2.0 behind its slot makes the group wait for it at
// 0.8333x. The hooks are in hooks/snare_hooks.asm.
#include <cstdint>
#include <cstring>
#include <string>
#include <unordered_map>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../modifiers.h"
#include "../patch.h"

namespace {

using uhc::modifiers::ModifierList;
using uhc::modifiers::Walk;
using uhc::modifiers::WalkModifiers;

// Engine layout (docs/engine-symbols.md, "Snare and group movement").
constexpr std::uint32_t kGameGlobal = 0x00C66234;      // game; +13Ch world
constexpr std::uint32_t kMovementModIdPtr = 0x00CEFFA0;  // -> the ID of the cfg float MovementMod
constexpr std::uint32_t kGameConfig = 0x00C66500;       // the game's cfg values

constexpr std::int32_t kStatVelocity = 0;
constexpr std::int32_t kOpSet = 0;
constexpr std::int32_t kOpAdd = 1;
constexpr std::int32_t kOpMultiply = 2;
constexpr std::uint32_t kFlagTimed = 0x15;      // the modifier has a duration (0x4B3D6D)
constexpr std::uint32_t kFlagExclusive = 0x16;  // the modifier sum stops after it (0x4B3CDA)
constexpr std::uint32_t kTacticModifyExclusive = 33;  // the same, from <ModifyExclusive> (0x6A88D6)
constexpr float kNoVelocityRecord = -1.0e-6f;   // 0xB9FB60: the per-unit velocity is unset

using GetVelocityFn = float(__thiscall*)(const char* unit);
using CfgFloatFn = bool(__thiscall*)(void* config, std::int32_t id, float* value);
const auto kCfgFloat = reinterpret_cast<CfgFloatFn>(0x0044734C);

bool g_log = false;  // "snareOnlyHitUnit log": log each snared member once per snare
// Unit ID -> the snare last logged for it, one map per log line.
std::unordered_map<std::int32_t, const char*> g_loggedPace;
std::unordered_map<std::int32_t, const char*> g_loggedWait;

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

// A bitset {bytes at +0, bit count at +4} at `offset` in an object, read like 0x4B3CDA does.
bool Bit(const char* object, std::uint32_t offset, std::uint32_t bit) {
  if (Field<std::uint32_t>(object, offset + 4) <= bit) {
    return false;
  }
  const auto* bytes = Field<const std::uint8_t*>(object, offset);
  return bytes != nullptr && (bytes[bit >> 3] & (1u << (bit & 7))) != 0;
}

// The snare of 0x4DD1DE: a velocity modifier that multiplies, has a duration and is exclusive.
// The only other timed creator, <SpeedBoost> (0x4B3E31), is not exclusive; the untimed ones
// (auras, <ModifyExclusive> auras included) have no duration flag.
bool IsSnare(const char* action) {
  return Field<std::int32_t>(action, 0x64) == kStatVelocity && Field<std::int32_t>(action, 0x78) == kOpMultiply &&
         Bit(action, 0x30, kFlagTimed) && Bit(action, 0x30, kFlagExclusive);
}

// The first active snare on the unit, or nullptr. A tree deeper than modifiers::kMaxDepth counts
// as "not snared", which runs the stock code.
const char* FindSnare(const char* unit) {
  const char* list = unit == nullptr ? nullptr : ModifierList(unit);
  if (list == nullptr || Field<const char*>(unit, 0x5C) == nullptr) {
    return nullptr;
  }
  const char* snare = nullptr;
  auto visit = [&snare](const char* action) {
    if (IsSnare(action)) {
      snare = action;
      return false;
    }
    return true;
  };
  return WalkModifiers(list, visit, 0) == Walk::kStopped ? snare : nullptr;
}

// The unit's max velocity as 0x487E27 returns it, with the snares left out of the modifier sum
// 0x4B3C48 / 0x4B3C7D. False if the action tree is deeper than modifiers::kMaxDepth.
bool VelocityWithoutSnares(const char* unit, float* velocity) {
  const float base = Field<float>(Field<const char*>(unit, 0x5C), 0x80);  // proto MaxVelocity
  float sum = base;
  bool matched = false;
  auto visit = [&sum, &matched](const char* action) {
    if (Field<std::int32_t>(action, 0x64) != kStatVelocity || IsSnare(action)) {
      return true;
    }
    matched = true;
    const float value = Field<float>(action, 0x68);
    switch (Field<std::int32_t>(action, 0x78)) {
      case kOpSet:
        sum = value;
        break;
      case kOpAdd:
        sum = value + sum;
        break;
      case kOpMultiply:
        sum = value * sum;
        break;
      default:  // 0x4E2AA2: any other operation is ignored
        break;
    }
    if (Bit(action, 0x30, kFlagExclusive)) {
      return false;
    }
    const char* tactic = Field<const char*>(action, 0x04);
    return tactic == nullptr || !Bit(tactic, 0x64, kTacticModifyExclusive);
  };
  if (WalkModifiers(ModifierList(unit), visit, 0) == Walk::kTooDeep) {
    return false;
  }
  // 0x4B3C48 stores the sum in the unit's record [[unit+B4h]+C8h] only when a modifier matched;
  // 0x487E27 reads the record when it is above -1e-6, the proto's MaxVelocity otherwise, and
  // multiplies by the cfg float MovementMod (1.0 when it is not set).
  const char* ext = Field<const char*>(unit, 0xB4);
  const bool hasRecord = ext != nullptr && Field<const char*>(ext, 0xC8) != nullptr;
  const float own = hasRecord && matched && sum > kNoVelocityRecord ? sum : base;
  float movementMod = 1.0f;
  kCfgFloat(reinterpret_cast<void*>(kGameConfig), **reinterpret_cast<const std::int32_t* const*>(kMovementModIdPtr),
            &movementMod);
  *velocity = movementMod * own;
  return true;
}

float StockVelocity(const char* unit) {
  return (*reinterpret_cast<GetVelocityFn* const*>(unit))[0x34 / 4](unit);
}

std::int32_t UnitId(const char* unit) { return Field<std::int32_t>(unit, 0x10); }

// A unit's proto is at [unit+5Ch]; its name, for the log, at [proto+10h].
const char* ProtoName(const char* unit) {
  const char* proto = Field<const char*>(unit, 0x5C);
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name == nullptr ? "?" : name;
}

// True the first time this snare is seen for this unit.
bool FirstForSnare(std::unordered_map<std::int32_t, const char*>* seen, const char* unit, const char* snare) {
  auto [it, inserted] = seen->try_emplace(UnitId(unit), snare);
  if (!inserted && it->second == snare) {
    return false;
  }
  it->second = snare;
  return true;
}

// Units by ID: [world+0Ch] array, [world+10h] count; the low 18 bits index the array and
// [unit+10h] must equal the full ID (the lookup at 0x4F9EB7).
const char* UnitById(std::int32_t id) {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  const char* world = game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
  if (world == nullptr || id < 0 || (id & 0x3FFFF) >= Field<std::int32_t>(world, 0x10)) {
    return nullptr;
  }
  const char* unit = Field<const char* const*>(world, 0x0C)[id & 0x3FFFF];
  return unit != nullptr && UnitId(unit) == id ? unit : nullptr;
}

// "log": a unit seen without a snare forgets the one it had, so a later snare is logged even when
// the engine allocates it at the same address.
void ForgetSnare(const char* unit) {
  g_loggedPace.erase(UnitId(unit));
  g_loggedWait.erase(UnitId(unit));
}

bool SkipsWait(const char* member, std::uint32_t site) {
  const char* snare = FindSnare(member);
  if (snare == nullptr) {
    if (g_log) {
      ForgetSnare(member);
    }
    return false;
  }
  if (g_log && FirstForSnare(&g_loggedWait, member, snare)) {
    uhc::Log(L"snareOnlyHitUnit: unit %d (%hs) is snared and lags behind its formation slot; its group does not "
             L"wait for it (0x%06X)",
             UnitId(member), ProtoName(member), site);
  }
  return true;
}

}  // namespace

// For snareValues: a modifier that is a snare, by the same test.
extern "C" bool __stdcall UhcIsSnareModifier(const char* action) { return IsSnare(action); }

extern "C" {
void UhcSnareGroupPaceHook();
void UhcSnareSlotWaitHook();
void UhcSnarePathWaitHook();
void UhcSnarePathCheckHook();

// Group recompute (0x4FD3FD): for a member with an active snare, lowers the group's pace
// [group+7Ch] to the member's velocity without the snare, as the stock code does with its
// velocity, and returns true. False: the hook runs the stock compare.
bool __stdcall UhcSnareGroupPace(const char* member, char* group) {
  const char* snare = FindSnare(member);
  float velocity = 0.0f;
  if (snare == nullptr && g_log) {
    ForgetSnare(member);
  }
  if (snare == nullptr || !VelocityWithoutSnares(member, &velocity)) {
    return false;
  }
  // A float compare of the rounded value gives the stock result (an extended-precision fcomp,
  // then fstp): the same decision and the same stored float.
  float* pace = reinterpret_cast<float*>(group + 0x7C);
  if (velocity < *pace) {
    *pace = velocity;
  }
  if (g_log && FirstForSnare(&g_loggedPace, member, snare)) {
    uhc::Log(L"snareOnlyHitUnit: unit %d (%hs) is snared; it counts %.3f instead of %.3f toward its group's pace",
             UnitId(member), ProtoName(member), velocity, StockVelocity(member));
  }
  return true;
}

// Straggler checks 0x4FA17D and 0x6AA514: true if the member is snared, so the group must not
// wait for it.
bool __stdcall UhcSnareSkipsWait(const char* member, std::uint32_t site) { return SkipsWait(member, site); }

// Straggler check 0x6AA56A, where only the member's ID is left in a register.
bool __stdcall UhcSnareSkipsWaitById(std::int32_t memberId) {
  const char* member = UnitById(memberId);
  return member != nullptr && SkipsWait(member, 0x6AA56A);
}
}

namespace uhc {

Outcome ApplySnareOnlyHitUnit(const Config& config) {
  const Config::Args* args = config.First("snareOnlyHitUnit");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else {
      Log(L"snareOnlyHitUnit: unknown argument %hs (expected: log); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  // The hook sites and their continuations, then the stock code the helpers mirror.
  if (!VerifyAll("snareOnlyHitUnit",
                 {&sites::kSnareGroupPace, &sites::kSnareGroupPaceStore, &sites::kSnareSlotWait,
                  &sites::kSnarePathWait, &sites::kSnarePathCheck, &sites::kSnareCreate, &sites::kSnareModifierInit,
                  &sites::kSnareCollector, &sites::kSnareModifierSum, &sites::kSnareModifierSumEnd,
                  &sites::kSnareModifierSumTactic, &sites::kSnareVelocityGetter, &sites::kSnareVelocityRecord,
                  &sites::kSnareUnitById})) {
    return Outcome::kFailed;
  }
  if (!WriteJmp(sites::kSnareGroupPace.va, reinterpret_cast<const void*>(&UhcSnareGroupPaceHook), 0x1A) ||
      !WriteJmp(0x004FA17D, reinterpret_cast<const void*>(&UhcSnareSlotWaitHook), 6) ||
      !WriteJmp(0x006AA514, reinterpret_cast<const void*>(&UhcSnarePathWaitHook), 6) ||
      !WriteJmp(0x006AA56A, reinterpret_cast<const void*>(&UhcSnarePathCheckHook), 6)) {
    return Outcome::kFailed;
  }
  Log(L"snareOnlyHitUnit: a snared unit (TargetSpeedBoost) no longer slows its group; the group neither paces at "
      L"nor waits for it while the snare lasts%ls (multiplayer unverified)",
      g_log ? L", every snared member logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/snare_hooks.asm

```asm
; Hooks for snareOnlyHitUnit. Entered through a jmp written over the stock code; each leaves
; through an explicit jmp to a verified continuation (docs/engine-symbols.md, "Snare and group
; movement").
.686
.model flat, c
option casemap :none

include common.inc

UhcSnareGroupPace PROTO STDCALL member:DWORD, grp:DWORD
UhcSnareSkipsWait PROTO STDCALL member:DWORD, site:DWORD
UhcSnareSkipsWaitById PROTO STDCALL memberId:DWORD

.data
paceNext        dd 004FD417h    ; mov ecx,[edi+5Ch]: the rest of the member loop body
paceStore       dd 004FD53Ah    ; stock: call the member's vtbl[34h] again, fstp [esi+7Ch], jmp 4FD417h
slotWaitNext    dd 004FA183h    ; fld dword ptr [esp+18h]: the member step goes on
pathWaitNext    dd 006AA51Ah    ; mov eax,[esi+10h]: the member's slot distance check
pathCheckNext   dd 006AA570h    ; jmp 4F9F99h: the next member

.code

; Replaces 0x4FD3FD..0x4FD416 in FUN_004FD289 (group recompute): the member's max velocity
; (vtbl[34h]) compared with the group's pace [esi+7Ch], stored by 0x4FD53A when it is lower.
; ESI = group, EDI = member, EBP/EBX = loop index/count, FPU stack empty. EAX, ECX, EDX and the
; flags are dead on both continuations. A member with an active snare is handled by the helper
; (its velocity without the snare); any other member runs the stock compare unchanged.
UhcSnareGroupPaceHook PROC
    TRACE_ONCE "snareOnlyHitUnit (0x4FD3FD)"
    push esi
    push edi
    call UhcSnareGroupPace          ; -> al = 1: the helper did the compare and the store
    test al, al
    jne done
    mov edx, dword ptr [edi]        ; stolen 0x4FD3FD
    mov ecx, edi                    ; stolen 0x4FD3FF
    mov eax, dword ptr [edx+34h]    ; stolen 0x4FD401
    call eax                        ; stolen 0x4FD404: call 4A974Ah, which is jmp eax
    fcomp dword ptr [esi+7Ch]       ; stolen 0x4FD409
    fnstsw ax                       ; stolen 0x4FD40C
    test ah, 5                      ; stolen 0x4FD40E
    jnp store                       ; stolen 0x4FD411: jnp 4FD53Ah (velocity < pace)
done:
    jmp paceNext
store:
    jmp paceStore
UhcSnareGroupPaceHook ENDP

; Replaces 0x4FA17D..0x4FA182 (mov eax,[esi+4] / or byte ptr [eax],80h) in the member step
; FUN_004FA03B, reached when the member is farther from its formation slot than 0x4F9B69 allows:
; group bit 7 makes the group move at 0.8333x its pace (0x4FAAA5). ESI = group, EBP = member,
; FPU stack empty. EAX and the flags are dead at 0x4FA183; ECX and EDX are kept anyway.
UhcSnareSlotWaitHook PROC
    TRACE_ONCE "snareOnlyHitUnit (0x4FA17D)"
    push ecx
    push edx
    push 004FA17Dh
    push ebp
    call UhcSnareSkipsWait          ; -> al = 1: snared member, the group does not wait
    pop edx
    pop ecx
    test al, al
    jne skip
    mov eax, dword ptr [esi+4]      ; stolen 0x4FA17D
    or byte ptr [eax], 80h          ; stolen 0x4FA180
skip:
    jmp slotWaitNext
UhcSnareSlotWaitHook ENDP

; Replaces 0x6AA514..0x6AA519 (mov eax,[ebx+4] / or byte ptr [eax],80h), where a member that
; got its own path to its slot (FUN_004F9E05's member loop, from 0x6AA408) makes its group wait.
; EBX = group, ESI = member, EDI = member+14h. EAX and the flags are dead at 0x6AA51A; ECX and
; EDX are kept anyway.
UhcSnarePathWaitHook PROC
    TRACE_ONCE "snareOnlyHitUnit (0x6AA514)"
    push ecx
    push edx
    push 006AA514h
    push esi
    call UhcSnareSkipsWait          ; -> al = 1: snared member, the group does not wait
    pop edx
    pop ecx
    test al, al
    jne skip
    mov eax, dword ptr [ebx+4]      ; stolen 0x6AA514
    or byte ptr [eax], 80h          ; stolen 0x6AA517
skip:
    jmp pathWaitNext
UhcSnarePathWaitHook ENDP

; Replaces 0x6AA56A..0x6AA56F (mov eax,[eax+4] / or byte ptr [eax],80h), the same path's slot
; distance check, which sets the bit again. EAX = EBX = EBP = group, ESI = the member's ID
; (0x6AA537 loaded it over the pointer). EAX and the flags are dead after the jmp 4F9F99h.
UhcSnarePathCheckHook PROC
    TRACE_ONCE "snareOnlyHitUnit (0x6AA56A)"
    push ecx
    push edx
    push eax                        ; the group, for the stolen code
    push esi
    call UhcSnareSkipsWaitById      ; -> al = 1: snared member, the group does not wait
    test al, al
    pop eax                         ; pop leaves the flags alone
    pop edx
    pop ecx
    jne skip
    mov eax, dword ptr [eax+4]      ; stolen 0x6AA56A
    or byte ptr [eax], 80h          ; stolen 0x6AA56D
skip:
    jmp pathCheckNext
UhcSnarePathCheckHook ENDP

END
```

## cantBeSlowed

Contract: [cantBeSlowed](../porting-to-another-dll.md#cantbeslowed).

Besides the core helpers, it needs: [`unittypes.h`](helpers.md#extra-abstract-unit-types).

Sites: `SnareCreate` `0x4DD201` (44 B).

### src/features/cantslow.cpp

```cpp
// cantBeSlowed: a unit whose proto has the abstract type CantBeSlowed ignores <TargetSpeedBoost>.
// (An attacker that should not snare has the snare removed from that attack in its tactics; the key does
// not read a type on the attacker.)
//
// Stock snares a target at one place: 0x4DD1DE tests that it can move, and 0x4DD201 pushes the arguments
// of the modifier's creator 0x4DD22D. The hook leaves through the snare's exit for a marked target.
// damageOverTime's snare asks UhcCantBeSlowed too. The hook is in hooks/cantslow_hooks.asm.
#include <cstdint>
#include <cstdlib>
#include <string>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../unittypes.h"

extern "C" void UhcCantBeSlowedHook();

namespace {

constexpr int kMaxLogLines = 200;

using ProtoIsTypeFn = bool(__thiscall*)(const char* proto, std::int32_t typeId);
const auto kProtoIsType = reinterpret_cast<ProtoIsTypeFn>(0x0044D7FA);

bool g_log = false;
int g_logLines = 0;
std::int32_t g_type = -1;

bool HasType(const char* unit, std::int32_t type) {
  if (unit == nullptr || type < 0) {
    return false;
  }
  const char* proto = *reinterpret_cast<const char* const*>(unit + 0x5C);
  return proto != nullptr && kProtoIsType(proto, type);
}

std::int32_t ProtoId(const char* unit) {
  return *reinterpret_cast<const std::int32_t*>(*reinterpret_cast<const char* const*>(unit + 0x5C) + 8);
}

}  // namespace

// From the hook and from damageOverTime, with the target. True: no snare.
extern "C" bool __stdcall UhcCantBeSlowed(const char* unit) {
  if (!HasType(unit, g_type)) {
    return false;
  }
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    uhc::Log(L"cantBeSlowed: proto %d ignores a snare", ProtoId(unit));
  }
  return true;
}

namespace uhc {

Outcome ApplyCantBeSlowed(const Config& config) {
  const Config::Args* args = config.First("cantBeSlowed");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") != 0) {
      Log(L"cantBeSlowed: unknown option %hs; feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
    g_log = true;
  }
  if (!VerifyAll("cantBeSlowed", {&sites::kSnareCreate}) || !RequestAbstractUnitType("CantBeSlowed", &g_type) ||
      !WriteJmp(sites::kSnareCreate.va, reinterpret_cast<const void*>(&UhcCantBeSlowedHook), 6)) {
    return Outcome::kFailed;
  }
  Log(L"cantBeSlowed: the abstract type CantBeSlowed (on the target) is on");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/cantslow_hooks.asm

```asm
; cantBeSlowed (src/features/cantslow.cpp). Entered through a jmp written over the stock code; it leaves
; through an explicit jmp to a verified continuation.
.686
.model flat, c
option casemap :none

include common.inc

UhcCantBeSlowed PROTO STDCALL unit:DWORD

.data
snareNext       dd 004DD207h    ; push 0BB8h: the rest of the creator's arguments
snareExit       dd 0048FA49h    ; pop esi / pop ecx ..., where the snare ends

.code

; Replaces 0x4DD201..0x4DD206 (push 1 / push -1 / push -1), the creator's last arguments, re-executed
; here. ESI = the target. The code after it sets ECX itself and reads neither EAX nor EDX.
UhcCantBeSlowedHook PROC
    TRACE_ONCE "cantBeSlowed (0x4DD201)"
    invoke UhcCantBeSlowed, esi
    test al, al
    jne skip
    push 1
    push -1
    push -1
    jmp snareNext
skip:
    jmp snareExit
UhcCantBeSlowedHook ENDP

END
```

## snareValues

Contract: [snareValues](../porting-to-another-dll.md#snarevalues).

Besides the core helpers, it needs: [`actiontags.h`](helpers.md#action-tags), [`techsubtypes.h`](helpers.md#tech-subtypes), [`unittypes.h`](helpers.md#extra-abstract-unit-types).

Sites: `SnareStatsSumCall` `0x49F26A` (5 B), `SnareDurationPush` `0x4DD207` (5 B), `SnareCreateTail` `0x4DD20C` (33 B).

### src/features/snarevalues.cpp

```cpp
// snareValues: the slowdown of <TargetSpeedBoost> by action and by tech.
//
// Stock has two literals, 0.65 and 3000 ms, in the arguments of the creator 0x4DD22D at 0x4DD201. The key
// takes over from 0x4DD207, after the part cantBeSlowed writes, and pushes the action's values:
//   <SnareFactor>0.3</SnareFactor>       the speed factor, from 0 to 10
//   <SnareDuration>6</SnareDuration>     seconds, above 0
// in a <ProtoAction> or a tactics <action> that has <TargetSpeedBoost>. The Data subtypes SnareFactor and
// SnareDuration change them for one player's copy of the action, through the stock value function, from
// the tag's value as base. A tech that leaves a duration of 0 or less means no snare: the creator takes a
// duration of 0 as a modifier with no end.
//
// With `strongest`, of the snares on a unit the slowest counts. The sum stops at the first exclusive modifier, so
// stock lets the oldest snare hide a stronger one. The unit's recompute has one call of the velocity sum, 0x49F26A,
// with the list of its modifiers, which it builds each time. The key puts the strongest snare in the place of the
// first one, then runs the sum. Nothing is kept: when a snare ends, the next recompute finds the next strongest, so
// durations need no care, and <AttachSnare> counts too, as it is the same modifier.
#include <compare>
#include <cstdint>
#include <cstdlib>
#include <cwchar>
#include <map>
#include <string>
#include <unordered_map>

#include "../actiontags.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../techsubtypes.h"
#include "../unittypes.h"

extern "C" void UhcSnareValuesHook();
extern "C" bool __stdcall UhcIsSnareModifier(const char* action);  // snare.cpp

namespace {

constexpr float kStockFactor = 0.65f;
constexpr float kStockSeconds = 3.0f;
constexpr int kMaxLogLines = 200;

using EffectValueFn = void(__cdecl*)(std::uint8_t relativity, float* target, float base, float amount, bool unapply);
const auto kEffectValue = reinterpret_cast<EffectValueFn>(0x007F892A);

struct ModifierArray {
  char** data;
  std::int32_t count;
};

using VelocitySumFn = void(__thiscall*)(void* record, const char* unit, ModifierArray* list);
const auto kVelocitySum = reinterpret_cast<VelocitySumFn>(0x004B3C48);

struct ActionKey {
  std::int32_t proto;
  std::int32_t name;
  auto operator<=>(const ActionKey&) const = default;
};

struct Values {
  float factor = kStockFactor;
  float seconds = kStockSeconds;
};

struct TechValues {
  std::int32_t name;
  Values values;
};

std::map<ActionKey, Values> g_values;                   // by proto and action, from the data
std::unordered_map<const char*, TechValues> g_tech;     // by the player's copy of the action
bool g_log = false;
int g_logLines = 0;
int g_strongestLines = 0;

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

Values BaseValues(std::int32_t proto, std::int32_t name) {
  const auto found = g_values.find({proto, name});
  return found == g_values.end() ? Values{} : found->second;
}

void NewDatabase(char*) {
  g_values.clear();
  g_tech.clear();
  g_logLines = 0;
  g_strongestLines = 0;
}

// Takes the call at 0x49F26A.
void __fastcall StrongestSnare(void* record, void*, const char* unit, ModifierArray* list) {
  std::int32_t first = -1;
  std::int32_t best = -1;
  for (std::int32_t i = 0; i < list->count; ++i) {
    if (!UhcIsSnareModifier(list->data[i])) {
      continue;
    }
    if (first < 0) {
      first = i;
      best = i;
    } else if (Field<float>(list->data[i], 0x68) < Field<float>(list->data[best], 0x68)) {
      best = i;
    }
  }
  if (best != first) {
    if (g_log && g_strongestLines < kMaxLogLines) {
      ++g_strongestLines;
      uhc::Log(L"snareValues: unit %d: the strongest snare, %g, over the first, %g", Field<std::int32_t>(unit, 0x10),
               static_cast<double>(Field<float>(list->data[best], 0x68)),
               static_cast<double>(Field<float>(list->data[first], 0x68)));
    }
    char* swap = list->data[first];
    list->data[first] = list->data[best];
    list->data[best] = swap;
  }
  kVelocitySum(record, unit, list);
}

void ActionTagRead(const uhc::ActionTag& tag) {
  const bool factor = _wcsicmp(tag.name, L"SnareFactor") == 0;
  if (!factor && _wcsicmp(tag.name, L"SnareDuration") != 0) {
    return;
  }
  wchar_t* end = nullptr;
  const float value = tag.text == nullptr ? -1.0f : std::wcstof(tag.text, &end);
  const std::int32_t name = Field<std::int32_t>(tag.action, 0x04);
  const bool good = tag.text != nullptr && end != tag.text && (factor ? value >= 0.0f && value <= 10.0f : value > 0.0f);
  if (!good || name < 0) {
    uhc::Log(L"snareValues: proto %hs: <%ls> needs %ls, after the action's <Name>; ignored",
             Field<const char*>(tag.proto, 0x10), tag.name, factor ? L"a factor from 0 to 10" : L"seconds above 0");
    return;
  }
  Values& values = g_values[{Field<std::int32_t>(tag.proto, 0x04), name}];
  (factor ? values.factor : values.seconds) = value;
  if (g_log) {
    uhc::Log(L"snareValues: proto %hs, action %d: factor %g, %g s", Field<const char*>(tag.proto, 0x10), name,
             static_cast<double>(values.factor), static_cast<double>(values.seconds));
  }
}

template <bool kFactor>
void Change(char* action, const char*, const char* proto, float amount, std::uint8_t relativity, bool unapply) {
  const std::int32_t name = Field<std::int32_t>(action, 0x04);
  const Values base = BaseValues(Field<std::int32_t>(proto, 0x04), name);
  TechValues& slot = g_tech.emplace(action, TechValues{name, base}).first->second;
  if (slot.name != name) {
    slot = TechValues{name, base};
  }
  float& value = kFactor ? slot.values.factor : slot.values.seconds;
  kEffectValue(relativity, &value, kFactor ? base.factor : base.seconds, amount, unapply);
  if (g_log) {
    uhc::Log(L"snareValues: action %d of proto %d: %ls %g%ls", name, Field<std::int32_t>(proto, 0x04),
             kFactor ? L"factor" : L"duration", static_cast<double>(value), unapply ? L" (removed)" : L"");
  }
}

}  // namespace

// From the hook: the values of the attacker's unit action. *ms 0: no snare.
extern "C" void __stdcall UhcSnareValues(const char* unitAction, float* factor, std::int32_t* ms) {
  Values values;
  const char* tactics = unitAction == nullptr ? nullptr : Field<const char*>(unitAction, 0x04);
  const char* unit = unitAction == nullptr ? nullptr : Field<const char*>(unitAction, 0x10);
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  if (tactics != nullptr && proto != nullptr) {
    const std::int32_t name = Field<std::int32_t>(tactics, 0x04);
    values = BaseValues(Field<std::int32_t>(proto, 0x04), name);
    const auto tech = g_tech.find(tactics);
    if (tech != g_tech.end() && tech->second.name == name) {
      values = tech->second.values;
    }
  }
  *factor = values.factor;
  *ms = values.seconds > 0.0f ? static_cast<std::int32_t>(values.seconds * 1000.0f + 0.5f) : 0;
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    uhc::Log(L"snareValues: a snare of factor %g for %d ms", static_cast<double>(*factor), *ms);
  }
}

namespace uhc {

Outcome ApplySnareValues(const Config& config) {
  const Config::Args* args = config.First("snareValues");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  bool strongest = false;
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else if (_stricmp(arg.c_str(), "strongest") == 0) {
      strongest = true;
    } else {
      Log(L"snareValues: unknown option %hs; feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll("snareValues", {&sites::kSnareDurationPush, &sites::kSnareCreateTail}) ||
      (strongest && !VerifyAll("snareValues", {&sites::kSnareStatsSumCall})) ||
      !AddActionTagHandler(&ActionTagRead) || !OnDatabaseLoad(&NewDatabase) ||
      !AddTechActionSubtype("SnareFactor", &Change<true>) || !AddTechActionSubtype("SnareDuration", &Change<false>) ||
      !WriteJmp(sites::kSnareDurationPush.va, reinterpret_cast<const void*>(&UhcSnareValuesHook), 5) ||
      (strongest && !WriteCall(sites::kSnareStatsSumCall.va, reinterpret_cast<const void*>(&StrongestSnare)))) {
    return Outcome::kFailed;
  }
  Log(L"snareValues: <SnareFactor>, <SnareDuration> and their Data subtypes are on%ls (multiplayer unverified)",
      strongest ? L", and the strongest snare counts" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/snarevalues_hooks.asm

```asm
; snareValues (src/features/snarevalues.cpp). Entered through a jmp written over the stock code, left
; through an explicit jmp to a verified continuation.
.686
.model flat, c
option casemap :none

include common.inc

UhcSnareValues PROTO STDCALL unitAction:DWORD, factor:DWORD, ms:DWORD

.data
snareCreate     dd 004DD22Dh    ; thiscall(unit, stat, value, -1f, -1f, 0, operation, ms, -1, -1, exclusive)
snareExit       dd 0048FA49h    ; pop esi / pop ecx ..., where the snare ends

.code

; Replaces 0x4DD207, push 0BB8h. The stack already has the creator's last three arguments, from stock or
; cantBeSlowed, whose hook continues here. ESI = the target; EBP = the attacker's unit action. The stock
; code from here to the creator is only pushes, so it is done here with the action's values, and the
; flow ends at the exit, as stock's jmp 48FA49h does.
UhcSnareValuesHook PROC
    TRACE_ONCE "snareValues (0x4DD207)"
    sub esp, 8                      ; [esp] the factor, [esp+4] the ms
    lea eax, [esp+4]
    push eax
    lea eax, [esp+4]
    push eax
    push ebp
    call UhcSnareValues
    pop ecx
    pop edx
    test edx, edx
    je none
    push edx
    push 2
    push 0
    push 0BF800000h
    push 0BF800000h
    push ecx
    push 0
    mov ecx, esi
    call snareCreate
    jmp snareExit
none:
    add esp, 0Ch
    jmp snareExit
UhcSnareValuesHook ENDP

END
```

## stealthTargeting

Contract: [stealthTargeting](../porting-to-another-dll.md#stealthtargeting).

Sites: `AttackActionForTarget` `0x489ECC` (14 B), `FootprintVisibility` `0x493040` (16 B), `FootprintHiddenTest` `0x493201` (11 B), `AttackActionNone` `0x4974C1` (11 B), `FootprintHiddenSkip` `0x4E0B1F` (13 B).

### src/features/stealthtarget.cpp

```cpp
// stealthTargeting: a unit in stealth stays hidden from enemies, large units too, and is no target for a
// player that does not see it.
//
// The stock Stealth action (protoaction type 47h, vtable 0xB982A8) sets unit state bit 42h while the unit
// is in its stealth tactic (0x9E8AE5) and clears it when the action ends (0x9E892F); a unit of
// AbstractCanSeeStealth in its LOS forces it out of the tactic (0x9E8C12..0x9E8CC7). The per-unit
// visibility update 0x48679A passes the bit (0x486888) to the per-player visibility 0x486B1A, which writes
// the mask of the players that see the unit, [[unit+B4h]+ACh] (0x486A60). Its small-unit branch skips every
// non-allied player for a stealthed unit (0x486CD0 -> 0x4E0B12). Its footprint branch (0x493040), taken
// when an obstruction radius is over 1.0 (ships, a submarine), never reads the argument: the next
// instruction reuses its stack slot. So every enemy whose LOS covers a large stealthed unit sees it, its
// units attack it on their own, and the AI finds it and sends units.
//
// Two hooks (hooks/stealthtarget_hooks.asm):
// - at 0x493040, a stealthed unit sets the branch's own "only allies see it" byte, so the branch hides it
//   from non-allied players as the small-unit branch does;
// - at the head of 0x489ECC, which the auto-attack search, the unit queries that filter on "attackable"
//   (0x499CE4) and the work orders ask for the attack action an attacker would use on a target, a
//   stealthed target that the attacker's player does not see gets -1, "no attack action". That covers an
//   order on a unit the player saw before it went into stealth (the AI's ships tried it in the test).
// Both read only simulation state (the unit's state bits and the visibility mask), the same on every machine.
#include <cstdint>
#include <cstdlib>
#include <string>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"

extern "C" void UhcStealthTargetHook();
extern "C" void UhcStealthFootprintHook();

namespace {

constexpr int kMaxLogLines = 200;

bool g_log = false;
int g_logLines = 0;

std::int32_t UnitId(const char* unit) { return *reinterpret_cast<const std::int32_t*>(unit + 0x10); }

std::int32_t PlayerId(const char* unit) {
  const char* player = *reinterpret_cast<const char* const*>(unit + 0x44);
  return player == nullptr ? -1 : *reinterpret_cast<const std::int32_t*>(player);
}

std::int32_t ProtoId(const char* unit) {
  const char* proto = *reinterpret_cast<const char* const*>(unit + 0x5C);
  return proto == nullptr ? -1 : *reinterpret_cast<const std::int32_t*>(proto + 8);
}

}  // namespace

// From the hook, only for a target whose stealth bit is set. True: the attacker's player does not see the
// target, so it gets no attack action.
extern "C" bool __stdcall UhcStealthHidden(const char* attacker, const char* target) {
  if (attacker == nullptr || target == nullptr) {
    return false;
  }
  const std::int32_t player = PlayerId(attacker);
  if (player < 0 || player >= 32 || player == PlayerId(target)) {
    return false;
  }
  const char* visual = *reinterpret_cast<const char* const*>(target + 0xB4);
  if (visual == nullptr) {
    return false;
  }
  const std::uint32_t seenBy = *reinterpret_cast<const std::uint32_t*>(visual + 0xAC);
  if ((seenBy & (1u << player)) != 0) {
    return false;
  }
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    uhc::Log(L"stealthTargeting: unit %d (proto %d, player %d) cannot target stealthed unit %d (proto %d, player %d)",
             UnitId(attacker), ProtoId(attacker), player, UnitId(target), ProtoId(target), PlayerId(target));
  }
  return true;
}

namespace uhc {

Outcome ApplyStealthTargeting(const Config& config) {
  const Config::Args* args = config.First("stealthTargeting");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") != 0) {
      Log(L"stealthTargeting: unknown option %hs; feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
    g_log = true;
  }
  if (!VerifyAll("stealthTargeting", {&sites::kAttackActionForTarget, &sites::kAttackActionNone,
                                      &sites::kFootprintVisibility, &sites::kFootprintHiddenTest,
                                      &sites::kFootprintHiddenSkip}) ||
      !WriteJmp(sites::kFootprintVisibility.va, reinterpret_cast<const void*>(&UhcStealthFootprintHook), 8) ||
      !WriteJmp(sites::kAttackActionForTarget.va, reinterpret_cast<const void*>(&UhcStealthTargetHook), 7)) {
    return Outcome::kFailed;
  }
  Log(L"stealthTargeting: stealthed units, large ones too, are hidden from enemies and no target for a player that "
      L"does not see them (multiplayer unverified)");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/stealthtarget_hooks.asm

```asm
; stealthTargeting (src/features/stealthtarget.cpp). Entered through a jmp written over the stock code; it
; leaves through an explicit jmp to a verified continuation, or returns -1 as the stock failure path does.
.686
.model flat, c
option casemap :none

include common.inc

UhcStealthHidden PROTO STDCALL attacker:DWORD, target:DWORD

.data
attackActionNext dd 00489ED3h   ; push esi, after the four instructions this hook re-executes
footprintNext    dd 00493048h   ; fnstcw [esp+68h], after the two instructions this hook re-executes

.code

; Replaces 0x493040..0x493047 (fld dword [esp+4Ch] / movzx edx, byte [esi+0Dh]), the start of the footprint
; branch of the per-player visibility 0x486B1A, taken for a proto whose obstruction radius is over 1.0 (a ship,
; a large unit). That branch never reads the stealth argument [esp+68h] (the next instruction overwrites its
; slot), so enemies saw a large stealthed unit. Here a set stealth byte sets the local [esp+38h], the "only
; allies see it" byte that the branch's player loop already honours (0x493201 -> 0x4E0B1F: a non-allied
; player is skipped; an ally goes on to its LOS test), the same outcome as the stealth test of the small-unit
; branch (0x486CD0 -> 0x4E0B12). Flags and registers are as the re-executed instructions leave them.
UhcStealthFootprintHook PROC
    TRACE_ONCE "stealthTargeting footprint (0x493040)"
    cmp byte ptr [esp+68h], 0
    je go
    mov byte ptr [esp+38h], 1
go:
    fld dword ptr [esp+4Ch]
    movzx edx, byte ptr [esi+0Dh]
    jmp footprintNext
UhcStealthFootprintHook ENDP

; Replaces 0x489ECC..0x489ED2 (push ecx / push ebx / push ebp / mov ebp,[esp+10h]), the head of
; int __thiscall(tactic, attacker, target, ...), ret 1Ch: the attack action the attacker would use on the
; target, -1 for none. On entry [esp+4] = attacker, [esp+8] = target, ECX = this. A target whose unit state
; bit 42h (stealth, set by the Stealth action's update 0x9E8AE5) is clear goes on at once. For a stealthed
; one, UhcStealthHidden decides; when it is hidden from the attacker's player, the function returns -1 as
; its own failure path 0x4974C1 does (or eax,-1 / ret 1Ch), and EBX, ESI, EDI, EBP are untouched.
UhcStealthTargetHook PROC
    TRACE_ONCE "stealthTargeting (0x489ECC)"
    mov eax, [esp+8]
    test eax, eax
    je stock
    cmp dword ptr [eax+8], 42h      ; the state bitset's bit count
    jbe stock
    mov edx, [eax+4]
    test byte ptr [edx+8], 4        ; bit 42h
    je stock
    push ecx
    push eax                        ; target
    push dword ptr [esp+0Ch]        ; attacker ([esp+4] on entry)
    call UhcStealthHidden
    pop ecx
    test al, al
    jne refuse
stock:
    push ecx
    push ebx
    push ebp
    mov ebp, [esp+10h]
    jmp attackActionNext
refuse:
    or eax, -1
    ret 1Ch
UhcStealthTargetHook ENDP

END
```

## attackOrderApproach

Contract: [attackOrderApproach](../porting-to-another-dll.md#attackorderapproach).

Besides the core helpers, it needs: [`unittypes.h`](helpers.md#extra-abstract-unit-types), [`worldtick.h`](helpers.md#world-tick).

Sites: `IsA` `0x44D7FA` (105 B), `AttackForTarget` `0x489ECC` (8 B), `AttackUnitSeeable` `0x48A9EF` (8 B), `UnitLineOfSight` `0x4A1B04` (16 B), `AttackUnitsNear` `0x4A1C55` (8 B), `AttackPlanWorkRange` `0x4A8E30` (16 B), `AttackPlanDoWork` `0x4EFCB2` (16 B), `AttackPlanTargetAt` `0x4F8607` (16 B), `AutoScoutDoMove` `0x50E36A` (10 B), `AttackPlanDone` `0x9421EB` (16 B), `AttackPlanUpdate` `0x943ACD` (12 B), `AttackPlanUpdateSlot` `0xB866D8` (4 B), `UnitAliveSlot` `0xB9355C` (4 B).

### src/features/attackapproach.cpp

```cpp
// attackOrderApproach [Type ...] [log]: artillery (units of AbstractArtillery, or of the abstract types given) with an
// attack order (a work order on an enemy unit) approaches to its own range as soon as the target is within its line of
// sight, as it does when it picks a target by itself, instead of marching in the order's group formation; and when the
// ordered target dies, an order of artillery alone ends where the units stand, so they pick new targets instead of
// driving on to the spot where it died. Every other unit, and every unit of a mixed order once the target died, keeps
// the stock order.
//
// Stock (docs/engine-symbols.md, "Moving to attack"): a work order on a unit is run by an order plan (vtable 0xB86688)
// whose update FUN_00943ACD (slot 50h, the only pointer to it is 0xB866D8) walks its members (entries of 1Ch bytes at
// [plan+0Ch], count [plan+10h]: +0 unit ID, +4 the work's action, +18h the member's state). A new member (state 0FFh)
// whose distance to the target (unit vtable +BCh) is under its work range + 2.0 starts the work at once (state 0Bh, the
// plan's vtable +3Ch); the others join the group move (state 0, unit action type 9), and each update moves a member in
// state 0 to 0Bh only when it is under range + 2.0. The group move keeps them in formation (a line of cannons closes up
// sideways, turns back, and aims at the target's position, not at its range: measured in game, 4 to 15 of 10 to 20
// Falconets drove 21-34 m and first fired after 13-15 s, against 2-4 s for a unit that attacks by itself). When the
// target dies the plan does not end: the members walk on to where it stood (11-14 m inside their range) and only then
// look for targets; a limbered cannon that arrives there cannot fire and its leash walks it home.
//
// The key wraps the plan's update (the vtable slot): before the stock update runs,
// - with the target alive: each member in state 0 or 0FFh that is alive, has a work action ([entry+4] >= 0), is an enemy
//   of the target (the diplomacy [player+1D4h+4*ID] = 2; Gaia targets are left alone) and is at most its line of sight
//   (0x4A1B04, the reach the automatic target search uses, 0x4A1A0E) from the target is moved to state 0Bh through the
//   plan's own setter, as the stock update does at range + 2.0. The attack then approaches with its child move to the
//   exact range, as auto-attack does;
// - with the target dead (its unit still answers to the ID, not alive) and an enemy's: the plan is ended through the
//   stock completion path (0x9421EB, then the plan's setState(0Dh), as 0x943C25 does when the plan is done), and the
//   stock update is skipped for that call. Each member not already fighting another live unit then attacks the nearest
//   enemy its player sees within the member's line of sight (spread over the targets, kSpreadPenalty), through the work
//   order the plan itself uses (0x4EFCB2), with no order; a member that sees none moves on toward the dead target's
//   spot, the stock destination, and attacks the first enemy that comes into its line of sight (an attack-move done by
//   a watch, WatchTick, every kWatchStepMs). A unit whose approach gives up (a cannon hemmed in by its neighbours: its
//   approach drove it sideways, away from the target, then the attack ended) steps straight toward its target and
//   attacks again; if that fails too, it moves on toward the spot and attacks only what is in range.
// Everything read is simulation state (the plan, the units, the diplomacy, the protos' LOS, game time), so every machine
// makes the same choices. The watch list lives in the DLL, filled and read in the simulation's order; a saved game does
// not keep it (a loaded game's units simply finish what they were doing), and a new world clears it.
#include <windows.h>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <deque>
#include <string>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../unittypes.h"
#include "../worldtick.h"

namespace uhc {

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world
constexpr std::uint32_t kEntrySize = 0x1C;         // a plan member
constexpr std::uint8_t kStateMoving = 0x00;        // in the order's group move
constexpr std::uint8_t kStateWorking = 0x0B;       // doing the work (the attack)
constexpr std::uint8_t kStateNew = 0xFF;           // not placed yet
constexpr std::int32_t kStanceEnemy = 2;
constexpr std::int32_t kPlanDoneState = 0x0D;
constexpr unsigned kMaxLogLines = 400;
constexpr int kMaxMembers = 256;

using PlanUpdateFn = void(__thiscall*)(char* plan);
using TargetAtFn = std::int32_t(__thiscall*)(const char* plan, std::int32_t index);
using PlanDoneFn = void(__thiscall*)(char* plan);
using MemberStateFn = void(__thiscall*)(char* plan, char* entry, std::uint32_t state, std::uint32_t flag);
using PlanStateFn = void(__thiscall*)(char* plan, std::uint32_t state);
using AliveFn = bool(__thiscall*)(const char* unit);
using DistanceFn = float(__thiscall*)(const char* unit, const char* target);
using LosFn = float(__thiscall*)(const char* unit);

struct IdList {
  std::int32_t* data;
  std::int32_t count;
  std::int32_t capacity;
};
using UnitsNearFn = std::int32_t(__thiscall*)(const char* world, const float* point, float radius, char precise,
                                             IdList* out);
using SeeableFn = bool(__thiscall*)(const char* unit, std::int32_t player);
using WorkRangeFn = float(__thiscall*)(const char* actionSet, std::int32_t action, const char* target);
using DoWorkFn = bool(__thiscall*)(char* manager, std::int32_t target, float range, std::int32_t order,
                                   std::int32_t flag);

const auto kPlanUpdate = reinterpret_cast<PlanUpdateFn>(0x00943ACD);
const auto kUnitsNear = reinterpret_cast<UnitsNearFn>(0x004A1C55);
const auto kIsSeeable = reinterpret_cast<SeeableFn>(0x0048A9EF);
const auto kWorkRange = reinterpret_cast<WorkRangeFn>(0x004A8E30);
const auto kDoWork = reinterpret_cast<DoWorkFn>(0x004EFCB2);
using AttackForFn = std::int32_t(__thiscall*)(const char* tactic, const char* attacker, const char* target,
                                              std::int32_t a3, std::int32_t a4, std::int32_t a5, std::int32_t a6,
                                              float range);
const auto kAttackFor = reinterpret_cast<AttackForFn>(0x00489ECC);
const auto kTargetAt = reinterpret_cast<TargetAtFn>(0x004F8607);
const auto kPlanDone = reinterpret_cast<PlanDoneFn>(0x009421EB);
const auto kLineOfSight = reinterpret_cast<LosFn>(0x004A1B04);
struct Vec3 {
  float x, y, z;
};
using DoMoveFn = bool(__thiscall*)(char* mgr, const Vec3* point, float tolerance, char a3, char a4, std::int32_t a5,
                                   char a6, char a7, std::int32_t a8, std::int32_t a9, float a10);
const auto kDoMove = reinterpret_cast<DoMoveFn>(0x0050E36A);


constexpr std::int32_t kWatchStepMs = 500;   // how often a watched unit is looked at
constexpr std::int32_t kWatchLifeMs = 40000;  // how long after the target's death a unit is watched
constexpr int kMaxTries = 8;                  // new attacks or moves for one watched unit
constexpr float kSpreadPenalty = 4.0f;        // metres added to a candidate per unit already sent to it
constexpr float kArrived = 4.0f;              // a unit this near the spot has arrived
constexpr std::int32_t kStepMs = 4000;        // the longest straight step

// A unit of an ended order, looked at every kWatchStepMs of game time until it fights, arrives, gets an order of its
// player, or kWatchLifeMs pass: when idle, it attacks the nearest enemy in its line of sight or moves on toward the
// dead target's spot; while it moves there, it attacks the first enemy that comes into its line of sight.
enum class Mode : std::int32_t {
  kFight,   // attacking `target` (its own approach); done when the target dies
  kStep,    // its approach to `target` gave up: a straight move toward it, then the attack again
  kMoveOn,  // nothing in sight: on toward the dead target's spot, the first enemy in sight on the way
};

struct Watch {
  std::int32_t id;
  std::int32_t action;
  Vec3 spot;
  std::int32_t until;
  std::int32_t next;
  std::int32_t tries;
  Mode mode;
  std::int32_t target;  // the unit it attacks (kFight, kStep)
  bool closeOnly;          // after its approach gave up: on toward the spot, attacking only what is in range
  std::int32_t stepUntil;  // the end of a straight step (kStep)
};
std::vector<Watch> g_watch;
const char* g_watchWorld = nullptr;
// The targets handed out in the current game millisecond, by every ended order and every watched unit: a new pick
// counts each as kSpreadPenalty metres farther, so units of several orders (one order per unit) spread too.
std::vector<std::int32_t> g_chosen;
std::int32_t g_chosenAt = -1;

std::vector<std::int32_t>& ChosenNow(std::int32_t now) {
  if (now != g_chosenAt) {
    g_chosen.clear();
    g_chosenAt = now;
  }
  return g_chosen;
}  // the world the watched units belong to (a new game or a load clears the list)

IdList g_found = {nullptr, 0, 0};  // FUN_004A1C55's output, reused

// The abstract types of the units the key acts on (default AbstractArtillery: the land cannons, mortars and rocket
// guns, 99 protos in one large mod); their IDs are set on each database load (RequestAbstractUnitType keeps a
// pointer: a deque never moves them).
std::deque<std::string> g_typeNames;
std::deque<std::int32_t> g_typeIds;
using IsAFn = bool(__thiscall*)(const char* proto, std::int32_t typeId);
const auto kIsA = reinterpret_cast<IsAFn>(0x0044D7FA);
bool g_log = false;
bool g_reached = false;
unsigned g_logLines = 0;

template <typename T>
T Field(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

template <typename Fn>
Fn Virtual(const void* object, std::uint32_t slot) {
  return reinterpret_cast<Fn>(Field<const void* const*>(object, 0)[slot / 4]);
}

const char* World() {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  return game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
}

const char* UnitById(const char* world, std::int32_t id) {
  if (world == nullptr || id < 0 || (id & 0x3FFFF) >= Field<std::int32_t>(world, 0x10)) {
    return nullptr;
  }
  const char* unit = Field<const char* const*>(world, 0x0C)[id & 0x3FFFF];
  return unit != nullptr && Field<std::int32_t>(unit, 0x10) == id ? unit : nullptr;
}

bool Alive(const char* unit) { return Virtual<AliveFn>(unit, 0xA4)(unit); }

std::int32_t PlayerId(const char* unit) {
  const char* player = Field<const char*>(unit, 0x44);
  return player == nullptr ? -1 : Field<std::int32_t>(player, 0);
}

// The unit's player is at war with the target's (not Gaia, not an ally).
bool Enemies(const char* unit, const char* target) {
  const char* player = Field<const char*>(unit, 0x44);
  const std::int32_t other = PlayerId(target);
  if (player == nullptr || other <= 0 || other >= 16 || other == Field<std::int32_t>(player, 0)) {
    return false;
  }
  return Field<std::int32_t>(player, 0x1D4 + 4 * other) == kStanceEnemy;
}

// The unit's current tactic ([[proto+44h]+10h] indexed by [[unit+58h]+0A8h], as the attack update reads it).
const char* CurrentTactic(const char* unit) {
  const char* manager = Field<const char*>(unit, 0x58);
  const char* proto = Field<const char*>(unit, 0x5C);
  const char* tactics = proto == nullptr ? nullptr : Field<const char*>(proto, 0x44);
  if (manager == nullptr || tactics == nullptr) {
    return nullptr;
  }
  const std::int32_t index = Field<std::int32_t>(manager, 0xA8);
  if (index < 0 || index >= Field<std::int32_t>(tactics, 0x14)) {
    return nullptr;
  }
  return Field<const char* const*>(tactics, 0x10)[index];
}

const char* ProtoName(const char* unit) {
  const char* proto = Field<const char*>(unit, 0x5C);
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name == nullptr ? "?" : name;
}

void LogSwitch(std::int32_t now, const char* unit, std::int32_t id, float distance, float sight, std::uint8_t state) {
  if (!g_log || g_logLines > kMaxLogLines) {
    return;
  }
  if (++g_logLines > kMaxLogLines) {
    Log(L"attackOrderApproach: %u lines logged; the next ones are not", kMaxLogLines);
    return;
  }
  Log(L"attackOrderApproach: t=%d ms: player %d's %hs %d attacks on its own at %.1f m (line of sight %.1f, member "
      L"state %d)", now, PlayerId(unit), ProtoName(unit), id, static_cast<double>(distance), static_cast<double>(sight),
      static_cast<int>(state));
}

constexpr bool IsAttack(std::uint8_t type) { return type == 0x04 || type == 0x0A || type == 0x0F || type == 0x28; }

// The unit's current action, its type (0FFh for none), the unit it aims at (or nullptr) and its order ID.
struct Current {
  std::uint8_t type = 0xFF;
  const char* aimed = nullptr;
  std::int32_t order = -1;
};

Current CurrentOf(const char* world, const char* unit) {
  Current out;
  const char* manager = Field<const char*>(unit, 0x58);
  const char* action = manager == nullptr ? nullptr : Field<const char*>(manager, 0x24);
  if (action != nullptr) {
    out.type = Field<std::uint8_t>(action, 0x60);
    out.order = Field<std::int32_t>(action, 0x0C);
    out.aimed = UnitById(world, Field<std::int32_t>(action, 0x14));
  }
  return out;
}

// The nearest enemy the unit's player sees within the unit's line of sight that its current tactic has an attack for
// (0x489ECC, as the attack update and retargetInAction ask: not a revealer or another unit nothing can attack). A
// candidate already chosen by other units of the same order counts kSpreadPenalty metres farther for each (so a line of
// cannons spreads over the targets instead of queueing for one stand point), and `avoid` (the target of an attack the
// unit gave up) comes last.
const char* NearestEnemy(const char* world, const char* unit, std::int32_t avoid,
                         const std::vector<std::int32_t>* chosen) {
  // The unit's tactics: an enemy any of them has an attack for counts, so a limbered cannon (its Limber tactic has no
  // attack) still finds targets; the work order then switches it to the attack's tactic, as the plan's setter does.
  const char* tactics = Field<const char*>(Field<const char*>(unit, 0x5C), 0x44);
  const std::int32_t tacticCount = tactics == nullptr ? 0 : Field<std::int32_t>(tactics, 0x14);
  if (tacticCount <= 0 || CurrentTactic(unit) == nullptr) {
    return nullptr;
  }
  const std::int32_t player = PlayerId(unit);
  const float reach = kLineOfSight(unit);
  const auto attackable = [&](const char* other) {
    if (kAttackFor(CurrentTactic(unit), unit, other, 1, 1, 0, 0, reach) >= 0) {
      return true;
    }
    for (std::int32_t t = 0; t < tacticCount; ++t) {
      const char* tactic = Field<const char* const*>(tactics, 0x10)[t];
      if (tactic != nullptr && kAttackFor(tactic, unit, other, 1, 1, 0, 0, reach) >= 0) {
        return true;
      }
    }
    return false;
  };
  g_found.count = 0;
  kUnitsNear(world, reinterpret_cast<const float*>(unit + 0x14), reach, 1, &g_found);
  const char* best = nullptr;
  float bestScore = 0.0f;
  for (std::int32_t i = 0; g_found.data != nullptr && i < g_found.count; ++i) {
    const char* other = UnitById(world, g_found.data[i]);
    if (other == nullptr || other == unit || Field<const char*>(other, 0x5C) == nullptr || !Alive(other) ||
        !Enemies(unit, other) || !kIsSeeable(other, player) || !attackable(other)) {
      continue;
    }
    const float distance = Virtual<DistanceFn>(unit, 0xBC)(unit, other);
    if (distance > reach) {
      continue;
    }
    float score = distance;
    const std::int32_t otherId = Field<std::int32_t>(other, 0x10);
    if (chosen != nullptr) {
      for (const std::int32_t id : *chosen) {
        score += id == otherId ? kSpreadPenalty : 0.0f;
      }
    }
    if (otherId == avoid) {
      score += 1000.0f;
    }
    if (best == nullptr || score < bestScore || (score == bestScore && otherId < Field<std::int32_t>(best, 0x10))) {
      best = other;
      bestScore = score;
    }
  }
  return best;
}

// Starts the unit's attack on the target the way the plan makes a member attack (0x4EFCB2, the call of the plan's
// member setter at 0x944D3F), with no order (-1), as a unit that picks a target by itself. The leash anchor
// [mgr+7Ch..84h] goes to where the unit stands, as autoScout keeps it: with no order the leash (0x489B15) would
// otherwise walk the unit back to where its last order left it once its approach goes round a neighbour.
bool AttackNow(const char* world, const char* unit, std::int32_t action, const char* target, std::int32_t now,
               const wchar_t* why) {
  char* manager = Field<char*>(unit, 0x58);
  const float range = kWorkRange(Field<const char*>(Field<const char*>(unit, 0x5C), 0x44), action, target);
  std::memcpy(manager + 0x7C, unit + 0x14, 12);
  const bool started = kDoWork(manager, Field<std::int32_t>(target, 0x10), range, -1, 0);
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    Log(L"attackOrderApproach: t=%d ms: %hs %d %ls: takes %hs %d at %.1f m (range %.1f)%ls", now, ProtoName(unit),
        Field<std::int32_t>(unit, 0x10), why, ProtoName(target), Field<std::int32_t>(target, 0x10),
        static_cast<double>(Virtual<DistanceFn>(unit, 0xBC)(unit, target)), static_cast<double>(range),
        started ? L"" : L": refused");
  }
  (void)world;
  return started;
}

// A move (doMove 0x50E36A with flag 17h, which the leash honours, as autoScout moves its scouts).
bool MoveTo(const char* unit, const Vec3& point, float tolerance, std::int32_t now, const wchar_t* why) {
  char* manager = Field<char*>(unit, 0x58);
  const bool ok = kDoMove(manager, &point, tolerance, 0, 1, -1, 0, 0, -1, -1, -1.0f);
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    Log(L"attackOrderApproach: t=%d ms: %hs %d %ls: moves toward (%.1f, %.1f)%ls", now, ProtoName(unit),
        Field<std::int32_t>(unit, 0x10), why, static_cast<double>(point.x), static_cast<double>(point.z),
        ok ? L"" : L": refused");
  }
  return ok;
}

// The point a straight move toward the target must reach to be in range, with a metre to spare: along the line
// between the centres, by the distance (unit vtable +BCh) less the range.
Vec3 StepToward(const char* unit, const char* target, std::int32_t action) {
  const float* from = reinterpret_cast<const float*>(unit + 0x14);
  const float* to = reinterpret_cast<const float*>(target + 0x14);
  const float range = kWorkRange(Field<const char*>(Field<const char*>(unit, 0x5C), 0x44), action, target);
  const float gap = Virtual<DistanceFn>(unit, 0xBC)(unit, target) - range + 1.0f;
  const float dx = to[0] - from[0];
  const float dz = to[2] - from[2];
  const float length = std::sqrt(dx * dx + dz * dz);
  const float part = length > 0.01f && gap > 0.0f ? (gap < length ? gap / length : 1.0f) : 0.0f;
  return {from[0] + dx * part, from[1], from[2] + dz * part};
}

// On toward the dead target's spot, in the unit's current tactic. (Switching a cannon to Limber for the trip, as the
// stock order move does, was tried: limbered, it found no target on the way, and more cannons never fired.)
bool MoveOn(const char* unit, const Vec3& spot, std::int32_t now, const wchar_t* why) {
  return MoveTo(unit, spot, kArrived * 0.5f, now, why);
}

// A unit the key acts on: its proto is of one of the configured abstract types. Every other unit keeps the stock order.
bool Handled(const char* unit) {
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  if (proto == nullptr) {
    return false;
  }
  for (const std::int32_t id : g_typeIds) {
    if (id >= 0 && kIsA(proto, id)) {
      return true;
    }
  }
  return false;
}

bool Usable(const char* unit) {
  return unit != nullptr && Field<const char*>(unit, 0x58) != nullptr && Field<const char*>(unit, 0x5C) != nullptr &&
         Field<const char*>(Field<const char*>(unit, 0x5C), 0x44) != nullptr && Alive(unit);
}

// After the ordered target died, for one member: a unit already fighting another live unit is left alone; one that sees
// an enemy attacks the nearest (spread over the targets); one that sees none moves on toward the dead target's spot, the
// stock destination, attacking the first enemy that comes into its line of sight. Both are watched (WatchTick).
void AfterDeath(const char* world, std::int32_t id, std::int32_t action, const char* dead, std::int32_t now,
                std::vector<std::int32_t>& chosen) {
  const char* unit = UnitById(world, id);
  if (!Usable(unit) || action < 0) {
    return;
  }
  const Current current = CurrentOf(world, unit);
  if (IsAttack(current.type) && current.aimed != nullptr && current.aimed != dead && Alive(current.aimed)) {
    return;  // already fighting something else
  }
  const float* at = reinterpret_cast<const float*>(dead + 0x14);
  Watch watch = {id, action, {at[0], at[1], at[2]}, now + kWatchLifeMs, now + kWatchStepMs, 1, Mode::kFight, -1,
                 false, 0};
  if (const char* target = NearestEnemy(world, unit, -1, &chosen); target != nullptr) {
    chosen.push_back(Field<std::int32_t>(target, 0x10));
    AttackNow(world, unit, action, target, now, L"after the order's target died");
    watch.target = Field<std::int32_t>(target, 0x10);
  } else {
    // Moved on by the watch's first look, one update later: a move started here is cancelled when the ended plan's
    // group lets its members go later in the same update (measured: the move lasted 40 ms).
    watch.mode = Mode::kMoveOn;
    watch.next = now + 1;
  }
  if (world != g_watchWorld) {
    g_watch.clear();
    g_watchWorld = world;
  }
  g_watch.push_back(watch);
}

// One look at a watched unit; false when it needs no more watching.
bool Look(const char* world, Watch& watch, std::int32_t now) {
  const char* unit = UnitById(world, watch.id);
  if (!Usable(unit) || now > watch.until || now < watch.until - kWatchLifeMs || watch.tries > kMaxTries) {
    return false;
  }
  const Current current = CurrentOf(world, unit);
  if (current.order >= 0 && current.type != 0xFF) {
    return false;  // its player gave it an order
  }
  const bool attacking = IsAttack(current.type);
  const bool moving = current.type == 0x08;
  const bool idle = current.type == 0x07 || current.type == 0xFF;
  if (current.type == 0x2A) {
    return true;  // a tactic transition (a cannon limbering or unlimbering): looked at again once it is over
  }
  if (!attacking && !moving && !idle) {
    return false;  // doing something else
  }
  if (attacking) {
    return true;  // its own approach and attack: watched in case the approach gives up
  }
  const char* target = UnitById(world, watch.target);
  const bool targetAlive = target != nullptr && Alive(target);
  const auto rangeTo = [&](const char* other) {
    return kWorkRange(Field<const char*>(Field<const char*>(unit, 0x5C), 0x44), watch.action, other);
  };
  // The fallback after an approach that gave up: on toward the dead target's spot (the stock destination), attacking
  // only an enemy already in range, so that the unit does not take the same sideways stand point again.
  const auto fallBack = [&](const wchar_t* why) {
    ++watch.tries;
    watch.mode = Mode::kMoveOn;
    watch.closeOnly = true;
    MoveOn(unit, watch.spot, now, why);
    return true;
  };
  switch (watch.mode) {
    case Mode::kFight:
      if (!targetAlive) {
        return false;  // it fought, and its target is dead: it stays, as any unit after its kill
      }
      // The attack ended with the target alive (or the leash walks the unit back): its approach gave up, as a cannon
      // hemmed in by its neighbours does when the stand point its approach picks lies sideways (measured: it drove
      // 5 m sideways, away from the target, for 3.4 s, then the attack ended). First a straight step toward the
      // target, then the attack again; after a second give-up, the fallback.
      if (watch.closeOnly) {
        return fallBack(L"gave up again");
      }
      ++watch.tries;
      watch.mode = Mode::kStep;
      watch.stepUntil = now + kStepMs;
      MoveTo(unit, StepToward(unit, target, watch.action), 0.3f, now, L"gave up its approach");
      return true;
    case Mode::kStep:
      if (moving && now <= watch.stepUntil) {
        return true;
      }
      if (!targetAlive) {
        watch.mode = Mode::kMoveOn;
        return true;  // looked at again in kWatchStepMs, as a unit moving on
      }
      if (moving || Virtual<DistanceFn>(unit, 0xBC)(unit, target) > rangeTo(target) + 0.3f) {
        return fallBack(L"could not step into range");
      }
      ++watch.tries;
      watch.mode = Mode::kFight;
      watch.closeOnly = true;  // a second give-up goes to the fallback
      AttackNow(world, unit, watch.action, target, now, L"tries again");
      return true;
    case Mode::kMoveOn: {
      std::vector<std::int32_t>& chosen = ChosenNow(now);
      const char* enemy = NearestEnemy(world, unit, -1, &chosen);
      if (enemy != nullptr && watch.closeOnly &&
          Virtual<DistanceFn>(unit, 0xBC)(unit, enemy) > rangeTo(enemy) + 0.5f) {
        enemy = nullptr;  // not in range yet
      }
      if (enemy != nullptr) {
        ++watch.tries;
        watch.mode = Mode::kFight;
        watch.target = Field<std::int32_t>(enemy, 0x10);
        chosen.push_back(watch.target);
        AttackNow(world, unit, watch.action, enemy, now, moving ? L"meets an enemy on the way" : L"sees an enemy");
        return true;
      }
      if (moving) {
        return true;
      }
      const float* at = reinterpret_cast<const float*>(unit + 0x14);
      const float dx = at[0] - watch.spot.x;
      const float dz = at[2] - watch.spot.z;
      if (dx * dx + dz * dz <= kArrived * kArrived) {
        return false;  // arrived, nothing in sight: it stays, as a unit at the end of an attack-move
      }
      ++watch.tries;
      MoveOn(unit, watch.spot, now, L"sees no enemy");
      return true;
    }
  }
  return false;
}

// Every world update: the watched units whose time has come, every kWatchStepMs of game time each.
void WatchTick(char* world, std::int32_t) {
  if (g_watch.empty() || world == nullptr) {
    return;
  }
  if (world != g_watchWorld) {
    g_watch.clear();
    return;
  }
  const std::int32_t now = Field<std::int32_t>(world, 0x108);
  for (std::size_t i = 0; i < g_watch.size();) {
    Watch& watch = g_watch[i];
    if (now < watch.next) {
      ++i;
      continue;
    }
    watch.next = now + kWatchStepMs;
    if (Look(world, watch, now)) {
      ++i;
    } else {
      g_watch.erase(g_watch.begin() + static_cast<std::ptrdiff_t>(i));
    }
  }
}

// True when the stock update must not run (the plan was ended here).
bool BeforeUpdate(char* plan) {
  const std::int32_t count = Field<std::int32_t>(plan, 0x10);
  char* entries = Field<char*>(plan, 0x0C);
  if (count <= 0 || entries == nullptr || Field<std::uint32_t>(plan, 0x2C) == 0 ||
      (Field<const std::uint8_t*>(plan, 0x28)[0] & 1) == 0) {
    return false;
  }
  const std::int32_t targetId = kTargetAt(plan, 0);
  const char* world = World();
  const char* target = UnitById(world, targetId);
  if (target == nullptr) {
    return false;  // a point order, or a target already gone: stock
  }
  const std::int32_t now = Field<std::int32_t>(world, 0x108);
  if (!Alive(target)) {
    // Ended only for an attack: some member is the dead unit's enemy and is still in the order.
    bool attack = false;
    for (std::int32_t i = 0; i < count && !attack; ++i) {
      const char* entry = entries + i * kEntrySize;
      const std::uint8_t state = Field<std::uint8_t>(entry, 0x18);
      const char* unit = UnitById(world, Field<std::int32_t>(entry, 0));
      attack = (state == kStateMoving || state == kStateNew || state == kStateWorking) && unit != nullptr &&
               Enemies(unit, target);
    }
    if (!attack) {
      return false;
    }
    // Only an order of artillery alone (every live member one the key acts on) is ended here. In a mixed order the
    // stock order goes on for everyone, the artillery too: taking a cannon out of the order's group was tried (the
    // plan's setter, then the member marked done), and the group took it back from its new attack within 0.1 s.
    for (std::int32_t i = 0; i < count; ++i) {
      const char* unit = UnitById(world, Field<std::int32_t>(entries + i * kEntrySize, 0));
      if (unit != nullptr && Alive(unit) && !Handled(unit)) {
        return false;
      }
    }
    std::vector<std::int32_t>& chosen = ChosenNow(now);
    // The members, read before the plan ends (its entries may go with it).
    std::int32_t ids[kMaxMembers];
    std::int32_t actions[kMaxMembers];
    std::int32_t members = 0;
    for (std::int32_t i = 0; i < count && members < kMaxMembers; ++i) {
      const char* entry = entries + i * kEntrySize;
      ids[members] = Field<std::int32_t>(entry, 0);
      actions[members++] = Field<std::int32_t>(entry, 0x04);
    }
    if (g_log && g_logLines < kMaxLogLines) {
      ++g_logLines;
      Log(L"attackOrderApproach: t=%d ms: target %hs %d is dead; its order of %d member(s) ends", now,
          ProtoName(target), targetId, count);
    }
    kPlanDone(plan);
    Virtual<PlanStateFn>(plan, 0x38)(plan, kPlanDoneState);
    for (std::int32_t i = 0; i < members; ++i) {
      AfterDeath(world, ids[i], actions[i], target, now, chosen);
    }
    return true;
  }
  // The setter starts at most four members an update with flag 1 (its counter [plan+6Ch], which the stock update zeroes
  // at its start, 0x943B90). This pass runs before that, so it zeroes the counter itself: without it, the members the
  // stock update had set in its previous call (a mixed order's infantry) used the four, and the cannons were refused on
  // every update.
  *reinterpret_cast<std::int32_t*>(plan + 0x6C) = 0;
  for (std::int32_t i = 0; i < Field<std::int32_t>(plan, 0x10); ++i) {
    // Read again each time: the setter below is the plan's own and may change its members.
    char* entry = Field<char*>(plan, 0x0C) + i * kEntrySize;
    const std::uint8_t state = Field<std::uint8_t>(entry, 0x18);
    if (state != kStateMoving && state != kStateNew) {
      continue;
    }
    const std::int32_t id = Field<std::int32_t>(entry, 0);
    const char* unit = UnitById(world, id);
    if (unit == nullptr || Field<const char*>(unit, 0x58) == nullptr || Field<const char*>(unit, 0x5C) == nullptr ||
        Field<std::int32_t>(entry, 0x04) < 0 || !Alive(unit) || !Handled(unit) || !Enemies(unit, target)) {
      continue;
    }
    const float distance = Virtual<DistanceFn>(unit, 0xBC)(unit, target);
    const float sight = kLineOfSight(unit);
    if (!(distance <= sight)) {
      continue;
    }
    Virtual<MemberStateFn>(plan, 0x3C)(plan, entry, kStateWorking, 1);
    entry = Field<char*>(plan, 0x0C) + i * kEntrySize;
    if (Field<std::uint8_t>(entry, 0x18) == kStateWorking) {
      LogSwitch(now, unit, id, distance, sight, state);
    }
  }
  return false;
}

// The order plan's update, through its vtable slot: thiscall(plan), no arguments.
void __fastcall PlanUpdateWrapper(char* plan, void*) {
  if (!g_reached) {
    g_reached = true;
    Log(L"hook reached: attackOrderApproach (order plan update 0x943ACD)");
  }
  if (BeforeUpdate(plan)) {
    return;
  }
  kPlanUpdate(plan);
}

}  // namespace

Outcome ApplyAttackOrderApproach(const Config& config) {
  const Config::Args* args = config.First("attackOrderApproach");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else {
      g_typeNames.push_back(arg);
    }
  }
  if (g_typeNames.empty()) {
    g_typeNames.push_back("AbstractArtillery");
  }
  std::wstring list;
  for (const std::string& name : g_typeNames) {
    g_typeIds.push_back(-1);
    if (!RequestAbstractUnitType(name.c_str(), &g_typeIds.back())) {
      return Outcome::kFailed;
    }
    wchar_t wide[128] = {};
    MultiByteToWideChar(CP_ACP, 0, name.c_str(), -1, wide, 127);
    list += (list.empty() ? L"" : L", ") + std::wstring(wide);
  }
  if (!VerifyAll("attackOrderApproach",
                 {&sites::kAttackPlanUpdateSlot, &sites::kAttackPlanUpdate, &sites::kAttackPlanTargetAt,
                  &sites::kAttackPlanDone, &sites::kUnitLineOfSight, &sites::kUnitAliveSlot,
                  &sites::kAttackPlanDoWork, &sites::kAttackPlanWorkRange, &sites::kAttackUnitsNear,
                  &sites::kAttackUnitSeeable, &sites::kAttackForTarget, &sites::kAutoScoutDoMove, &sites::kIsA}) ||
      !AddWorldTick(&WatchTick) ||
      !WriteDword(sites::kAttackPlanUpdateSlot.va,
                  static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&PlanUpdateWrapper)))) {
    return Outcome::kFailed;
  }
  Log(L"attackOrderApproach: units of %ls with an attack order attack on their own once the target is within their "
      L"line of sight; when the target of an order of theirs alone dies, they take the nearest enemy in their line of "
      L"sight, or move on toward its spot; other units keep the stock order%ls (multiplayer unverified)",
      list.c_str(), g_log ? L"; switches, ended orders and moves logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

## directionalAttack

Contract: [directionalAttack](../porting-to-another-dll.md#directionalattack).

Besides the core helpers, it needs: [`actiontags.h`](helpers.md#action-tags), [`unittypes.h`](helpers.md#extra-abstract-unit-types), [`worldtick.h`](helpers.md#world-tick).

Sites: `UnitById` `0x44CC6D` (58 B), `ProtoFlag` `0x45EE02` (53 B), `DirectionalLaunch` `0x4998A7` (10 B), `DirectionalLaunchCall` `0x49999E` (32 B), `DirectionalTakeDamage` `0x49C05A` (50 B), `UnitsNearPoint` `0x4A1C55` (248 B), `DirectionalTerrainHeight` `0x4C4E62` (56 B), `DirectionalMaxRangeCall` `0x5F8A4A` (12 B).

### src/features/directional.cpp

```cpp
// directionalAttack: a projectile that flies on past its target and hits every unit it flies over, before
// and after the target (a "monster truck" attack, like a Scorpion bolt).
//
// An action (a .tactics <action> or a protoy.xml <ProtoAction>) becomes directional with one of two tags, the
// two variants:
// - <DirectionalAttack>D</DirectionalAttack>: the unit targets and fires at its MaxRange as in stock, and the
//   projectile lands D metres from the shooter (at the target if the target is farther);
// - <DirectionalFiringRange>F</DirectionalFiringRange>: the unit fires at F metres, and the projectile lands
//   at the MaxRange the data gives the action. The action's MaxRange becomes F when the data loads (the call
//   0x5F8A51 of the MaxRange setter in the action parser, or the tag itself when MaxRange came first), so
//   the game targets and fires at F; the landing is the data's MaxRange plus what techs added to the
//   player's copy since (a range tech moves both by the same amount).
// Optional: <DirectionalWidth>W</DirectionalWidth>, metres either side of the flight line that still count as
// flown over (default 0.25), and <DirectionalDamageFactor>X</DirectionalDamageFactor>, the share of the
// attack each unit flown over takes (default 1).
//
// The launch: one hook at 0x4998A7, where every launch path of FUN_004995C7 meets with the impact point and
// the mode final. For a directional action with a target and a projectile unit, the point moves along the
// line from the shooter through it, to the landing distance (its height from the terrain), and the mode
// becomes 3, the ground shot: the projectile flies there and the stock landing applies the attack at the
// point (area damage with <DamageArea>, as a TargetGround shot does). InstantBallistics shots are left alone
// (the instant arrival hits only [projectile+8]).
// The flight: after each world update, each tracked shot's projectile unit (by ID) has moved; the 2D segment
// it flew since the last update is tested against the units near it, and each unit whose obstruction it
// passes within W is hit once, through the stock TakeDamage with the shot's action (damage, bonuses, armor and
// the DamageFlags as for a direct hit). When the projectile unit is gone, the rest of the line to the landing
// point is flown, unless the shot ended far from it (it hit a cliff). Shots are kept by projectile unit ID
// and walked in ID order, so every machine hits the same units in the same order.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <compare>
#include <cstdint>
#include <cstdlib>
#include <cwchar>
#include <cwctype>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "../actiontags.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../unittypes.h"
#include "../worldtick.h"

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +140h database
constexpr float kDefaultWidth = 0.25f;
constexpr float kMaxDistance = 300.0f;  // a landing farther than this would leave most maps
constexpr float kMaxWidth = 10.0f;
constexpr float kMaxFactor = 100.0f;
constexpr std::size_t kMaxShots = 512;  // shots in flight; the oldest is dropped beyond
constexpr unsigned kMaxInvalidLines = 50;
constexpr unsigned kMaxLaunchLines = 60;
constexpr unsigned kMaxHitLines = 200;

constexpr std::int32_t kGroundShot = 3;          // [projectile+20h]: lands at the point, the attack applied there
constexpr std::int32_t kInstantBallistics = 22;  // action flag bit (0x5F8D2E)
constexpr std::int32_t kMuteDamage = 6;          // action flag bit, TakeDamage's 10th argument (0x49BFEF)
constexpr std::int32_t kFlagProjectile = 0x0A;   // proto flag "Projectile": the area damage skips these too

struct IdList {
  std::int32_t* data;
  std::int32_t count;
  std::int32_t capacity;
};

using ProtoIsTypeFn = bool(__thiscall*)(const char* proto, std::int32_t typeId);
using ProtoFlagFn = bool(__thiscall*)(const char* proto, std::int32_t flag);
using UnitByIdFn = char*(__thiscall*)(const char* world, std::int32_t id);
using UnitsNearFn = std::int32_t(__thiscall*)(const char* world, const float* point, float radius, char precise,
                                              IdList* out);
using UnitTestFn = bool(__thiscall*)(const char* unit);
using DistanceFn = float(__thiscall*)(const char* unit, const float* point);
using HeightFn = bool(__thiscall*)(void* terrain, const float* point, float* out, std::int32_t, std::int32_t);
// TakeDamage FUN_0049B3D9 (docs/engine-symbols.md, "Damage and poison"), ret 34h.
using TakeDamageFn = float(__thiscall*)(char* unit, std::int32_t player, std::int32_t proto, char* action,
                                        std::int32_t attacker, float multiplier, float damage, float cap, char p8,
                                        char p9, char p10, char p11, std::int32_t p12, char p13);
const auto kProtoIsType = reinterpret_cast<ProtoIsTypeFn>(0x0044D7FA);
const auto kProtoFlag = reinterpret_cast<ProtoFlagFn>(0x0045EE02);
const auto kUnitById = reinterpret_cast<UnitByIdFn>(0x0044CC6D);
const auto kUnitsNear = reinterpret_cast<UnitsNearFn>(0x004A1C55);
const auto kTakeDamage = reinterpret_cast<TakeDamageFn>(0x0049B3D9);
// The MaxRange setter FUN_005FA709 (thiscall(action, float), ret 4): data[0]+8 of the range array
// [action+18h], and data[0]+0Ch too while that one is unset.
using SetMaxRangeFn = void(__thiscall*)(char* action, float value);
const auto kSetMaxRange = reinterpret_cast<SetMaxRangeFn>(0x005FA709);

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

bool IsAlive(const char* unit) { return (*reinterpret_cast<UnitTestFn const* const*>(unit))[0xA4 / 4](unit); }

float ObstructionDistance(const char* unit, const float* point) {
  return (*reinterpret_cast<DistanceFn const* const*>(unit))[0xB8 / 4](unit, point);
}

bool ActionFlag(const char* action, std::int32_t bit) {
  if (Field<std::uint32_t>(action, 0x68) <= static_cast<std::uint32_t>(bit)) {
    return false;
  }
  return (Field<const std::uint8_t*>(action, 0x64)[bit >> 3] & (1u << (bit & 7))) != 0;
}

// The action's MaxRange: the first entry of the range array [action+18h] (the setter 0x5FA709 writes its
// +8). 0 without one.
float MaxRange(const char* action) {
  const char* ranges = Field<const char*>(action, 0x18);
  return ranges == nullptr ? 0.0f : Field<float>(ranges, 0x08);
}

const wchar_t* ActionName(std::int32_t index) {
  const char* database = Database();
  if (database == nullptr || index < 0 || index >= Field<std::int32_t>(database, 0x1FDC)) {
    return L"?";
  }
  const wchar_t* name = Field<const wchar_t* const*>(database, 0x1FD8)[index];
  return name != nullptr ? name : L"?";
}

const char* ProtoName(const char* proto) {
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name != nullptr ? name : "?";
}

char* PlayerById(const char* world, std::int32_t id) {
  if (id < 0 || id >= Field<std::int32_t>(world, 0x5C)) {
    return nullptr;
  }
  return Field<char**>(world, 0x58)[id];
}

// The terrain height under (x, z), as the ground lead FUN_004C4DF8 asks it (0x4C4E62: the world's
// [+88h] object, vtable slot 18h). False without terrain.
bool TerrainHeight(const char* world, float* point) {
  void* terrain = Field<void*>(world, 0x88);
  if (terrain == nullptr) {
    return false;
  }
  float height = point[1];
  const auto fn = (*reinterpret_cast<HeightFn const* const*>(terrain))[0x18 / 4];
  if (!fn(terrain, point, &height, 0, 0)) {
    return false;
  }
  point[1] = height;
  return true;
}

struct ActionKey {
  std::int32_t proto;
  std::int32_t name;
  auto operator<=>(const ActionKey&) const = default;
};

struct Directional {
  float distance = -1.0f;     // <DirectionalAttack>: the landing distance (variant 1)
  float firingRange = -1.0f;  // <DirectionalFiringRange> (variant 2): the landing is the data's MaxRange
  float dataMaxRange = -1.0f; // variant 2: the MaxRange the data gave, before it became firingRange
  float width = kDefaultWidth;
  float factor = 1.0f;
  bool Enabled() const { return distance >= 0.0f || firingRange >= 0.0f; }
};

// Filled while the data loads, by the action's proto ID and name index (the same in every player's copy).
std::map<ActionKey, Directional> g_actions;
bool g_anyEnabled = false;
// Variant 2: the database actions with <DirectionalFiringRange>, for the MaxRange setter call.
std::map<char*, ActionKey> g_firingActions;
bool g_log = false;
unsigned g_invalidLines = 0;
unsigned g_launchLines = 0;
unsigned g_hitLines = 0;

// One shot in flight.
struct Shot {
  float last[2];         // where the projectile unit was at the last update (x, z); its position at the launch first
  float landing[3];      // the point it lands at
  float dir[2];          // the unit vector from the shooter to the landing point
  float origin[2];       // the shooter's position at the launch
  float landingDistance; // from origin along dir
  float lastStep = 0.0f;
  float width;
  float multiplier;
  std::int32_t shooter;
  std::int32_t player;
  std::int32_t protoId;
  char* action;
  char muted;
  char p10;
  std::int32_t p12;
  std::int32_t target;
  std::set<std::int32_t> hit;  // the units already hit by this shot
};

std::map<std::int32_t, Shot> g_shots;  // by projectile unit ID
std::int32_t g_resourceType = -1;
IdList g_found = {nullptr, 0, 0};
const char* g_tickWorld = nullptr;
std::uint32_t g_tickStep = 0;
std::uint32_t g_tickTime = 0;

bool ParseValue(const wchar_t* text, float limit, float* out) {
  if (text == nullptr) {
    return false;
  }
  while (std::iswspace(*text)) {
    ++text;
  }
  wchar_t* end = nullptr;
  const float value = std::wcstof(text, &end);
  if (end == text) {
    return false;
  }
  while (std::iswspace(*end)) {
    ++end;
  }
  if (*end != L'\0' || !std::isfinite(value) || value < 0.0f || value > limit) {
    return false;
  }
  *out = value == 0.0f ? 0.0f : value;
  return true;
}

void OnActionTag(const uhc::ActionTag& tag) {
  enum { kDistance, kFiringRange, kWidth, kFactor } which;
  if (_wcsicmp(tag.name, L"DirectionalAttack") == 0) {
    which = kDistance;
  } else if (_wcsicmp(tag.name, L"DirectionalFiringRange") == 0) {
    which = kFiringRange;
  } else if (_wcsicmp(tag.name, L"DirectionalWidth") == 0) {
    which = kWidth;
  } else if (_wcsicmp(tag.name, L"DirectionalDamageFactor") == 0) {
    which = kFactor;
  } else {
    return;
  }
  const wchar_t* source = tag.source == uhc::ActionSource::kTactics ? L"tactics" : L"protoy";
  const ActionKey key{Field<std::int32_t>(tag.proto, 0x04), Field<std::int32_t>(tag.action, 0x04)};
  const wchar_t* text = tag.text == nullptr ? L"" : tag.text;
  if (key.name < 0) {
    if (g_invalidLines < kMaxInvalidLines) {
      ++g_invalidLines;
      uhc::Log(L"directionalAttack: %hs (%ls): <%ls> before the action's <name>; ignored (put <name> first)",
               ProtoName(tag.proto), source, tag.name);
    }
    return;
  }
  const float limit = which == kWidth ? kMaxWidth : which == kFactor ? kMaxFactor : kMaxDistance;
  float value = 0.0f;
  if (!ParseValue(tag.text, limit, &value)) {
    if (g_invalidLines < kMaxInvalidLines) {
      ++g_invalidLines;
      uhc::Log(L"directionalAttack: %hs/%ls (%ls): <%ls>%ls</%ls> is not a number from 0 to %.0f; ignored",
               ProtoName(tag.proto), ActionName(key.name), source, tag.name, text, tag.name,
               static_cast<double>(limit));
    }
    return;
  }
  Directional& entry = g_actions[key];
  switch (which) {
    case kDistance:
      entry.distance = value;
      break;
    case kFiringRange: {
      entry.firingRange = value;
      char* action = const_cast<char*>(tag.action);
      g_firingActions[action] = key;
      // MaxRange read before this tag (it comes later in most data, through the setter call below).
      const char* ranges = Field<const char*>(action, 0x18);
      if (ranges != nullptr && Field<float>(ranges, 0x08) > 0.0f) {
        entry.dataMaxRange = Field<float>(ranges, 0x08);
        kSetMaxRange(action, value);
      }
      break;
    }
    case kWidth:
      entry.width = value;
      break;
    case kFactor:
      entry.factor = value;
      break;
  }
  g_anyEnabled = g_anyEnabled || entry.Enabled();
  if (g_log) {
    uhc::Log(L"directionalAttack: %hs/%ls (%ls): %ls %.2f", ProtoName(tag.proto), ActionName(key.name), source,
             tag.name, static_cast<double>(value));
  }
}

void ResetForDataLoad(char*) {
  g_actions.clear();
  g_firingActions.clear();
  g_anyEnabled = false;
  g_shots.clear();
  g_invalidLines = 0;
  g_launchLines = 0;
  g_hitLines = 0;
}

const Directional* Find(const char* proto, const char* action) {
  if (!g_anyEnabled || proto == nullptr || action == nullptr) {
    return nullptr;
  }
  const auto it = g_actions.find({Field<std::int32_t>(proto, 0x04), Field<std::int32_t>(action, 0x04)});
  return it == g_actions.end() || !it->second.Enabled() ? nullptr : &it->second;
}

// The engine's diplomacy filter FUN_0049AEE0, from the shooter's player: DamageFlags at [[action+24h]+4]
// (GAIA 1, Self 2, Ally 4, Enemy 8; FFh when the data sets none), relations at [player+1D4h + 4*id],
// 2 = enemy. It is applied here too so that a unit the attack cannot damage is not hit at all (a hit
// of 0 damage would still make it react).
bool DamageAllowed(const char* world, const Shot& shot, const char* unit) {
  const char* info = Field<const char*>(shot.action, 0x24);
  const char* owner = Field<const char*>(unit, 0x44);
  const char* attacker = PlayerById(world, shot.player);
  if (info == nullptr || owner == nullptr || attacker == nullptr) {
    return false;
  }
  const std::uint8_t flags = Field<std::uint8_t>(info, 0x04);
  const std::int32_t unitPlayer = Field<std::int32_t>(owner, 0x00);
  if (unitPlayer == 0) {
    return (flags & 1) != 0;
  }
  if (unitPlayer == shot.player) {
    return (flags & 2) != 0;
  }
  const bool enemy = unitPlayer > 0 && unitPlayer < 32 &&
                     Field<std::int32_t>(attacker, 0x1D4 + 4 * static_cast<std::uint32_t>(unitPlayer)) == 2;
  return (flags & (enemy ? 8 : 4)) != 0;
}

struct Candidate {
  float along;  // distance along the segment, for the order
  std::int32_t id;
  char* unit;
};

// Hits every unit the segment a -> b passes within the shot's width, once per shot.
void FlySegment(const char* world, std::int32_t projectileId, Shot& shot, const float* a, const float* b) {
  const float sx = b[0] - a[0];
  const float sz = b[1] - a[1];
  const float length2 = sx * sx + sz * sz;
  const float length = std::sqrt(length2);
  float mid[3] = {(a[0] + b[0]) * 0.5f, shot.landing[1], (a[1] + b[1]) * 0.5f};
  kUnitsNear(world, mid, length * 0.5f + shot.width + 0.5f, 1, &g_found);
  std::vector<std::int32_t> ids(g_found.data, g_found.data + g_found.count);
  std::vector<Candidate> hits;
  for (const std::int32_t id : ids) {
    if (id == shot.shooter || id == projectileId || shot.hit.count(id) != 0) {
      continue;
    }
    char* unit = kUnitById(world, id);
    const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
    if (proto == nullptr || !IsAlive(unit) || Field<std::int32_t>(unit, 0x6C) != -1 ||
        kProtoFlag(proto, kFlagProjectile)) {
      continue;
    }
    const char* owner = Field<const char*>(unit, 0x44);
    if (owner != nullptr && Field<std::int32_t>(owner, 0) == 0 && g_resourceType >= 0 &&
        kProtoIsType(proto, g_resourceType)) {
      continue;  // a tree, a mine, a hunt
    }
    // The point of the segment nearest the unit's centre.
    const float cx = Field<float>(unit, 0x14);
    const float cz = Field<float>(unit, 0x1C);
    float t = length2 > 0.0f ? ((cx - a[0]) * sx + (cz - a[1]) * sz) / length2 : 0.0f;
    t = std::clamp(t, 0.0f, 1.0f);
    const float q[3] = {a[0] + sx * t, Field<float>(unit, 0x18), a[1] + sz * t};
    if (ObstructionDistance(unit, q) > shot.width || !DamageAllowed(world, shot, unit)) {
      continue;
    }
    hits.push_back({t * length, id, unit});
  }
  std::sort(hits.begin(), hits.end(), [](const Candidate& l, const Candidate& r) {
    return l.along != r.along ? l.along < r.along : l.id < r.id;
  });
  for (const Candidate& c : hits) {
    char* unit = kUnitById(world, c.id);
    if (unit == nullptr || !IsAlive(unit)) {
      continue;  // killed by an earlier hit of this segment
    }
    shot.hit.insert(c.id);
    const bool shooterThere = kUnitById(world, shot.shooter) != nullptr;
    const float dealt = kTakeDamage(unit, shot.player, shot.protoId, shot.action, shot.shooter, shot.multiplier, 0.0f,
                                    0.0f, 0, shot.muted, shot.p10, shooterThere ? 1 : 0, shot.p12, 1);
    if (g_log && g_hitLines < kMaxHitLines) {
      ++g_hitLines;
      const char* owner = Field<const char*>(unit, 0x44);
      uhc::Log(L"directionalAttack: shot %d of unit %d hits unit %d (%hs, player %d%ls) at (%.1f, %.1f): %.1f damage",
               projectileId, shot.shooter, c.id, ProtoName(Field<const char*>(unit, 0x5C)),
               owner == nullptr ? -1 : Field<std::int32_t>(owner, 0), c.id == shot.target ? L", its target" : L"",
               static_cast<double>(Field<float>(unit, 0x14)), static_cast<double>(Field<float>(unit, 0x1C)),
               static_cast<double>(dealt));
    }
  }
}

// After each world update: every shot in flight flies the segment since the last update.
void Tick(char* world, std::int32_t) {
  if (world != World()) {
    return;
  }
  const std::uint32_t step = Field<std::uint32_t>(world, 0xF8);
  const std::uint32_t now = Field<std::uint32_t>(world, 0x108);
  if (world != g_tickWorld || step - g_tickStep > 1 || now < g_tickTime) {
    g_shots.clear();  // another game: these IDs are not its units
  }
  g_tickWorld = world;
  g_tickStep = step;
  g_tickTime = now;
  for (auto it = g_shots.begin(); it != g_shots.end();) {
    Shot& shot = it->second;
    const char* projectile = kUnitById(world, it->first);
    float next[2];
    bool done = false;
    if (projectile == nullptr) {
      // Landed (or ended) during the update: fly on to the landing point if it ended near it.
      const float dx = shot.landing[0] - shot.last[0];
      const float dz = shot.landing[2] - shot.last[1];
      const float remaining = std::sqrt(dx * dx + dz * dz);
      done = true;
      if (remaining > std::max(3.0f * shot.lastStep, 3.0f)) {
        if (g_log && g_launchLines < kMaxLaunchLines) {
          ++g_launchLines;
          uhc::Log(L"directionalAttack: shot %d ended at (%.1f, %.1f), %.1f m short of its landing point (%.1f, %.1f), "
                   L"last step %.2f m; %u unit(s) hit",
                   it->first, static_cast<double>(shot.last[0]), static_cast<double>(shot.last[1]),
                   static_cast<double>(remaining), static_cast<double>(shot.landing[0]),
                   static_cast<double>(shot.landing[2]), static_cast<double>(shot.lastStep),
                   static_cast<unsigned>(shot.hit.size()));
        }
        it = g_shots.erase(it);
        continue;
      }
      next[0] = shot.landing[0];
      next[1] = shot.landing[2];
    } else {
      next[0] = Field<float>(projectile, 0x14);
      next[1] = Field<float>(projectile, 0x1C);
      const float along = (next[0] - shot.origin[0]) * shot.dir[0] + (next[1] - shot.origin[1]) * shot.dir[1];
      if (along >= shot.landingDistance) {
        next[0] = shot.landing[0];  // past the landing point (a bounce): the line ends there
        next[1] = shot.landing[2];
        done = true;
      }
    }
    const float sx = next[0] - shot.last[0];
    const float sz = next[1] - shot.last[1];
    const float stepLength = std::sqrt(sx * sx + sz * sz);
    if (stepLength > 0.0f || done) {
      FlySegment(world, it->first, shot, shot.last, next);
    }
    if (stepLength > 0.0f) {
      shot.lastStep = stepLength;
    }
    shot.last[0] = next[0];
    shot.last[1] = next[1];
    if (done) {
      if (g_log && g_launchLines < kMaxLaunchLines) {
        ++g_launchLines;
        uhc::Log(L"directionalAttack: shot %d reached its landing point (%.1f, %.1f); %u unit(s) hit", it->first,
                 static_cast<double>(shot.landing[0]), static_cast<double>(shot.landing[2]),
                 static_cast<unsigned>(shot.hit.size()));
      }
      it = g_shots.erase(it);
    } else {
      ++it;
    }
  }
}

}  // namespace

extern "C" {
void UhcDirLaunchHook();

// Replaces the action parser's call 0x5F8A51 of the MaxRange setter (ECX = the action, the value on the
// stack): an action with <DirectionalFiringRange> keeps the data's value as its landing distance and gets
// the firing range as its MaxRange.
void __fastcall UhcDirSetMaxRange(char* action, void*, float value) {
  const auto it = g_firingActions.find(action);
  if (it != g_firingActions.end()) {
    const auto entry = g_actions.find(it->second);
    if (entry != g_actions.end() && entry->second.firingRange >= 0.0f) {
      entry->second.dataMaxRange = value;
      if (g_log) {
        uhc::Log(L"directionalAttack: %ls: MaxRange %.2f is the landing distance; the unit fires at %.2f",
                 ActionName(it->second.name), static_cast<double>(value),
                 static_cast<double>(entry->second.firingRange));
      }
      value = entry->second.firingRange;
    }
  }
  kSetMaxRange(action, value);
}

// The launch hook (hooks/directional_hooks.asm), for every projectile launched.
void __stdcall UhcDirLaunch(char* projectile, const char* unitAction, const char* shooter, const char* target,
                            std::int32_t p12, float multiplier, float* point) {
  if (!g_anyEnabled || unitAction == nullptr || shooter == nullptr || target == nullptr) {
    return;
  }
  char* action = Field<char*>(unitAction, 0x04);
  const char* proto = Field<const char*>(shooter, 0x5C);
  const Directional* entry = Find(proto, action);
  if (entry == nullptr || ActionFlag(action, kInstantBallistics)) {
    return;
  }
  const char* projectileUnit = Field<const char*>(projectile, 0x00);
  const char* world = World();
  if (projectileUnit == nullptr || world == nullptr) {
    return;
  }
  const float ox = Field<float>(shooter, 0x14);
  const float oz = Field<float>(shooter, 0x1C);
  const float dx = point[0] - ox;
  const float dz = point[2] - oz;
  const float targetDistance = std::sqrt(dx * dx + dz * dz);
  if (targetDistance < 0.1f) {
    return;
  }
  // Variant 2: the data's MaxRange, moved by what techs added to this player's copy since the load.
  const float wanted = entry->distance >= 0.0f ? entry->distance
                       : entry->dataMaxRange >= 0.0f ? entry->dataMaxRange + MaxRange(action) - entry->firingRange
                                                     : MaxRange(action);
  const float landingDistance = std::max(wanted, targetDistance);
  Shot shot{};
  shot.dir[0] = dx / targetDistance;
  shot.dir[1] = dz / targetDistance;
  shot.origin[0] = ox;
  shot.origin[1] = oz;
  shot.landingDistance = landingDistance;
  shot.landing[0] = ox + shot.dir[0] * landingDistance;
  shot.landing[1] = point[1];
  shot.landing[2] = oz + shot.dir[1] * landingDistance;
  TerrainHeight(world, shot.landing);
  shot.last[0] = Field<float>(projectileUnit, 0x14);
  shot.last[1] = Field<float>(projectileUnit, 0x1C);
  shot.width = entry->width;
  shot.multiplier = multiplier * entry->factor;
  shot.shooter = Field<std::int32_t>(shooter, 0x10);
  const char* owner = Field<const char*>(shooter, 0x44);
  shot.player = owner == nullptr ? 0 : Field<std::int32_t>(owner, 0x00);
  shot.protoId = Field<std::int32_t>(proto, 0x04);
  shot.action = action;
  shot.muted = ActionFlag(action, kMuteDamage) ? 1 : 0;
  shot.p10 = (Field<std::uint32_t>(projectile, 0x30) >> 14 & 1) == 0 ? 1 : 0;
  shot.p12 = p12;
  shot.target = Field<std::int32_t>(target, 0x10);
  point[0] = shot.landing[0];
  point[1] = shot.landing[1];
  point[2] = shot.landing[2];
  *reinterpret_cast<std::int32_t*>(projectile + 0x20) = kGroundShot;
  const std::int32_t projectileId = Field<std::int32_t>(projectileUnit, 0x10);
  if (g_log && g_launchLines < kMaxLaunchLines) {
    ++g_launchLines;
    uhc::Log(L"directionalAttack: unit %d (%hs/%ls) fires shot %d at unit %d %.1f m away; it lands %.1f m away at "
             L"(%.1f, %.1f)",
             shot.shooter, ProtoName(proto), ActionName(Field<std::int32_t>(action, 0x04)), projectileId, shot.target,
             static_cast<double>(targetDistance), static_cast<double>(landingDistance),
             static_cast<double>(shot.landing[0]), static_cast<double>(shot.landing[2]));
  }
  g_shots[projectileId] = std::move(shot);
  while (g_shots.size() > kMaxShots) {
    g_shots.erase(g_shots.begin());
  }
}
}

namespace uhc {

Outcome ApplyDirectionalAttack(const Config& config) {
  const Config::Args* args = config.First("directionalAttack");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") != 0) {
      Log(L"directionalAttack: unknown option %hs (expected: [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
    g_log = true;
  }
  if (!VerifyAll("directionalAttack", {&sites::kDirectionalLaunch, &sites::kDirectionalLaunchCall,
                                       &sites::kDirectionalTerrainHeight, &sites::kDirectionalTakeDamage,
                                       &sites::kDirectionalMaxRangeCall,
                                       &sites::kUnitsNearPoint, &sites::kUnitById, &sites::kProtoFlag}) ||
      !RequestAbstractUnitType("Resource", &g_resourceType) || !OnDatabaseLoad(&ResetForDataLoad) ||
      !AddActionTagHandler(&OnActionTag) || !AddWorldTick(&Tick) ||
      !WriteJmp(sites::kDirectionalLaunch.va, reinterpret_cast<const void*>(&UhcDirLaunchHook), 7) ||
      !WriteCall(sites::kDirectionalMaxRangeCall.va + 7, reinterpret_cast<const void*>(&UhcDirSetMaxRange))) {
    return Outcome::kFailed;
  }
  Log(L"directionalAttack: actions with <DirectionalAttack> or <DirectionalFiringRange> fly past their target and "
      L"hit what they fly over%ls (multiplayer unverified)",
      g_log ? L"; shots and hits logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/directional_hooks.asm

```asm
; directionalAttack (src/features/directional.cpp). Entered through a jmp written over the stock code; it
; leaves through an explicit jmp to the verified continuation.
.686
.model flat, c
option casemap :none

include common.inc

UhcDirLaunch PROTO STDCALL :DWORD, :DWORD, :DWORD, :DWORD, :DWORD, :DWORD, :DWORD

.data
launchNext dd 004998AEh     ; mov ecx,[ebx+4], after the two instructions this hook re-executes

.code

; Replaces mov ecx,[esp+10h] / mov [esi+14h],ecx (7 bytes) at 0x4998A7 in the projectile launch FUN_004995C7,
; where every launch path meets once the mode [esi+20h] and the impact point [esp+28h] are final: the
; precalculated roll (0x49989C), the InstantBallistics branch (0x4998A0), the TargetGround store (0x4C4DF3)
; and the skipped block (0x4997B0, 0x4997B8). Nothing branches inside the 7 bytes. ESI = the projectile,
; [esp+18h] the unit action, [esp+0E8h] the shooting unit, [esp+0ECh] the target unit or 0, [esp+10h] the
; damage multiplier the stolen code copies to [projectile+14h], [esp+44h] the value the launch keeps at
; [projectile+0C0h]. Every launch call after it (0x4A5725, 0x7A8CDF, the instant 0x4A95A5) reads the point at
; [esp+28h], so a point and a mode rewritten here are where the shot flies and how it lands. Registers are
; saved around the call; the continuation sets the flags before it reads them (test eax,eax at 0x4998B4).
UhcDirLaunchHook PROC
    TRACE_ONCE "directionalAttack launch (0x4998A7)"
    pushad
    lea eax, dword ptr [esp+20h+28h]    ; the impact point
    push eax
    push dword ptr [esp+24h+10h]        ; the damage multiplier (float)
    push dword ptr [esp+28h+44h]        ; [projectile+0C0h] to be
    push dword ptr [esp+2Ch+0ECh]       ; the target unit (or 0)
    push dword ptr [esp+30h+0E8h]       ; the shooting unit
    push dword ptr [esp+34h+18h]        ; the unit action
    push esi                            ; the projectile
    call UhcDirLaunch
    popad
    mov ecx, dword ptr [esp+10h]        ; stolen
    mov dword ptr [esi+14h], ecx        ; stolen
    jmp launchNext
UhcDirLaunchHook ENDP

END
```

## killBountyTechs, resourceBounty and teamKillBounty

Contract: [killBountyTechs, resourceBounty and teamKillBounty](../porting-to-another-dll.md#killbountytechs-resourcebounty-and-teamkillbounty).

Besides the core helpers, it needs: [`techsubtypes.h`](helpers.md#tech-subtypes), [`unittypes.h`](helpers.md#extra-abstract-unit-types).

Sites: `TeamBountyPay` `0x49BDAB` (6 B), `BountyKillBranch` `0x4D4E0C` (5 B), `BountyTagHandler` `0x51D669` (4 B).

### src/features/bounty.cpp

```cpp
// killBountyTechs: a tech effect type="Data" subtype="KillBounty" (or "Bounty") changes a proto's
// <Bounty>, the XP its killer gets. teamKillBounty: that XP goes to the killer's whole team when the
// victim's proto has the abstract type TeamKillBounty.
//
// Stock keeps the tag in the proto's [+168h]. The value function 0x4D4DC5 reads it from the victim's
// proto, the copy of the victim's owner, at the kill. No Data subtype reaches the field, so the effect
// is a new one (techsubtypes.h), applied through the stock value function 0x7F892A, which gives it
// every relativity and its removal.
//
// The kill reaches FUN_0049BD52 (killer's player), which calls the team's XP routine 0x49BDC0 with the
// killer's ID. That routine pays every member the whole amount when the ID is below 0, so the hook
// passes -1 for a marked victim.
//
// resourceBounty: <Bounty resourcetype="Gold">N</Bounty> pays that resource at the kill. The stock handler
// 0x5F5D79 ignores the attribute and takes the number as XP. A tag cannot be registered twice, so the key
// changes the handler the builder registers, which keeps the stock one for a <Bounty> without the
// attribute. The payment is a hook on the kill branch of TakeDamage (0x4D4E0C), which runs for any bounty
// or none. A TeamKillBounty victim pays the team here too. The hooks are in hooks/bounty_hooks.asm.
#include <cstdint>
#include <cstdlib>
#include <cwchar>
#include <string>
#include <unordered_map>
#include <vector>

#include "../features.h"
#include "../income.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../techsubtypes.h"
#include "../unittypes.h"

extern "C" void UhcTeamBountyHook();
extern "C" void UhcResourceBountyHook();

namespace {

constexpr std::size_t kBounty = 0x168;
constexpr std::size_t kUnitProto = 0x5C;
constexpr int kMaxLogLines = 200;

using EffectValueFn = void(__cdecl*)(std::uint8_t relativity, float* target, float base, float amount, bool unapply);
const auto kEffectValue = reinterpret_cast<EffectValueFn>(0x007F892A);
using ProtoIsTypeFn = bool(__thiscall*)(const char* proto, std::int32_t typeId);
const auto kProtoIsType = reinterpret_cast<ProtoIsTypeFn>(0x0044D7FA);

using XmlAttributeFn = bool(__thiscall*)(const void* node, const char* name, const void** out);
const auto kXmlAttribute = reinterpret_cast<XmlAttributeFn>(0x00598F37);
using XmlTextFn = const char*(__thiscall*)(const void* text);
const auto kXmlText = reinterpret_cast<XmlTextFn>(0x00402733);
using ResourceByNameFn = std::int32_t(__thiscall*)(void* context, const char* name);
const auto kResourceByName = reinterpret_cast<ResourceByNameFn>(0x0044709C);
using PlayerAddFn = bool(__thiscall*)(char* player, std::int32_t resource, float amount, bool flag);
const auto kPlayerAdd = reinterpret_cast<PlayerAddFn>(0x0049A98A);
using PlayerByIdFn = char*(__thiscall*)(char* world, std::int32_t id);
const auto kPlayerById = reinterpret_cast<PlayerByIdFn>(0x0044CB21);
using BountyHandlerFn = bool(__cdecl*)(void* context, const char* node, char* proto);
const auto kStockBountyTag = reinterpret_cast<BountyHandlerFn>(0x005F5D79);

struct ResourceBounty {
  std::int32_t resource;
  float amount;
};

// By proto ID. Written while protos load and read at a kill, on the same thread.
std::unordered_map<std::int32_t, std::vector<ResourceBounty>> g_resourceBounties;
bool g_logResource = false;
int g_resourceLines = 0;

bool g_logTech = false;
bool g_logTeam = false;
int g_techLines = 0;
int g_teamLines = 0;
std::int32_t g_teamType = -1;

void ChangeBounty(char* proto, const char* base, float amount, std::uint8_t relativity, bool unapply) {
  auto* value = reinterpret_cast<float*>(proto + kBounty);
  const float before = *value;
  kEffectValue(relativity, value, *reinterpret_cast<const float*>(base + kBounty), amount, unapply);
  if (g_logTech && g_techLines < kMaxLogLines) {
    ++g_techLines;
    uhc::Log(L"killBountyTechs: proto %d, relativity %u, amount %g%ls: %g -> %g",
             *reinterpret_cast<const std::int32_t*>(proto + 8), relativity, static_cast<double>(amount),
             unapply ? L" (removed)" : L"", static_cast<double>(before), static_cast<double>(*value));
  }
}

void ForgetResourceBounties(char*) { g_resourceBounties.clear(); }

// Replaces the handler of <Bounty> in the tag table.
bool __cdecl ReadBounty(void* context, const char* node, char* proto) {
  const void* text = nullptr;
  if (!kXmlAttribute(node, "resourcetype", &text) || text == nullptr) {
    return kStockBountyTag(context, node, proto);
  }
  const std::int32_t id = *reinterpret_cast<const std::int32_t*>(proto + 8);
  const char* name = kXmlText(text);
  const std::int32_t resource = name != nullptr ? kResourceByName(context, name) : -1;
  const wchar_t* value = *reinterpret_cast<const wchar_t* const*>(node + 0x14);
  const float amount = value != nullptr ? static_cast<float>(_wtof(value)) : 0.0f;
  if (resource < 0 || amount <= 0.0f) {
    uhc::Log(L"resourceBounty: proto %d: <Bounty resourcetype=\"%hs\"> needs a resource and a number above 0, ignored", id,
             name != nullptr ? name : "");
    return true;
  }
  g_resourceBounties[id].push_back({resource, amount});
  if (g_logResource) {
    uhc::Log(L"resourceBounty: proto %d pays %g of resource %d", id, static_cast<double>(amount), resource);
  }
  return true;
}

bool LogOption(const uhc::Config::Args& args, const char* key, bool* log) {
  for (const std::string& arg : args) {
    if (_stricmp(arg.c_str(), "log") != 0) {
      uhc::Log(L"%hs: unknown option %hs; feature not applied", key, arg.c_str());
      return false;
    }
    *log = true;
  }
  return true;
}

}  // namespace

// From the hook, with the victim. True: the whole team gets the XP.
extern "C" bool __stdcall UhcIsTeamBounty(const char* victim, float amount) {
  if (victim == nullptr || g_teamType < 0) {
    return false;
  }
  const char* proto = *reinterpret_cast<const char* const*>(victim + kUnitProto);
  if (proto == nullptr || !kProtoIsType(proto, g_teamType)) {
    return false;
  }
  if (g_logTeam && g_teamLines < kMaxLogLines) {
    ++g_teamLines;
    uhc::Log(L"teamKillBounty: proto %d: %g XP to the killer's whole team", *reinterpret_cast<const std::int32_t*>(proto + 8),
             static_cast<double>(amount));
  }
  return true;
}

// From the hook on the kill branch, with the victim and the killer's player, which can be null.
extern "C" void __stdcall UhcPayResourceBounty(const char* victim, char* killer) {
  if (victim == nullptr || killer == nullptr) {
    return;
  }
  const char* proto = *reinterpret_cast<const char* const*>(victim + kUnitProto);
  if (proto == nullptr) {
    return;
  }
  const auto found = g_resourceBounties.find(*reinterpret_cast<const std::int32_t*>(proto + 8));
  if (found == g_resourceBounties.end() || killer == *reinterpret_cast<char* const*>(victim + 0x44)) {
    return;
  }
  char* world = *reinterpret_cast<char**>(*reinterpret_cast<char**>(0x00C66234) + 0x13C);
  const bool team = g_teamType >= 0 && kProtoIsType(proto, g_teamType);
  for (const ResourceBounty& bounty : found->second) {
    int paid = 1;
    if (team) {
      paid = 0;
      const std::int32_t teamId = *reinterpret_cast<const std::int32_t*>(killer + 0x10);
      const auto teams = *reinterpret_cast<char* const* const*>(world + 0x188);
      const char* members = teamId >= 0 && teamId < *reinterpret_cast<const std::int32_t*>(world + 0x18C) ? teams[teamId] : nullptr;
      if (members != nullptr) {
        const auto* ids = *reinterpret_cast<const std::int32_t* const*>(members + 8);
        const std::int32_t count = *reinterpret_cast<const std::int32_t*>(members + 0xC);
        for (std::int32_t i = 0; i < count; ++i) {
          if (char* player = kPlayerById(world, ids[i])) {
            kPlayerAdd(player, bounty.resource, bounty.amount, false);
            uhc::CountIncome(player, bounty.resource, bounty.amount);
            ++paid;
          }
        }
      }
    } else {
      kPlayerAdd(killer, bounty.resource, bounty.amount, false);
      uhc::CountIncome(killer, bounty.resource, bounty.amount);
    }
    if (g_logResource && g_resourceLines < kMaxLogLines) {
      ++g_resourceLines;
      uhc::Log(L"resourceBounty: proto %d killed: %g of resource %d to %d player(s)",
               *reinterpret_cast<const std::int32_t*>(proto + 8), static_cast<double>(bounty.amount), bounty.resource, paid);
    }
  }
}

namespace uhc {

Outcome ApplyKillBountyTechs(const Config& config) {
  const Config::Args* args = config.First("killBountyTechs");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  if (!LogOption(*args, "killBountyTechs", &g_logTech) || !AddTechSubtype("KillBounty", &ChangeBounty) ||
      !AddTechSubtype("Bounty", &ChangeBounty)) {
    return Outcome::kFailed;
  }
  Log(L"killBountyTechs: the Data subtypes KillBounty and Bounty are on");
  return Outcome::kApplied;
}

Outcome ApplyResourceBounty(const Config& config) {
  const Config::Args* args = config.First("resourceBounty");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  if (!LogOption(*args, "resourceBounty", &g_logResource) ||
      !VerifyAll("resourceBounty", {&sites::kBountyTagHandler, &sites::kBountyKillBranch}) ||
      !OnDatabaseLoad(&ForgetResourceBounties) ||
      !WriteDword(sites::kBountyTagHandler.va, static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&ReadBounty))) ||
      !WriteJmp(sites::kBountyKillBranch.va, reinterpret_cast<const void*>(&UhcResourceBountyHook), 5)) {
    return Outcome::kFailed;
  }
  Log(L"resourceBounty: <Bounty resourcetype> is on");
  return Outcome::kApplied;
}

Outcome ApplyTeamKillBounty(const Config& config) {
  const Config::Args* args = config.First("teamKillBounty");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  if (!LogOption(*args, "teamKillBounty", &g_logTeam) || !VerifyAll("teamKillBounty", {&sites::kTeamBountyPay}) ||
      !RequestAbstractUnitType("TeamKillBounty", &g_teamType) ||
      !WriteJmp(sites::kTeamBountyPay.va, reinterpret_cast<const void*>(&UhcTeamBountyHook), 6)) {
    return Outcome::kFailed;
  }
  Log(L"teamKillBounty: the abstract type TeamKillBounty is on");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/bounty_hooks.asm

```asm
; teamKillBounty and resourceBounty (src/features/bounty.cpp). Entered through a jmp written over the stock code; it leaves
; through an explicit jmp to a verified continuation.
.686
.model flat, c
option casemap :none

include common.inc

UhcIsTeamBounty PROTO STDCALL victim:DWORD, amount:DWORD
UhcPayResourceBounty PROTO STDCALL victim:DWORD, killer:DWORD

.data
teamPayNext     dd 0049BDB1h    ; push 0 / push ecx / push edx / mov ecx,eax / call 0x49BDC0
killBranchNext  dd 004D4E11h    ; mov ecx,esi / call 0x4D4DC5

.code

; Replaces 0x49BDAB..0x49BDB0 (mov ecx,[esp+14h] / mov edx,[esi]) in FUN_0049BD52, its only caller being
; TakeDamage at 0x49B73C. EAX = the killer's team, ESI = the killer's player, [esp] = the ESI the function
; saved: the caller's, the victim. EDX and ECX go to the XP routine: the player ID, -1 for the whole
; team, and the amount. The routine runs on every hit, with an amount of 0 unless the hit kills, so the
; helper only runs for a bounty.
UhcTeamBountyHook PROC
    TRACE_ONCE "teamKillBounty (0x49BDAB)"
    cmp dword ptr [esp+14h], 0
    je killer
    push eax
    mov ecx, dword ptr [esp+4]
    mov edx, dword ptr [esp+18h]
    invoke UhcIsTeamBounty, ecx, edx
    test al, al
    pop eax
    je killer
    mov ecx, dword ptr [esp+14h]
    or edx, -1
    jmp teamPayNext
killer:
    mov ecx, dword ptr [esp+14h]
    mov edx, dword ptr [esi]
    jmp teamPayNext
UhcTeamBountyHook ENDP

; Replaces 0x4D4E0C..0x4D4E10 (mov ecx,[esp+28h] / push ecx), re-executed here, on the kill branch of
; TakeDamage. ESI = the victim, [esp+20h] = the killer's player. The next call overwrites EAX, ECX and EDX.
UhcResourceBountyHook PROC
    TRACE_ONCE "resourceBounty (0x4D4E0C)"
    mov ecx, dword ptr [esp+20h]
    invoke UhcPayResourceBounty, esi, ecx
    mov ecx, dword ptr [esp+28h]
    push ecx
    jmp killBranchNext
UhcResourceBountyHook ENDP

END
```

## pillageGold

Contract: [pillageGold](../porting-to-another-dll.md#pillagegold).

Besides the core helpers, it needs: [`actiontags.h`](helpers.md#action-tags), [`unittypes.h`](helpers.md#extra-abstract-unit-types).

Sites: `ResListGet` `0x44EFFF` (61 B), `PlayerAddResource` `0x49A98A` (16 B), `PillageHitCall` `0x49B72B` (22 B).

### src/features/pillage.cpp

```cpp
// pillageGold: a unit of the abstract type AbstractCanPillage steals gold with each hit of an action
// that has <PillageAmount>, normally its BuildingAttack, from the owner of the building it hits.
// CoverBuildingAttack is the same torch in another stance: with no tag of its own it uses BuildingAttack's.
//
// Stock has no such thing. TakeDamage FUN_0049B3D9 calls 0x49BD52 on every hit that has an attacking
// player (0x49B73C), and that call has all the key needs in its frame. The key replaces the call: it
// runs the steal, then the stock function. Only gold, resource 0, and a real transfer: the attacker
// gets what the victim loses, with no gather multiplier. If the victim has less than the amount, the
// hit takes what there is; if it has none, nothing. The victim's stockpile is read before the add
// 0x49A98A, so a victim in debt gives nothing and is never taken below 0. The hook is in
// hooks/pillage_hooks.asm.
#include <compare>
#include <cstdint>
#include <cstdlib>
#include <cwchar>
#include <map>
#include <string>

#include "../actiontags.h"
#include "../features.h"
#include "../income.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../unittypes.h"

extern "C" void UhcPillageHook();

namespace {

constexpr std::uint32_t kHitCall = 0x0049B73C;  // call 0x49BD52 in TakeDamage
constexpr std::int32_t kGold = 0;
constexpr std::int32_t kEnemy = 2;              // [player+1D4h+4*id], as the diplomacy filter 0x49AEE0 reads it
constexpr float kMinAmount = 1.0e-6f;
constexpr std::size_t kGameGlobal = 0xC66234;
constexpr std::size_t kActionNames = 0x1FD8;  // in the database: the action names, then +4 their count
constexpr int kMaxLogLines = 200;

using ProtoIsTypeFn = bool(__thiscall*)(const char* proto, std::int32_t typeId);
using ListGetFn = float(__thiscall*)(const char* list, std::int32_t resource);
using PlayerAddFn = bool(__thiscall*)(char* player, std::int32_t resource, float amount, bool flag);

const auto kProtoIsType = reinterpret_cast<ProtoIsTypeFn>(0x0044D7FA);
const auto kListGet = reinterpret_cast<ListGetFn>(0x0044EFFF);
const auto kPlayerAdd = reinterpret_cast<PlayerAddFn>(0x0049A98A);

struct ActionKey {
  std::int32_t proto;
  std::int32_t name;
  auto operator<=>(const ActionKey&) const = default;
};

std::map<ActionKey, float> g_amounts;  // filled while the data loads, read-only after
std::int32_t g_canPillage = -1;
std::int32_t g_building = -1;
std::int32_t g_coverName = -2;     // name indices of the two actions; -2: not looked up yet
std::int32_t g_buildingName = -1;
bool g_log = false;
int g_logLines = 0;

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

void NewDatabase(char*) {
  g_amounts.clear();
  g_coverName = -2;
  g_buildingName = -1;
  g_logLines = 0;
}

void ActionTagRead(const uhc::ActionTag& tag) {
  if (_wcsicmp(tag.name, L"PillageAmount") != 0) {
    return;
  }
  const float amount = tag.text == nullptr ? 0.0f : std::wcstof(tag.text, nullptr);
  const std::int32_t name = Field<std::int32_t>(tag.action, 0x04);
  if (amount <= kMinAmount || name < 0) {
    uhc::Log(L"pillageGold: proto %hs: <PillageAmount> needs a number above 0, after the action's <Name>; ignored",
             Field<const char*>(tag.proto, 0x10));
    return;
  }
  g_amounts[{Field<std::int32_t>(tag.proto, 0x04), name}] = amount;
  if (g_log) {
    uhc::Log(L"pillageGold: proto %hs, action %d: %g gold a hit", Field<const char*>(tag.proto, 0x10), name,
             static_cast<double>(amount));
  }
}

// The two names, once per database.
void LookUpNames() {
  if (g_coverName != -2) {
    return;
  }
  g_coverName = -1;
  const char* game = *reinterpret_cast<char* const*>(kGameGlobal);
  const char* db = game == nullptr ? nullptr : Field<const char*>(game, 0x140);
  if (db == nullptr) {
    return;
  }
  const auto* names = Field<const wchar_t* const*>(db, kActionNames);
  const std::int32_t count = Field<std::int32_t>(db, kActionNames + 4);
  for (std::int32_t i = 0; i < count; ++i) {
    if (names[i] == nullptr) {
      continue;
    }
    if (_wcsicmp(names[i], L"CoverBuildingAttack") == 0) {
      g_coverName = i;
    } else if (_wcsicmp(names[i], L"BuildingAttack") == 0) {
      g_buildingName = i;
    }
  }
}

}  // namespace

// From the hook, on every hit with an attacking player, before the stock call. The attacker is null
// when it died before its projectile landed.
extern "C" void __stdcall UhcPillageHit(const char* attacker, char* attackerPlayer, const char* action, const char* victim) {
  if (g_amounts.empty() || attacker == nullptr || attackerPlayer == nullptr || action == nullptr) {
    return;
  }
  const char* attackerProto = Field<const char*>(attacker, 0x5C);
  if (attackerProto == nullptr) {
    return;
  }
  const std::int32_t protoId = Field<std::int32_t>(attackerProto, 0x04);
  const std::int32_t actionName = Field<std::int32_t>(action, 0x04);
  auto found = g_amounts.find({protoId, actionName});
  if (found == g_amounts.end()) {
    LookUpNames();
    if (actionName == g_coverName && g_buildingName >= 0) {
      found = g_amounts.find({protoId, g_buildingName});
    }
  }
  if (found == g_amounts.end() || g_canPillage < 0 || !kProtoIsType(attackerProto, g_canPillage)) {
    return;
  }
  const char* victimProto = Field<const char*>(victim, 0x5C);
  char* victimPlayer = Field<char*>(victim, 0x44);
  if (victimProto == nullptr || victimPlayer == nullptr || g_building < 0 || !kProtoIsType(victimProto, g_building)) {
    return;
  }
  const std::int32_t victimId = Field<std::int32_t>(victimPlayer, 0x00);
  if (victimId <= 0 || Field<std::int32_t>(attackerPlayer, 0x1D4 + 4 * victimId) != kEnemy) {
    return;
  }
  const float have = kListGet(victimPlayer + 0x230, kGold);
  const float take = have < found->second ? have : found->second;
  if (take <= kMinAmount) {
    return;
  }
  kPlayerAdd(victimPlayer, kGold, -take, false);
  kPlayerAdd(attackerPlayer, kGold, take, false);
  uhc::CountIncome(attackerPlayer, kGold, take);
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    uhc::Log(L"pillageGold: unit %d of player %d took %g gold from player %d (%hs): %g -> %g, the attacker has %g",
             Field<std::int32_t>(attacker, 0x10), Field<std::int32_t>(attackerPlayer, 0x00), static_cast<double>(take),
             victimId, Field<const char*>(victimProto, 0x10), static_cast<double>(have),
             static_cast<double>(kListGet(victimPlayer + 0x230, kGold)),
             static_cast<double>(kListGet(attackerPlayer + 0x230, kGold)));
  }
}

namespace uhc {

Outcome ApplyPillageGold(const Config& config) {
  const Config::Args* args = config.First("pillageGold");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") != 0) {
      Log(L"pillageGold: unknown option %hs; feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
    g_log = true;
  }
  if (!VerifyAll("pillageGold", {&sites::kPillageHitCall, &sites::kPlayerAddResource, &sites::kResListGet}) ||
      !RequestAbstractUnitType("AbstractCanPillage", &g_canPillage) || !RequestAbstractUnitType("Building", &g_building) ||
      !AddActionTagHandler(&ActionTagRead) || !OnDatabaseLoad(&NewDatabase) ||
      !WriteCall(kHitCall, reinterpret_cast<const void*>(&UhcPillageHook))) {
    return Outcome::kFailed;
  }
  Log(L"pillageGold: AbstractCanPillage units steal gold with an action's <PillageAmount>");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/pillage_hooks.asm

```asm
; pillageGold (src/features/pillage.cpp). Reached through a call retargeted in TakeDamage; it runs the
; stock function it replaces and leaves through an explicit jmp to it.
.686
.model flat, c
option casemap :none

include common.inc

UhcPillageHit PROTO STDCALL attacker:DWORD, attackerPlayer:DWORD, action:DWORD, victim:DWORD

.data
teamXpFn    dd 0049BD52h    ; the stock function of the call at 0x49B73C, thiscall with 3 stack arguments and more

.code

; Replaces the target of the call at 0x49B73C in TakeDamage FUN_0049B3D9. The call pushed four
; arguments, so on entry the frame of TakeDamage starts at [esp+14h]. ESI = the unit hit, EBX = the
; attacking player ([frame+20h]), [frame+28h] the attacking unit, [frame+A8h] the action, TakeDamage's
; third argument. No register survives the helper unless pushed, so all are saved.
UhcPillageHook PROC
    TRACE_ONCE "pillageGold hit (0x49B73C)"
    pushad
    mov eax, dword ptr [esp+20h+14h+28h]
    mov edx, dword ptr [esp+20h+14h+0A8h]
    invoke UhcPillageHit, eax, ebx, edx, esi
    popad
    jmp teamXpFn
UhcPillageHook ENDP

END
```

## auraStacking

Contract: [auraStacking](../porting-to-another-dll.md#aurastacking).

Besides the core helpers, it needs: [`actiontags.h`](helpers.md#action-tags), [`modifiers.h`](helpers.md#modifier-walk), [`unittypes.h`](helpers.md#extra-abstract-unit-types).

Sites: `AuraFilter` `0x9D0238` (6 B), `AuraFilterCall` `0x9D0633` (5 B).

### src/features/aurastacking.cpp

```cpp
// auraStacking: <ForbidUnitType> and <OnePerTarget> on an AutoRangedModify action, for any aura.
//
// In the aura update FUN_009D033E, a unit in range that the action does not hold yet goes through the
// filter 0x9D0238, once (call 0x9D0633), and gets its modifier from 0x4DD22D. The key wraps that call:
// <ForbidUnitType> (or <ForbidAbstractType>) refuses a target of the type. A refused target stays out of
// [action+68h], so each update asks again, and a target that changes type is judged again.
//
// That several carriers of one aura do not multiply is the stock tag <ModifyExclusive>: action flag 21h,
// passed to 0x4DD22D and kept as the modifier's state bit 16h, after which the stat sum 0x4B3C7D stops. The
// key's old <NoStack> did the same and is retired: it is logged and ignored.
//
// <OnePerTarget>1 is for an aura that must not multiply with itself but must leave room for a later modifier, which
// an exclusive one shuts out: a weak outer ring (OnePerTarget) and a strong inner one (ModifyExclusive), since a
// unit always gets the outer one first. The filter refuses a target that already carries a modifier with this
// aura's stat and value, whichever carrier gave it. Nothing is kept: the target's own modifiers are read. When the
// carrier that gave it lets go, the next update of another one takes the target.
//
// unitResourceAuras makes no modifier and its take does not go through the filter: AuraClaim gives each
// target one payer per aura when the aura has <ModifyExclusive>, with this key on or off. That state is not
// saved, and a load only makes a carrier take the claim again.
//
// The second applier FUN_009D7328, for actions with no range, has no filter and is not covered.
#include "../aurastacking.h"

#include <compare>
#include <cstdint>
#include <cstdlib>
#include <cwchar>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "../actiontags.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../modifiers.h"
#include "../patch.h"
#include "../unittypes.h"

extern "C" {
void UhcAuraFilterHook();
}

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +140h database
constexpr std::uint32_t kActionModifyExclusive = 0x21;  // <ModifyExclusive>: bit of the flag set [action+64h]
constexpr std::uint32_t kActionValue = 0xAC;             // tactics action: <ModifyMultiplier>, float
constexpr std::uint32_t kActionStat = 0xB8;              // <ModifyType>, the byte the update passes (0x9D064C)
constexpr std::int32_t kMultiply = 2;                    // the operation of every aura's modifier
constexpr std::uint32_t kClaimExpiryMs = 7000;     // the take comes back at most every few seconds
constexpr std::size_t kMaxClaims = 4096;           // beyond it, the old ones are swept
constexpr int kMaxRefusalLines = 20;               // they repeat at every update
constexpr int kMaxRetiredLines = 20;

using FilterFn = bool(__thiscall*)(const char* action, const char* target);
using UnitByIdFn = const char*(__thiscall*)(const char* world, std::int32_t id);
using ProtoIsTypeFn = bool(__thiscall*)(const char* proto, std::int32_t typeId);
using NameBucketFn = std::int32_t(__thiscall*)(const char* table, const char* name);
using NameFindFn = bool(__thiscall*)(const char* table, const char* name, std::int32_t bucket, std::int32_t* id);

const auto kFilter = reinterpret_cast<FilterFn>(0x009D0238);
const auto kUnitById = reinterpret_cast<UnitByIdFn>(0x0044CC6D);
const auto kProtoIsType = reinterpret_cast<ProtoIsTypeFn>(0x0044D7FA);
const auto kNameBucket = reinterpret_cast<NameBucketFn>(0x0058E685);
const auto kNameFind = reinterpret_cast<NameFindFn>(0x0040295B);

struct ActionKey {
  std::int32_t proto;
  std::int32_t name;
  auto operator<=>(const ActionKey&) const = default;
};

struct Forbidden {
  std::string name;
  std::int32_t id = -2;  // -2: not looked up yet, -1: unknown
};

struct Aura {
  std::vector<Forbidden> forbidden;
  bool onePerTarget = false;
};

struct Claim {
  std::int32_t owner;
  std::uint32_t time;
};

std::map<ActionKey, Aura> g_auras;  // filled while the data loads, read-only after, but for the IDs
std::unordered_map<std::uint64_t, Claim> g_claims;
const char* g_claimWorld = nullptr;
bool g_log = false;
int g_refusalLines = 0;
int g_retiredLines = 0;

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

// A bitset {bytes at +0, bit count at +4} at `offset` in an object.
bool Bit(const char* object, std::uint32_t offset, std::uint32_t bit) {
  if (Field<std::uint32_t>(object, offset + 4) <= bit) {
    return false;
  }
  const auto* bytes = Field<const std::uint8_t*>(object, offset);
  return bytes != nullptr && (bytes[bit >> 3] & (1u << (bit & 7))) != 0;
}

void NewDatabase(char*) {
  g_auras.clear();
  g_claims.clear();
  g_refusalLines = 0;
  g_retiredLines = 0;
}

void ActionTagRead(const uhc::ActionTag& tag) {
  if (_wcsicmp(tag.name, L"NoStack") == 0) {
    if (g_retiredLines < kMaxRetiredLines) {
      ++g_retiredLines;
      uhc::Log(L"auraStacking: proto %hs: <NoStack> is retired, use <ModifyExclusive>1</ModifyExclusive>; ignored",
               Field<const char*>(tag.proto, 0x10));
    }
    return;
  }
  const bool onePerTarget = _wcsicmp(tag.name, L"OnePerTarget") == 0;
  if (!onePerTarget && _wcsicmp(tag.name, L"ForbidUnitType") != 0 && _wcsicmp(tag.name, L"ForbidAbstractType") != 0) {
    return;
  }
  const std::int32_t name = Field<std::int32_t>(tag.action, 0x04);
  if (name < 0) {
    uhc::Log(L"auraStacking: proto %hs: <%ls> goes after the action's <Name>; ignored",
             Field<const char*>(tag.proto, 0x10), tag.name);
    return;
  }
  const wchar_t* text = tag.text == nullptr ? L"" : tag.text;
  if (onePerTarget) {
    g_auras[{Field<std::int32_t>(tag.proto, 0x04), name}].onePerTarget = _wtoi(text) != 0;
    if (g_log) {
      uhc::Log(L"auraStacking: proto %hs, action %d: %ls %ls", Field<const char*>(tag.proto, 0x10), name, tag.name, text);
    }
    return;
  }
  Forbidden entry;
  for (const wchar_t* c = text; *c != L'\0'; ++c) {
    entry.name.push_back(static_cast<char>(*c));
  }
  if (entry.name.empty()) {
    uhc::Log(L"auraStacking: proto %hs: an empty <%ls>; ignored", Field<const char*>(tag.proto, 0x10), tag.name);
    return;
  }
  g_auras[{Field<std::int32_t>(tag.proto, 0x04), name}].forbidden.push_back(entry);
  if (g_log) {
    uhc::Log(L"auraStacking: proto %hs, action %d: %ls %ls", Field<const char*>(tag.proto, 0x10), name, tag.name, text);
  }
}

// By the table <UnitType> reads, on the first update: every name is known by then.
std::int32_t ForbiddenType(Forbidden& entry) {
  if (entry.id != -2) {
    return entry.id;
  }
  entry.id = -1;
  const char* game = *reinterpret_cast<char* const*>(kGameGlobal);
  const char* database = game == nullptr ? nullptr : Field<const char*>(game, 0x140);
  if (database == nullptr) {
    return -1;
  }
  const char* table = database + 0x190;
  std::int32_t id = -1;
  const std::int32_t bucket = kNameBucket(table, entry.name.c_str());
  if (kNameFind(table, entry.name.c_str(), bucket, &id)) {
    entry.id = id;
  } else {
    uhc::Log(L"auraStacking: <ForbidUnitType>%hs names no unit type or proto; ignored", entry.name.c_str());
  }
  return entry.id;
}

Aura* AuraOf(const char* action) {
  const char* tactics = Field<const char*>(action, 0x04);
  const char* owner = Field<const char*>(action, 0x10);
  const char* proto = owner == nullptr ? nullptr : Field<const char*>(owner, 0x5C);
  if (tactics == nullptr || proto == nullptr) {
    return nullptr;
  }
  const auto found = g_auras.find({Field<std::int32_t>(proto, 0x04), Field<std::int32_t>(tactics, 0x04)});
  return found == g_auras.end() ? nullptr : &found->second;
}

// Whether the target carries a modifier like the one this aura would give it.
bool AlreadyUnder(const char* action, const char* target) {
  const char* list = uhc::modifiers::ModifierList(target);
  if (list == nullptr) {
    return false;
  }
  const char* tactics = Field<const char*>(action, 0x04);
  const std::int32_t stat = Field<std::int8_t>(tactics, kActionStat);
  const float value = Field<float>(tactics, kActionValue);
  const auto visit = [stat, value](const char* modifier) {
    return Field<std::int32_t>(modifier, 0x64) != stat || Field<std::int32_t>(modifier, 0x78) != kMultiply ||
           Field<float>(modifier, 0x68) != value;
  };
  return uhc::modifiers::WalkModifiers(list, visit, 0) == uhc::modifiers::Walk::kStopped;
}

}  // namespace

extern "C" {

// Instead of the filter 0x9D0238, at its one call 0x9D0633.
bool __stdcall UhcAuraFilter(const char* action, const char* target) {
  if (!kFilter(action, target)) {
    return false;
  }
  Aura* aura = AuraOf(action);
  if (aura == nullptr) {
    return true;
  }
  if (aura->onePerTarget && AlreadyUnder(action, target)) {
    if (g_log && g_refusalLines < kMaxRefusalLines) {
      ++g_refusalLines;
      uhc::Log(L"auraStacking: unit %d leaves unit %d alone: <OnePerTarget>, it is under this aura already",
               Field<std::int32_t>(Field<const char*>(action, 0x10), 0x10), Field<std::int32_t>(target, 0x10));
    }
    return false;
  }
  const char* proto = Field<const char*>(target, 0x5C);
  for (Forbidden& entry : aura->forbidden) {
    const std::int32_t type = ForbiddenType(entry);
    if (type >= 0 && proto != nullptr && kProtoIsType(proto, type)) {
      if (g_log && g_refusalLines < kMaxRefusalLines) {
        ++g_refusalLines;
        uhc::Log(L"auraStacking: unit %d leaves unit %d alone: a forbidden type (%hs)",
                 Field<std::int32_t>(Field<const char*>(action, 0x10), 0x10), Field<std::int32_t>(target, 0x10),
                 entry.name.c_str());
      }
      return false;
    }
  }
  return true;
}
}

namespace uhc {

bool AuraClaim(const char* world, const char* tactics, std::int32_t proto, std::int32_t owner, std::int32_t target,
               std::uint32_t now) {
  if (tactics == nullptr || !Bit(tactics, 0x64, kActionModifyExclusive)) {
    return true;
  }
  if (world != g_claimWorld) {
    g_claimWorld = world;
    g_claims.clear();
  }
  const std::int32_t name = Field<std::int32_t>(tactics, 0x04);
  // Above 0 for every proto, so that the key never holds a zero.
  const auto aura = static_cast<std::uint32_t>(((proto + 1) << 14) | (name & 0x3FFF));
  const std::uint64_t id = (static_cast<std::uint64_t>(aura) << 32) | static_cast<std::uint32_t>(target);
  if (g_claims.size() > kMaxClaims) {
    std::erase_if(g_claims, [now](const auto& claim) { return now - claim.second.time > kClaimExpiryMs; });
  }
  const auto [claim, isNew] = g_claims.try_emplace(id, Claim{owner, now});
  if (isNew || claim->second.owner == owner) {
    claim->second.time = now;
    return true;
  }
  if (now - claim->second.time <= kClaimExpiryMs && now >= claim->second.time &&
      kUnitById(world, claim->second.owner) != nullptr) {
    if (g_log && g_refusalLines < kMaxRefusalLines) {
      ++g_refusalLines;
      uhc::Log(L"auraStacking: unit %d leaves unit %d to unit %d: <ModifyExclusive>", owner, target, claim->second.owner);
    }
    return false;
  }
  claim->second = {owner, now};
  return true;
}

Outcome ApplyAuraStacking(const Config& config) {
  const Config::Args* args = config.First("auraStacking");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") != 0) {
      Log(L"auraStacking: unknown option %hs; feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
    g_log = true;
  }
  if (!VerifyAll("auraStacking", {&sites::kAuraFilterCall, &sites::kAuraFilter}) ||
      !AddActionTagHandler(&ActionTagRead) || !OnDatabaseLoad(&NewDatabase) ||
      !WriteCall(sites::kAuraFilterCall.va, reinterpret_cast<const void*>(&UhcAuraFilterHook))) {
    return Outcome::kFailed;
  }
  Log(L"auraStacking: auras read <ForbidUnitType>, <ForbidAbstractType> and <OnePerTarget> (changes the simulation); <NoStack> is "
      L"retired, <ModifyExclusive> does it");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/aurastacking.h

```cpp
// The part of auraStacking that unitResourceAuras uses: its take runs instead of the stock update, so
// the filter of the aura update never sees it.
#pragma once

#include <cstdint>

namespace uhc {

// True if this owner may take from this target now. tactics is the aura's action (the player's copy of the
// tactics action, flags at [+64h], name at [+4]), proto the carrier's proto ID. With <ModifyExclusive> on the
// aura, one carrier holds each target, as the stock stat sum counts one exclusive modifier; it keeps it while it
// comes back within a few seconds and is alive. True for any other aura. It does not depend on the auraStacking
// key: <ModifyExclusive> is a stock tag.
bool AuraClaim(const char* world, const char* tactics, std::int32_t proto, std::int32_t owner, std::int32_t target,
               std::uint32_t now);

}  // namespace uhc
```

### src/hooks/aurastacking_hooks.asm

```asm
; auraStacking (src/features/aurastacking.cpp). One hook in the aura update FUN_009D033E.
.686
.model flat, c
option casemap :none

include common.inc

UhcAuraFilter PROTO STDCALL action:DWORD, target:DWORD

.code

; Replaces the target of the call at 0x9D0633: the filter 0x9D0238, thiscall(action, target), ret 4.
; The update reads AL. The C++ code calls the filter itself.
UhcAuraFilterHook PROC
    TRACE_ONCE "auraStacking filter (0x9D0633)"
    mov eax, dword ptr [esp+4]
    invoke UhcAuraFilter, ecx, eax
    ret 4
UhcAuraFilterHook ENDP

END
```

## veterancyBonus

Contract: [veterancyBonus](../porting-to-another-dll.md#veterancybonus).

Besides the core helpers, it needs: [`floatingtext.h`](helpers.md#floating-text), [`killobservers.h`](helpers.md#kill-observers), [`modifiers.h`](helpers.md#modifier-walk), [`prototags.h`](helpers.md#proto-tags), [`savedmarkers.h`](helpers.md#state-kept-for-a-saved-game), [`techsubtypes.h`](helpers.md#tech-subtypes), [`transformcalls.h`](helpers.md#transform-calls), [`unitinfo.h`](helpers.md#unit-info-for-the-panels), [`unitmodels.h`](helpers.md#models-on-a-unit), [`unitpanel.h`](helpers.md#unit-panel-row-the-minimized-interface), [`unittypes.h`](helpers.md#extra-abstract-unit-types), [`worldtick.h`](helpers.md#world-tick).

Sites: `CivById` `0x405C2E` (24 B), `UnitById` `0x44CC6D` (58 B), `IsA` `0x44D7FA` (105 B), `SnareApply` `0x4DD22D` (130 B), `CivByName` `0x52D6FF` (28 B), `TechByName` `0x600BE1` (16 B), `TechActive` `0x94AF27` (51 B).

### src/features/veterancy.cpp

```cpp
// veterancyBonus: a unit grows stronger with its kills.
//
//   <VeterancyBonus kills="1" modifytype="Damage">1.15</VeterancyBonus>          repeatable, in a proto
//   <VeterancyBonus kills="3" modifytype="Damage" op="add">2</VeterancyBonus>    adds instead (op="mul" is the default)
//
// Each row says: from that many kills on, this stat is multiplied by this much (or has this much added), in all
// (1.15 then 1.30 is ×1.30 at the second row, not 1.15 × 1.30; +2 then +3 is +3). modifytype takes every
// <ModifyType> name. Multiply and add rows of one stat are two separate series.
//
//   <VeterancyBonus kills="2" modifytype="Damage" tech="SomeTech">1.25</VeterancyBonus>
// A row with tech="..." counts only for a player who has that tech active: at a kill, and when the tech becomes
// active (a world tick looks at the named techs of each player), for units that already have the kills. What a
// row gave stays when its tech goes inactive. An unknown tech name is logged and its rows never count.
//
// The data file veterancy.xml (the build's data folder, hostfiles.h) holds what is not per proto:
//   <Veterancy>
//     <Civilization name="British">
//       <VeterancyDefault unittype="AbstractInfantry"> <VeterancyBonus .../> ... </VeterancyDefault>
//     </Civilization>
//     <VeterancyDefault unittype="AbstractInfantry"> <VeterancyBonus .../> ... </VeterancyDefault>
//     <VeterancyRank rank="1" name="Veteran" color="DA8228"/>
//   </Veterancy>
// A default's rows go to every proto of that unit type with no rows of its own: the first default of the player's
// civ (a <Civilization> block) whose type the player's proto has, else the first global one (outside any block);
// a proto's own rows replace the defaults entirely. An unknown civ name is logged and its block ignored. A rank's
// name (a text, or a string ID) and colour (RRGGBB) are shown by the floating text and the unit panel's row; "Rank N"
// otherwise. The option notext drops the floating text at a new rank (a mod whose own upgrades show text); the mark
// and the panel row stay.
//
// Stock's flag ExperienceUnit has no reader in the exe, so nothing counts a unit's kills. The key observes
// TakeDamage's kill path (killobservers.h, shared with killSpawn), where the attacker unit is known. The count and the bonuses are all stat
// modifiers of the game (0x4DD22D, the call of snares and auras, with no time limit), so that the game
// saves them, the stat code reads them and a transformed unit keeps them:
// - the count is a modifier of a stat no code reads, kStatKills, whose value is the kills;
// - each row reached adds a multiply modifier (operation 2) for what its total adds to the row before it, or an
//   add modifier (operation 1) for the difference. The stat sum 0x4B3C7D applies a unit's modifiers of a stat
//   oldest first: set, add or multiply. Speed starts from the proto's velocity and MaxHP from its hit points, so
//   an add is in their units; every other stock stat starts from 1.0, so an add of 0.25 is +25% of the base.
// A transform in place (0x9C754C: TransformUnit, revolutions) ends the unit's modifiers, so its seven
// calls go through a wrapper that puts the count back, and the bonuses of the kills reached that the
// new proto's rows give. The rows are read once, by proto ID; which of them count depends on the player's civ and
// techs. The hook is in hooks/killobservers_hooks.asm.
//
// Rows given: rows with a tech can be given out of kills order, so the rows a unit was given are kept on the unit, in
// a saved marker (savedmarkers.h, stat 6Ah: a tag and 96 bits, one per row of its rows in kills order). A unit
// without the marker was given every row without a tech up to its kills (as before techs), so protos whose rows name
// no tech never get one. A series' total is that of its given row with the most kills.
//
// Two tech effects of type="Data" act on one player's copy of the proto: subtype="VeterancyEnable" (0 turns the
// rows off for that player, anything else on; base 1) and subtype="VeterancyBonus" (a factor on what every row
// adds: a row of 1.30 with factor 2 gives 1.60; base 1). Ranks already granted are game modifiers and stay.
//
// A unit with a rank carries a mark, tools/rings' rank_1 to rank_5, and the unit panel's row says its rank. Both only
// show: the mark is a visual of the unit. A kill and a transform name a unit for the world tick, which hangs the
// mark; the tick looks only at units with a mark; one walk over the world's units finds the ranks of a loaded game.
#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cwchar>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "../features.h"
#include "../unitinfo.h"
#include "../floatingtext.h"
#include "../generated/sites.h"
#include "../killobservers.h"
#include "../log.h"
#include "../modifiers.h"
#include "../patch.h"
#include "../prototags.h"
#include "../savedmarkers.h"
#include "../techsubtypes.h"
#include "../transformcalls.h"
#include "../unitmodels.h"
#include "../unitpanel.h"
#include "../unittypes.h"
#include "../worldtick.h"
#include "../xmllist.h"

namespace {

constexpr std::int32_t kStatKills = 0x62;       // no stock stat or key uses it; transformSpan has 60h and 61h
constexpr std::int32_t kOperationSet = 0;
constexpr std::int32_t kOperationAdd = 1;
constexpr std::int32_t kOperationMultiply = 2;
constexpr std::uint32_t kRankColour = 0xFFFFD700;
constexpr int kMaxLogLines = 200;
constexpr std::uint32_t kGameGlobal = 0x00C66234;
constexpr std::uint32_t kMarkTickMs = 250;
constexpr std::uint32_t kTimeJumpMs = 2000;  // more than a world update: a game was loaded
constexpr std::int32_t kMarkRanks = 5;       // tools/rings has this many; a higher rank keeps the last
constexpr std::int32_t kStatGiven = 0x6A;     // savedmarkers.h: the rows a unit was given
constexpr std::uint32_t kGivenTag = 0x47544556;  // "VETG", word 0 of that marker
constexpr std::size_t kTrackedRows = 96;          // words 1 to 3 of it
constexpr std::uint32_t kTechTickMs = 500;

using XmlAttributeFn = bool(__thiscall*)(const void* node, const char* name, const void** out);
using XmlTextFn = const char*(__thiscall*)(const void* text);
using ModifyTypeFn = std::int32_t(__cdecl*)(const void* name);
using ModifierFn = std::int32_t(__thiscall*)(char* unit, std::int32_t stat, float value, float a, float b,
                                             std::int32_t c, std::int32_t operation, std::int32_t ms, std::int32_t d,
                                             std::int32_t e, std::int32_t exclusive);
const auto kXmlAttribute = reinterpret_cast<XmlAttributeFn>(0x00598F37);
const auto kXmlText = reinterpret_cast<XmlTextFn>(0x00402733);
const auto kModifyType = reinterpret_cast<ModifyTypeFn>(0x005F5645);
const auto kModifier = reinterpret_cast<ModifierFn>(0x004DD22D);
using EffectValueFn = void(__cdecl*)(std::uint8_t relativity, float* target, float base, float amount, bool unapply);
const auto kEffectValue = reinterpret_cast<EffectValueFn>(0x007F892A);
using UnitByIdFn = char*(__thiscall*)(const char* world, std::int32_t id);
const auto kUnitById = reinterpret_cast<UnitByIdFn>(0x0044CC6D);
using UnitTestFn = bool(__thiscall*)(const char* unit);
using ProtoIsTypeFn = bool(__thiscall*)(const char* proto, std::int32_t typeId);
const auto kProtoIsType = reinterpret_cast<ProtoIsTypeFn>(0x0044D7FA);
using NameBucketFn = std::int32_t(__thiscall*)(const char* table, const char* name);
using NameFindFn = bool(__thiscall*)(const char* table, const char* name, std::int32_t bucket, std::int32_t* id);
const auto kNameBucket = reinterpret_cast<NameBucketFn>(0x0058E685);
const auto kNameFind = reinterpret_cast<NameFindFn>(0x0040295B);
using TechByNameFn = std::int32_t(__thiscall*)(const char* database, const char* name);
using TechActiveFn = bool(__thiscall*)(const char* techStatus, std::int32_t playerId, std::int32_t techId);
const auto kTechByName = reinterpret_cast<TechByNameFn>(0x00600BE1);
const auto kTechActive = reinterpret_cast<TechActiveFn>(0x0094AF27);
using CivByNameFn = const char*(__thiscall*)(const char* database, const char* name);
using CivByIdFn = const char*(__thiscall*)(const char* database, std::int32_t id);
const auto kCivByName = reinterpret_cast<CivByNameFn>(0x0052D6FF);
const auto kCivById = reinterpret_cast<CivByIdFn>(0x00405C2E);

// The engine's string: one pointer to a wide, reference-counted buffer.
struct BString {
  wchar_t* text;
};
using BStringFromWideFn = BString*(__thiscall*)(BString* self, const wchar_t* text);
using BStringFromIdFn = BString*(__thiscall*)(BString* self, std::int32_t stringId);
using BStringFreeFn = void(__thiscall*)(BString* self);
const auto kBStringFromWide = reinterpret_cast<BStringFromWideFn>(0x00401A12);
const auto kBStringFromId = reinterpret_cast<BStringFromIdFn>(0x0058EA52);
const auto kBStringFree = reinterpret_cast<BStringFreeFn>(0x004010CA);

struct Row {
  std::int32_t kills;
  std::int32_t stat;
  float total;
  bool add;               // op="add": total is what is added in all; else a multiplier in all
  std::int32_t tech = -1;  // tech="...": an index of g_techs; -1 none
};

std::unordered_map<std::int32_t, std::vector<Row>> g_rows;  // by proto ID; the load fills it

// The tech names rows give, resolved to tech IDs once per database load (-2 not yet, -3 unknown).
struct TechRef {
  std::string name;
  std::int32_t id = -2;
};
std::vector<TechRef> g_techs;

std::int32_t TechIndex(const std::string& name) {
  for (std::size_t i = 0; i < g_techs.size(); ++i) {
    if (_stricmp(g_techs[i].name.c_str(), name.c_str()) == 0) {
      return static_cast<std::int32_t>(i);
    }
  }
  g_techs.push_back({name, -2});
  return static_cast<std::int32_t>(g_techs.size() - 1);
}

// A row of veterancy.xml, before its modifytype is resolved at the first use in a game.
struct DefaultRow {
  std::int32_t kills;
  std::wstring stat;
  float total;
  bool add;
  std::int32_t tech;
};
struct Default {
  std::string type;
  std::vector<DefaultRow> source;
  std::int32_t typeId = -1;
  std::vector<Row> rows;  // resolved, sorted by kills
  std::string civ;        // the <Civilization> block's name; empty: global
  const char* civObject = nullptr;  // resolved; null with a civ name: unknown, the block is ignored
};
std::vector<Default> g_defaults;  // in file order
bool g_resolved = false;          // the defaults' names are resolved against this database load

struct RankStyle {
  std::wstring name;            // empty: "Rank N"
  std::int32_t stringId = -1;   // a name made of digits is a string ID
  std::uint32_t colour = kRankColour;
};
std::map<std::int32_t, RankStyle> g_styles;  // by rank
std::wstring g_file;                         // veterancy.xml, for the log

struct TechOverride {
  std::int32_t id = -1;  // the proto ID the copy had: a reused pointer with another ID is ignored
  float enabled = 1.0f;
  float factor = 1.0f;
};
std::unordered_map<const char*, TechOverride> g_tech;  // by the player's copy of the proto
bool g_log = false;
bool g_text = true;  // notext: no floating text at a new rank; the mark and the panel row stay
bool g_anyTechRows = false;  // some row names a tech: the tech tick has work
std::map<std::pair<std::int32_t, std::int32_t>, bool> g_techSeen;  // (player, tech ID): active at the last look
const char* g_techWorld = nullptr;
std::uint32_t g_nextTechLook = 0;
int g_logLines = 0;

bool g_marks = false;                     // the sites of the marks are stock
std::int32_t g_rankModels[kMarkRanks + 1];  // by rank; -2: not looked up yet
std::int32_t g_noBone = -2;
std::map<std::int32_t, std::int32_t> g_marked;  // by unit ID: the rank it shows
std::vector<std::int32_t> g_pending;            // unit IDs whose mark may have changed
bool g_noArt = false;
bool g_scan = true;
const char* g_world = nullptr;
std::uint32_t g_lastTime = 0;
std::uint32_t g_nextMark = 0;

const TechOverride* TechFor(const char* copy) {
  if (g_tech.empty()) {
    return nullptr;
  }
  const auto found = g_tech.find(copy);
  return found != g_tech.end() && found->second.id == *reinterpret_cast<const std::int32_t*>(copy + 8)
             ? &found->second
             : nullptr;
}

// The rows apply to this copy, and a row's total as the tech leaves it.
bool EnabledFor(const char* copy) {
  const TechOverride* tech = TechFor(copy);
  return tech == nullptr || tech->enabled != 0.0f;
}

float TotalFor(const char* copy, float total, bool add) {
  const TechOverride* tech = TechFor(copy);
  if (tech == nullptr || tech->factor == 1.0f) {
    return total;
  }
  if (add) {
    return total * tech->factor;
  }
  const float scaled = 1.0f + (total - 1.0f) * tech->factor;
  return scaled > 0.0f ? scaled : 0.0f;
}

TechOverride& TechSlot(char* proto) {
  TechOverride& slot = g_tech[proto];
  const std::int32_t id = *reinterpret_cast<const std::int32_t*>(proto + 8);
  if (slot.id != id) {
    slot = TechOverride{};
    slot.id = id;
  }
  return slot;
}

void ChangeTech(char* proto, float* field, float amount, std::uint8_t relativity, bool unapply, const wchar_t* name) {
  const float before = *field;
  kEffectValue(relativity, field, 1.0f, amount, unapply);
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    uhc::Log(L"veterancyBonus: proto %d, tech subtype %ls, relativity %u, amount %g%ls: %g -> %g",
             *reinterpret_cast<const std::int32_t*>(proto + 8), name, relativity, static_cast<double>(amount),
             unapply ? L" (removed)" : L"", static_cast<double>(before), static_cast<double>(*field));
  }
}

void ChangeEnable(char* proto, const char*, float amount, std::uint8_t relativity, bool unapply) {
  ChangeTech(proto, &TechSlot(proto).enabled, amount, relativity, unapply, L"VeterancyEnable");
}

void ChangeFactor(char* proto, const char*, float amount, std::uint8_t relativity, bool unapply) {
  ChangeTech(proto, &TechSlot(proto).factor, amount, relativity, unapply, L"VeterancyBonus");
}

void ForgetOnDataLoad(char*) {
  g_resolved = false;
  g_tech.clear();
  g_rows.clear();  // the protos are read again after this
  for (TechRef& tech : g_techs) {
    tech.id = -2;
  }
  g_techSeen.clear();
  g_techWorld = nullptr;
  g_marked.clear();
  g_pending.clear();
  std::fill(std::begin(g_rankModels), std::end(g_rankModels), -2);
  g_noBone = -2;
  g_noArt = false;
  g_scan = true;
}

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

// op: absent or "mul" multiplies, "add" adds; false for anything else.
bool ParseOp(const char* op, bool* add) {
  *add = op != nullptr && _stricmp(op, "add") == 0;
  return op == nullptr || *add || _stricmp(op, "mul") == 0;
}

// A multiplier must be positive; an amount added, not zero.
bool ValidRow(std::int32_t kills, std::int32_t stat, float total, bool add) {
  return kills >= 1 && stat >= 0 && (add ? total != 0.0f : total > 0.0f);
}

void SortRows(std::vector<Row>& rows) {
  std::stable_sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.kills < b.kills; });
}

const char* Database() {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  return game == nullptr ? nullptr : Field<const char*>(game, 0x140);
}

// The defaults' unit types and modifytypes, by name, once per database load: the protos and every <ModifyType>
// name (the keys' too) are known by the time a unit asks.
void ResolveDefaults() {
  const char* database = Database();
  if (g_resolved || database == nullptr) {
    return;
  }
  g_resolved = true;
  for (TechRef& tech : g_techs) {
    tech.id = kTechByName(database, tech.name.c_str());
    if (tech.id < 0) {
      tech.id = -3;
      uhc::Log(L"veterancyBonus: no tech named %hs; the rows that name it never count", tech.name.c_str());
    }
  }
  const char* table = database + 0x190;
  for (Default& entry : g_defaults) {
    entry.typeId = -1;
    entry.rows.clear();
    entry.civObject = nullptr;
    if (!entry.civ.empty()) {
      entry.civObject = kCivByName(database, entry.civ.c_str());
      if (entry.civObject == nullptr) {
        uhc::Log(L"veterancyBonus: %ls: unknown civilization %hs; its default rows for %hs are ignored", g_file.c_str(),
                 entry.civ.c_str(), entry.type.c_str());
        continue;
      }
    }
    std::int32_t id = -1;
    if (!kNameFind(table, entry.type.c_str(), kNameBucket(table, entry.type.c_str()), &id)) {
      uhc::Log(L"veterancyBonus: %ls: unknown unit type %hs; its default rows are ignored", g_file.c_str(),
               entry.type.c_str());
      continue;
    }
    entry.typeId = id;
    for (const DefaultRow& row : entry.source) {
      BString name{nullptr};
      kBStringFromWide(&name, row.stat.c_str());
      const std::int32_t stat = kModifyType(&name);
      kBStringFree(&name);
      if (!ValidRow(row.kills, stat, row.total, row.add)) {
        uhc::Log(L"veterancyBonus: %ls: %hs: a row with kills %d, modifytype %ls, value %g is not valid; ignored",
                 g_file.c_str(), entry.type.c_str(), row.kills, row.stat.c_str(), static_cast<double>(row.total));
        continue;
      }
      entry.rows.push_back({row.kills, stat, row.total, row.add, row.tech});
    }
    SortRows(entry.rows);
    if (g_log) {
      uhc::Log(L"veterancyBonus: %u default rows for unit type %hs (%d)%ls%hs", static_cast<unsigned>(entry.rows.size()),
               entry.type.c_str(), entry.typeId, entry.civ.empty() ? L"" : L", civilization ", entry.civ.c_str());
    }
  }
}

// A player's civ object, or null.
const char* CivOf(const char* player) {
  const char* database = Database();
  if (database == nullptr || player == nullptr || Field<std::int32_t>(player, 0x24) <= 0) {
    return nullptr;
  }
  return kCivById(database, *Field<const std::int32_t*>(player, 0x20));
}

// The rows of a unit (its player's copy of its proto): the proto's own, else the first default of the player's civ
// whose unit type it has, else the first global one; null if none.
const std::vector<Row>* RowsFor(const char* unit) {
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  if (proto == nullptr) {
    return nullptr;
  }
  const auto found = g_rows.find(Field<std::int32_t>(proto, 8));
  if (found != g_rows.end()) {
    return &found->second;
  }
  if (g_defaults.empty()) {
    return nullptr;
  }
  ResolveDefaults();
  const char* civ = nullptr;
  bool civLooked = false;
  for (int pass = 0; pass < 2; ++pass) {
    for (const Default& entry : g_defaults) {
      if (entry.civ.empty() != (pass == 1) || entry.typeId < 0 || entry.rows.empty()) {
        continue;
      }
      if (pass == 0) {
        if (!civLooked) {
          civ = CivOf(Field<const char*>(unit, 0x44));
          civLooked = true;
        }
        if (civ == nullptr || entry.civObject != civ) {
          continue;
        }
      }
      if (kProtoIsType(proto, entry.typeId)) {
        return &entry.rows;
      }
    }
  }
  return nullptr;
}

// A row counts for this player: it names no tech, or a known tech the player has active.
bool RowActive(const Row& row, const char* player) {
  if (row.tech < 0) {
    return true;
  }
  ResolveDefaults();
  const std::int32_t id = row.tech < static_cast<std::int32_t>(g_techs.size()) ? g_techs[row.tech].id : -3;
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  const char* world = game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
  const char* status = world == nullptr ? nullptr : Field<const char*>(world, 0x7C);
  return id >= 0 && status != nullptr && player != nullptr && kTechActive(status, Field<std::int32_t>(player, 0), id);
}

bool AnyTech(const std::vector<Row>& rows) {
  return std::any_of(rows.begin(), rows.end(), [](const Row& row) { return row.tech >= 0; });
}

bool AnyRows() { return !g_rows.empty() || !g_defaults.empty(); }

std::wstring RankName(std::int32_t rank) {
  const auto found = g_styles.find(rank);
  if (found != g_styles.end()) {
    if (found->second.stringId >= 0) {
      BString text{nullptr};
      kBStringFromId(&text, found->second.stringId);
      std::wstring copy = text.text != nullptr ? text.text : L"";
      kBStringFree(&text);
      if (!copy.empty()) {
        return copy;
      }
    } else if (!found->second.name.empty()) {
      return found->second.name;
    }
  }
  wchar_t text[32];
  swprintf_s(text, L"Rank %d", rank);
  return text;
}

std::uint32_t RankColour(std::int32_t rank) {
  const auto found = g_styles.find(rank);
  return found != g_styles.end() ? found->second.colour : kRankColour;
}

std::string Trim(const std::string& text);

bool __cdecl ReadVeterancyBonus(void*, const char* node, char* proto) {
  const std::int32_t id = Field<std::int32_t>(proto, 8);
  const void* killsText = nullptr;
  const void* typeText = nullptr;
  const char* amount = kXmlText(node + 0x14);
  if (!kXmlAttribute(node, "kills", &killsText) || killsText == nullptr ||
      !kXmlAttribute(node, "modifytype", &typeText) || typeText == nullptr || amount == nullptr) {
    uhc::Log(L"veterancyBonus: proto %d: a row needs kills, modifytype and a value; ignored", id);
    return true;
  }
  const char* digits = kXmlText(killsText);
  const std::int32_t kills = digits != nullptr ? std::atoi(digits) : 0;
  const std::int32_t stat = kModifyType(typeText);
  const float total = static_cast<float>(std::atof(amount));
  const void* opText = nullptr;
  const char* op = kXmlAttribute(node, "op", &opText) && opText != nullptr ? kXmlText(opText) : nullptr;
  bool add = false;
  if (!ParseOp(op, &add)) {
    uhc::Log(L"veterancyBonus: proto %d: op=\"%hs\" is neither mul nor add; the row is ignored", id, op);
    return true;
  }
  if (!ValidRow(kills, stat, total, add)) {
    uhc::Log(L"veterancyBonus: proto %d: a row with kills %d, stat %d, value %hs is not valid; ignored", id, kills, stat,
             amount);
    return true;
  }
  const void* techText = nullptr;
  const char* techName = kXmlAttribute(node, "tech", &techText) && techText != nullptr ? kXmlText(techText) : nullptr;
  const std::string tech = techName != nullptr ? Trim(techName) : std::string();
  if (techName != nullptr && tech.empty()) {
    uhc::Log(L"veterancyBonus: proto %d: a row with an empty tech=\"\" is ignored", id);
    return true;
  }
  std::vector<Row>& rows = g_rows[id];
  rows.push_back({kills, stat, total, add, tech.empty() ? -1 : TechIndex(tech)});
  SortRows(rows);
  if (!tech.empty()) {
    g_anyTechRows = true;
  }
  if (g_log) {
    uhc::Log(L"veterancyBonus: proto %d: from %d kills, stat %d %ls%g%ls%hs", id, kills, stat, add ? L"+" : L"x",
             static_cast<double>(total), tech.empty() ? L"" : L", with tech ", tech.c_str());
  }
  return true;
}

// The modifier that holds the count, or null.
char* FindCount(const char* unit) {
  const char* list = uhc::modifiers::ModifierList(unit);
  if (list == nullptr) {
    return nullptr;
  }
  char* found = nullptr;
  auto visit = [&found](const char* action) {
    if (Field<std::int32_t>(action, 0x64) != kStatKills) {
      return true;
    }
    found = const_cast<char*>(action);
    return false;
  };
  uhc::modifiers::WalkModifiers(list, visit, 0);
  return found;
}

float KillsOf(const char* unit) {
  const char* count = FindCount(unit);
  return count != nullptr ? Field<float>(count, 0x68) : 0.0f;
}

// The rows a unit was given, one bit per row of its rows (in kills order).
struct Given {
  std::uint32_t bits[3] = {0, 0, 0};
  bool Has(std::size_t i) const { return i < kTrackedRows && (bits[i / 32] >> (i % 32) & 1) != 0; }
  void Set(std::size_t i) {
    if (i < kTrackedRows) {
      bits[i / 32] |= 1u << (i % 32);
    }
  }
};

// From the unit's marker; without one, every row without a tech up to `upTo` kills (what a unit was given before
// rows had techs, and all a unit gets while its rows name none).
Given GivenOf(const char* unit, const std::vector<Row>& rows, float upTo) {
  Given given;
  if (char* marker = uhc::markers::Find(unit, kStatGiven, kGivenTag)) {
    for (int w = 0; w < 3; ++w) {
      given.bits[w] = uhc::markers::Word(marker, w + 1);
    }
    return given;
  }
  for (std::size_t i = 0; i < rows.size(); ++i) {
    if (rows[i].tech < 0 && static_cast<float>(rows[i].kills) <= upTo) {
      given.Set(i);
    }
  }
  return given;
}

void SaveGiven(char* unit, const Given& given) {
  char* marker = uhc::markers::Find(unit, kStatGiven, kGivenTag);
  if (marker == nullptr) {
    marker = uhc::markers::Take(unit, kStatGiven);
  }
  if (marker == nullptr) {
    return;
  }
  uhc::markers::Word(marker, 0) = kGivenTag;
  for (int w = 0; w < 3; ++w) {
    uhc::markers::Word(marker, w + 1) = given.bits[w];
  }
}

// Each distinct kills value among the rows given is a rank.
std::int32_t RankOf(const std::vector<Row>& rows, const Given& given) {
  std::int32_t rank = 0;
  std::int32_t last = 0;
  for (std::size_t i = 0; i < rows.size(); ++i) {
    if (!given.Has(i) || rows[i].kills == last) {
      continue;
    }
    ++rank;
    last = rows[i].kills;
  }
  return rank;
}

std::int32_t RankOfUnit(const char* unit) {
  const std::vector<Row>* rows = RowsFor(unit);
  return rows == nullptr ? 0 : RankOf(*rows, GivenOf(unit, *rows, KillsOf(unit)));
}

std::int32_t RankModel(std::int32_t rank) {
  std::int32_t& model = g_rankModels[rank];
  if (model == -2) {
    wchar_t path[64];
    swprintf_s(path, L"effects\\uhc_rings\\rank_%d.xml", rank);
    model = uhc::ModelOfPath(path);
  }
  return model;
}

// False: try again at the next tick.
bool UpdateMark(const char* world, std::int32_t id) {
  char* unit = kUnitById(world, id);
  if (unit == nullptr) {
    return true;
  }
  const std::int32_t rank = (std::min)(RankOfUnit(unit), kMarkRanks);
  const auto marked = g_marked.find(id);
  const std::int32_t shown = marked != g_marked.end() ? marked->second : 0;
  if (shown != 0 && shown != rank) {
    uhc::RemoveUnitModel(unit, RankModel(shown));
    g_marked.erase(id);
  }
  if (rank == 0) {
    return true;
  }
  if (g_noBone == -2) {
    g_noBone = uhc::NoBone();
  }
  const std::int32_t model = RankModel(rank);
  if (model == -1) {
    return false;
  }
  const uhc::ModelHang hang = uhc::HangUnitModel(unit, model, g_noBone);
  if (hang == uhc::ModelHang::kRetry) {
    return false;
  }
  if (hang == uhc::ModelHang::kNotInGame) {
    g_noArt = true;
    uhc::RemoveUnitModel(unit, model);
    uhc::Log(L"veterancyBonus: effects\\uhc_rings\\rank_%d.xml is not in the game: no rank marks", rank);
    return true;
  }
  g_marked[id] = rank;
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    uhc::Log(L"veterancyBonus: unit %d shows rank %d", id, rank);
  }
  return true;
}

void ScanWorld(const char* world) {
  const auto* table = Field<char* const*>(world, 0x0C);
  const std::int32_t count = Field<std::int32_t>(world, 0x10);
  for (std::int32_t i = 0; table != nullptr && i < count; ++i) {
    const char* unit = table[i];
    const char* proto = unit != nullptr ? Field<const char*>(unit, 0x5C) : nullptr;
    if (proto != nullptr && RowsFor(unit) != nullptr && FindCount(unit) != nullptr) {
      g_pending.push_back(Field<std::int32_t>(unit, 0x10));
    }
  }
}

void Tick(char* world, std::int32_t) {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  if (game == nullptr || world != Field<const char*>(game, 0x13C) || !AnyRows() || g_noArt) {
    return;
  }
  const std::uint32_t now = Field<std::uint32_t>(world, 0x108);
  if (world != g_world || now < g_lastTime || now > g_lastTime + kTimeJumpMs) {
    g_marked.clear();  // another game: its unit IDs are not these
    g_pending.clear();
    g_world = world;
    g_nextMark = 0;
    g_scan = true;
  }
  g_lastTime = now;
  if (now < g_nextMark) {
    return;
  }
  g_nextMark = now + kMarkTickMs;
  if (g_scan) {
    g_scan = false;
    ScanWorld(world);
  }
  for (auto it = g_marked.begin(); it != g_marked.end();) {
    char* unit = kUnitById(world, it->first);
    if (unit != nullptr && (*reinterpret_cast<UnitTestFn const* const*>(unit))[0xA4 / 4](unit)) {
      ++it;
      continue;
    }
    if (unit != nullptr) {
      uhc::RemoveUnitModel(unit, RankModel(it->second));  // the corpse does not keep it
    }
    if (g_log && g_logLines < kMaxLogLines) {
      ++g_logLines;
      uhc::Log(L"veterancyBonus: unit %d is gone, and its mark", it->first);
    }
    it = g_marked.erase(it);
  }
  std::vector<std::int32_t> waiting;
  waiting.swap(g_pending);
  for (const std::int32_t id : waiting) {
    if (!UpdateMark(world, id)) {
      g_pending.push_back(id);
    }
  }
}

// A series' total: that of its given row with the most kills (the later one of equal kills); none: 1, or 0 to add.
float SeriesTotal(const std::vector<Row>& rows, const Given& given, std::int32_t stat, bool add) {
  float total = add ? 0.0f : 1.0f;
  for (std::size_t i = 0; i < rows.size(); ++i) {
    if (given.Has(i) && rows[i].stat == stat && rows[i].add == add) {
      total = rows[i].total;
    }
  }
  return total;
}

// Gives row i: the modifier of what its series' total becomes against what it was, so the total from that rank on
// is the row's (a row given out of kills order changes nothing when its series already has a row of more kills).
// Returns the value given (1, or 0 to add, when nothing changed).
float GiveRow(char* unit, const char* proto, const std::vector<Row>& rows, Given* given, std::size_t i) {
  const Row& row = rows[i];
  const float before = SeriesTotal(rows, *given, row.stat, row.add);
  given->Set(i);
  const float after = SeriesTotal(rows, *given, row.stat, row.add);
  if (row.add) {
    const float amount = TotalFor(proto, after, true) - TotalFor(proto, before, true);
    if (amount != 0.0f) {
      kModifier(unit, row.stat, amount, -1.0f, -1.0f, 0, kOperationAdd, 0, -1, -1, 0);
    }
    return amount;
  }
  const float from = TotalFor(proto, before, false);
  if (from <= 0.0f) {
    return 1.0f;  // a factor took the row before to 0: nothing to scale
  }
  const float ratio = TotalFor(proto, after, false) / from;
  if (ratio != 1.0f) {
    kModifier(unit, row.stat, ratio, -1.0f, -1.0f, 0, kOperationMultiply, 0, -1, -1, 0);
  }
  return ratio;
}

// Gives every row the unit's kills reach that counts for its player and was not given yet, in kills order. `upTo`:
// the kills whose rows without a tech a unit with no marker already has. Returns the rank before and after.
struct Synced {
  std::int32_t before = 0;
  std::int32_t after = 0;
  float applied = 1.0f;  // the last value given, for the log
  bool add = false;
  bool changed = false;
};
Synced GiveReached(char* unit, const std::vector<Row>& rows, float kills, float upTo) {
  Synced out;
  const char* proto = Field<const char*>(unit, 0x5C);
  const char* player = Field<const char*>(unit, 0x44);
  Given given = GivenOf(unit, rows, upTo);
  out.before = RankOf(rows, given);
  for (std::size_t i = 0; i < rows.size(); ++i) {
    if (static_cast<float>(rows[i].kills) > kills) {
      break;
    }
    if (given.Has(i) || (i >= kTrackedRows && static_cast<float>(rows[i].kills) <= upTo) || !RowActive(rows[i], player)) {
      continue;
    }
    out.applied = GiveRow(unit, proto, rows, &given, i);
    out.add = rows[i].add;
    out.changed = true;
  }
  if (out.changed && AnyTech(rows)) {
    SaveGiven(unit, given);  // rows with a tech: the rows given are no longer a function of the kills
  }
  out.after = RankOf(rows, given);
  return out;
}

// The floating text of a new rank (not with notext), and its mark.
void ShowRank(char* unit, std::int32_t rank) {
  if (g_text) {
    const auto style = g_styles.find(rank);
    if (style != g_styles.end() && style->second.stringId >= 0) {
      uhc::ShowUnitText(unit, nullptr, style->second.stringId, style->second.colour);
    } else {
      uhc::ShowUnitText(unit, RankName(rank).c_str(), -1, RankColour(rank));
    }
  }
  if (g_marks) {
    g_pending.push_back(Field<std::int32_t>(unit, 0x10));
  }
}

// Around the transform in place, which ends the unit's modifiers.
float KillsBeforeTransform(const char* unit) {
  const char* count = AnyRows() ? FindCount(unit) : nullptr;
  return count != nullptr ? Field<float>(count, 0x68) : 0.0f;
}

void ShowRank(char* unit, std::int32_t rank);

void RestoreAfterTransform(char* unit, float kills) {
  if (kills < 1.0f || FindCount(unit) != nullptr) {
    return;
  }
  if (g_marks) {
    g_pending.push_back(Field<std::int32_t>(unit, 0x10));
  }
  kModifier(unit, kStatKills, kills, -1.0f, -1.0f, 0, kOperationSet, 0, -1, -1, 0);
  const char* now = Field<const char*>(unit, 0x5C);
  const std::vector<Row>* rows = RowsFor(unit);
  if (rows == nullptr) {
    return;
  }
  // The same modifiers, in the same order, as the kills made them: the stat sum applies them one after the
  // other (0x4B3C7D), so a multiply and an add of one stat give another result in another order. The transform
  // ended the marker of the rows given: the new proto's rows are given afresh, those with a tech if it is active.
  GiveReached(unit, *rows, kills, 0.0f);
  if (g_log) {
    uhc::Log(L"veterancyBonus: unit %d keeps %g kills as proto %d", Field<std::int32_t>(unit, 0x10),
             static_cast<double>(kills), Field<std::int32_t>(now, 8));
  }
}

// veterancy.xml: a small reader of elements with attributes, comments and the declaration skipped.
struct XmlElement {
  std::string tag;                               // lowercase
  std::map<std::string, std::string> attributes;  // names in lowercase
  std::string text;                              // the element's own text, untrimmed
  int parent = -1;
};

std::string Lower(std::string text) {
  for (char& c : text) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return text;
}

std::string Trim(const std::string& text) {
  const size_t begin = text.find_first_not_of(" \t\r\n");
  return begin == std::string::npos ? std::string() : text.substr(begin, text.find_last_not_of(" \t\r\n") - begin + 1);
}

std::string Decode(const std::string& text) {
  static const std::pair<const char*, char> kEntities[] = {
      {"&lt;", '<'}, {"&gt;", '>'}, {"&quot;", '"'}, {"&apos;", '\''}, {"&amp;", '&'}};
  std::string out;
  for (size_t i = 0; i < text.size();) {
    bool done = false;
    for (const auto& [entity, c] : kEntities) {
      const size_t length = std::char_traits<char>::length(entity);
      if (text.compare(i, length, entity) == 0) {
        out += c;
        i += length;
        done = true;
        break;
      }
    }
    if (!done) {
      out += text[i++];
    }
  }
  return out;
}

bool IsNameChar(char c) {
  return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-' || c == ':' || c == '.';
}

// False if the file is not well formed.
bool ParseElements(const std::string& text, std::vector<XmlElement>* out) {
  std::vector<int> open;
  size_t pos = 0;
  while (pos < text.size()) {
    const size_t lt = text.find('<', pos);
    if (!open.empty()) {
      (*out)[open.back()].text += text.substr(pos, lt == std::string::npos ? std::string::npos : lt - pos);
    }
    if (lt == std::string::npos) {
      break;
    }
    if (text.compare(lt, 4, "<!--") == 0) {
      const size_t end = text.find("-->", lt + 4);
      if (end == std::string::npos) {
        return false;
      }
      pos = end + 3;
      continue;
    }
    // The end of the tag, past any '>' inside a quoted value.
    size_t gt = lt + 1;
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
    pos = gt + 1;
    if (text[lt + 1] == '?' || text[lt + 1] == '!') {
      continue;
    }
    if (text[lt + 1] == '/') {
      const std::string name = Lower(Trim(text.substr(lt + 2, gt - lt - 2)));
      if (open.empty() || (*out)[open.back()].tag != name) {
        return false;
      }
      open.pop_back();
      continue;
    }
    XmlElement element;
    size_t i = lt + 1;
    while (i < gt && IsNameChar(text[i])) {
      ++i;
    }
    element.tag = Lower(text.substr(lt + 1, i - lt - 1));
    if (element.tag.empty()) {
      return false;
    }
    const bool closed = text[gt - 1] == '/';
    const size_t end = closed ? gt - 1 : gt;
    while (i < end) {
      if (std::isspace(static_cast<unsigned char>(text[i]))) {
        ++i;
        continue;
      }
      const size_t nameStart = i;
      while (i < end && IsNameChar(text[i])) {
        ++i;
      }
      const std::string name = Lower(text.substr(nameStart, i - nameStart));
      while (i < end && std::isspace(static_cast<unsigned char>(text[i]))) {
        ++i;
      }
      if (name.empty() || i >= end || text[i] != '=') {
        return false;
      }
      ++i;
      while (i < end && std::isspace(static_cast<unsigned char>(text[i]))) {
        ++i;
      }
      if (i >= end || (text[i] != '"' && text[i] != '\'')) {
        return false;
      }
      const size_t close = text.find(text[i], i + 1);
      if (close == std::string::npos || close >= end) {
        return false;
      }
      element.attributes[name] = Decode(text.substr(i + 1, close - i - 1));
      i = close + 1;
    }
    element.parent = open.empty() ? -1 : open.back();
    out->push_back(std::move(element));
    if (!closed) {
      open.push_back(static_cast<int>(out->size()) - 1);
    }
  }
  return open.empty();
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

const std::string* Attribute(const XmlElement& element, const char* name) {
  const auto found = element.attributes.find(name);
  return found == element.attributes.end() ? nullptr : &found->second;
}

bool AllDigits(const std::string& text) {
  return !text.empty() && std::all_of(text.begin(), text.end(), [](char c) { return c >= '0' && c <= '9'; });
}

// The file as UTF-8, whether it was saved as UTF-8 (with or without a BOM) or UTF-16 LE.
std::string AsUtf8(const std::string& raw) {
  if (raw.size() >= 2 && static_cast<unsigned char>(raw[0]) == 0xFF && static_cast<unsigned char>(raw[1]) == 0xFE) {
    const wchar_t* wide = reinterpret_cast<const wchar_t*>(raw.data() + 2);
    const int count = static_cast<int>((raw.size() - 2) / 2);
    const int length = WideCharToMultiByte(CP_UTF8, 0, wide, count, nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<size_t>(length), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide, count, out.data(), length, nullptr, nullptr);
    return out;
  }
  return raw.compare(0, 3, "\xEF\xBB\xBF") == 0 ? raw.substr(3) : raw;
}

// Reads veterancy.xml. A missing file is no error unless the cfg names it; a malformed one is.
bool LoadDataFile(const std::string& arg) {
  std::wstring path;
  std::string raw;
  const bool read = uhc::ReadDataListFile(arg, L"veterancy.xml", &path, &raw);
  g_file = path;
  if (!read) {
    if (!arg.empty()) {
      uhc::Log(L"veterancyBonus: cannot read %ls (error %lu); feature not applied", path.c_str(), GetLastError());
      return false;
    }
    return true;
  }
  std::vector<XmlElement> elements;
  if (!ParseElements(AsUtf8(raw), &elements)) {
    uhc::Log(L"veterancyBonus: %ls is not well-formed XML; feature not applied", path.c_str());
    return false;
  }
  std::map<int, size_t> defaults;      // element index -> g_defaults index
  std::map<int, std::string> civs;      // element index of a <Civilization> -> its name
  for (size_t index = 0; index < elements.size(); ++index) {
    const XmlElement& element = elements[index];
    if (element.tag == "veterancy") {
      continue;
    }
    if (element.tag == "civilization") {
      const std::string* name = Attribute(element, "name");
      if (name == nullptr || Trim(*name).empty() || element.parent < 0 || elements[element.parent].tag != "veterancy") {
        uhc::Log(L"veterancyBonus: %ls: a Civilization needs a name and sits in <Veterancy>; its rows are ignored",
                 path.c_str());
        continue;
      }
      civs[static_cast<int>(index)] = Trim(*name);
      continue;
    }
    if (element.tag == "veterancydefault") {
      const std::string* type = Attribute(element, "unittype");
      if (type == nullptr || Trim(*type).empty()) {
        uhc::Log(L"veterancyBonus: %ls: a VeterancyDefault without unittype is ignored", path.c_str());
        continue;
      }
      std::string civ;
      if (element.parent >= 0 && elements[element.parent].tag == "civilization") {
        const auto owner = civs.find(element.parent);
        if (owner == civs.end()) {
          continue;  // its Civilization was rejected (logged)
        }
        civ = owner->second;
      } else if (element.parent >= 0 && elements[element.parent].tag != "veterancy") {
        uhc::Log(L"veterancyBonus: %ls: a VeterancyDefault inside <%hs> is ignored", path.c_str(),
                 elements[element.parent].tag.c_str());
        continue;
      }
      defaults[static_cast<int>(index)] = g_defaults.size();
      Default entry;
      entry.type = Trim(*type);
      entry.civ = civ;
      g_defaults.push_back(std::move(entry));
      continue;
    }
    if (element.tag == "veterancybonus") {
      const auto owner = defaults.find(element.parent);
      if (owner == defaults.end()) {
        uhc::Log(L"veterancyBonus: %ls: a VeterancyBonus outside a VeterancyDefault is ignored", path.c_str());
        continue;
      }
      Default& entry = g_defaults[owner->second];
      const std::string* kills = Attribute(element, "kills");
      const std::string* stat = Attribute(element, "modifytype");
      const std::string* op = Attribute(element, "op");
      const std::string* tech = Attribute(element, "tech");
      const std::string value = Trim(element.text);
      bool add = false;
      if (kills == nullptr || stat == nullptr || value.empty() || !ParseOp(op == nullptr ? nullptr : op->c_str(), &add) ||
          (tech != nullptr && Trim(*tech).empty())) {
        uhc::Log(L"veterancyBonus: %ls: %hs: a row needs kills, modifytype, a value, op mul or add, and a tech name if "
                 L"it has tech=; ignored",
                 path.c_str(), entry.type.c_str());
        continue;
      }
      const std::int32_t techIndex = tech == nullptr ? -1 : TechIndex(Trim(*tech));
      g_anyTechRows = g_anyTechRows || techIndex >= 0;
      entry.source.push_back({std::atoi(kills->c_str()), Wide(Trim(*stat)), static_cast<float>(std::atof(value.c_str())),
                              add, techIndex});
      continue;
    }
    if (element.tag == "veterancyrank") {
      const std::string* rankText = Attribute(element, "rank");
      const std::int32_t rank = rankText != nullptr ? std::atoi(rankText->c_str()) : 0;
      if (rank < 1) {
        uhc::Log(L"veterancyBonus: %ls: a VeterancyRank needs rank 1 or more; ignored", path.c_str());
        continue;
      }
      RankStyle style;
      if (const std::string* name = Attribute(element, "name")) {
        const std::string trimmed = Trim(*name);
        if (AllDigits(trimmed)) {
          style.stringId = std::atoi(trimmed.c_str());
        } else {
          style.name = Wide(trimmed);
        }
      }
      if (const std::string* colour = Attribute(element, "color")) {
        std::string hex = Trim(*colour);
        if (!hex.empty() && hex[0] == '#') {
          hex.erase(0, 1);
        }
        char* stop = nullptr;
        const unsigned long rgb = std::strtoul(hex.c_str(), &stop, 16);
        if (hex.size() != 6 || stop != hex.c_str() + 6) {
          uhc::Log(L"veterancyBonus: %ls: rank %d: color \"%hs\" is not RRGGBB; the default is kept", path.c_str(), rank,
                   colour->c_str());
        } else {
          style.colour = 0xFF000000u | static_cast<std::uint32_t>(rgb);
        }
      }
      g_styles[rank] = style;
      continue;
    }
    uhc::Log(L"veterancyBonus: %ls: unknown element <%hs>; ignored", path.c_str(), element.tag.c_str());
  }
  return true;
}

}  // namespace

// The shared kill observer (killobservers.h), for every killing blow.
static void VeterancyKill(char* attacker, char*, std::int32_t, char* victim) {
  if (attacker == nullptr || victim == nullptr) {
    return;
  }
  const char* proto = Field<const char*>(attacker, 0x5C);
  const std::vector<Row>* rows = RowsFor(attacker);
  if (rows == nullptr || !EnabledFor(proto)) {
    return;
  }
  const char* attackerPlayer = Field<const char*>(attacker, 0x44);
  const char* victimPlayer = Field<const char*>(victim, 0x44);
  if (attackerPlayer == nullptr || victimPlayer == nullptr) {
    return;
  }
  const std::int32_t victimOwner = Field<std::int32_t>(victimPlayer, 0);
  if (victimOwner == 0 || victimOwner == Field<std::int32_t>(attackerPlayer, 0)) {
    return;  // Gaia, which is hunted game too, or a unit of its own
  }
  std::int32_t kills = 1;
  if (char* count = FindCount(attacker)) {
    kills = static_cast<std::int32_t>(Field<float>(count, 0x68)) + 1;
    *reinterpret_cast<float*>(count + 0x68) = static_cast<float>(kills);
  } else if (kModifier(attacker, kStatKills, 1.0f, -1.0f, -1.0f, 0, kOperationSet, 0, -1, -1, 0) == -1) {
    return;  // no action manager
  }
  const Synced synced = GiveReached(attacker, *rows, static_cast<float>(kills), static_cast<float>(kills - 1));
  const bool reached = synced.after > synced.before;
  if (reached) {
    ShowRank(attacker, synced.after);
  }
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    if (reached) {
      uhc::Log(L"veterancyBonus: unit %d, proto %d: %d kills, a new rank, rank %d, %ls%g",
               Field<std::int32_t>(attacker, 0x10), Field<std::int32_t>(proto, 8), kills, synced.after,
               synced.add ? L"+" : L"x", static_cast<double>(synced.applied));
    } else {
      uhc::Log(L"veterancyBonus: unit %d, proto %d: %d kills, rank %d", Field<std::int32_t>(attacker, 0x10),
               Field<std::int32_t>(proto, 8), kills, synced.after);
    }
  }
}

// Every 500 ms of game time, while some row names a tech: each player's named techs. When one has become active, that
// player's units with kills get the rows it opens (what they had stays when a tech goes inactive). A loaded game
// looks again at everything, and giving is idempotent.
static void VeterancyTechTick(char* world, std::int32_t) {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  if (!g_anyTechRows || game == nullptr || world != Field<const char*>(game, 0x13C)) {
    return;
  }
  const std::uint32_t now = Field<std::uint32_t>(world, 0x108);
  if (world != g_techWorld || now + kTimeJumpMs < g_nextTechLook || now > g_nextTechLook + kTimeJumpMs) {
    g_techSeen.clear();  // another game, or a loaded one
    g_techWorld = world;
    g_nextTechLook = 0;
  }
  if (now < g_nextTechLook) {
    return;
  }
  g_nextTechLook = now + kTechTickMs;
  ResolveDefaults();
  const char* status = Field<const char*>(world, 0x7C);
  const std::int32_t players = Field<std::int32_t>(world, 0x5C);
  if (status == nullptr) {
    return;
  }
  std::vector<bool> opened(static_cast<std::size_t>(players > 0 ? players : 0), false);
  bool any = false;
  for (std::int32_t player = 1; player < players; ++player) {
    for (const TechRef& tech : g_techs) {
      if (tech.id < 0) {
        continue;
      }
      const bool active = kTechActive(status, player, tech.id);
      const auto key = std::make_pair(player, tech.id);
      const auto seen = g_techSeen.find(key);
      if (active && (seen == g_techSeen.end() || !seen->second)) {
        opened[player] = true;
        any = true;
        if (g_log && g_logLines < kMaxLogLines) {
          ++g_logLines;
          uhc::Log(L"veterancyBonus: player %d has tech %hs (%d) active", player, tech.name.c_str(), tech.id);
        }
      }
      g_techSeen[key] = active;
    }
  }
  if (!any) {
    return;
  }
  const auto* table = Field<char* const*>(world, 0x0C);
  const std::int32_t count = Field<std::int32_t>(world, 0x10);
  for (std::int32_t i = 0; table != nullptr && i < count; ++i) {
    char* unit = table[i];
    const char* player = unit != nullptr ? Field<const char*>(unit, 0x44) : nullptr;
    if (player == nullptr) {
      continue;
    }
    const std::int32_t owner = Field<std::int32_t>(player, 0);
    if (owner <= 0 || owner >= players || !opened[owner]) {
      continue;
    }
    const std::vector<Row>* rows = RowsFor(unit);
    if (rows == nullptr || !AnyTech(*rows) || !EnabledFor(Field<const char*>(unit, 0x5C))) {
      continue;
    }
    const float kills = KillsOf(unit);
    if (kills < 1.0f) {
      continue;
    }
    const Synced synced = GiveReached(unit, *rows, kills, kills);
    if (synced.after > synced.before) {
      ShowRank(unit, synced.after);
    }
    if (synced.changed && g_log && g_logLines < kMaxLogLines) {
      ++g_logLines;
      uhc::Log(L"veterancyBonus: unit %d (%g kills) gets the rows of its player's tech: rank %d -> %d",
               Field<std::int32_t>(unit, 0x10), static_cast<double>(kills), synced.before, synced.after);
    }
  }
}

// The unit panel's row, for a unit with kills.
bool __stdcall UhcVeterancyRow(const char* panel, const char* unit) {
  const std::vector<Row>* rows = RowsFor(unit);
  if (rows == nullptr) {
    return false;
  }
  const float kills = KillsOf(unit);
  if (kills < 1.0f) {
    return false;
  }
  const std::int32_t rank = RankOf(*rows, GivenOf(unit, *rows, kills));
  std::wstring label = RankName(rank);
  if (g_styles.count(rank) != 0) {
    // The panel's text reads the markup of the string table: <color=r, g, b>...</color>.
    const std::uint32_t colour = RankColour(rank);
    wchar_t open[64];
    swprintf_s(open, L"<color=%.2f, %.2f, %.2f>", ((colour >> 16) & 0xFF) / 255.0, ((colour >> 8) & 0xFF) / 255.0,
               (colour & 0xFF) / 255.0);
    label = open + label + L"</color>";
  }
  wchar_t value[32];
  swprintf_s(value, L"%d kills", static_cast<int>(kills));
  return uhc::SetUnitPanelRow(panel, label.c_str(), value);
}

namespace {
bool g_unitInfoOn = false;  // the key applied: unitinfo.h answers
}  // namespace

namespace uhc {

Outcome ApplyVeterancyBonus(const Config& config) {
  const Config::Args* args = config.First("veterancyBonus");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  std::string file;
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else if (_stricmp(arg.c_str(), "notext") == 0) {
      g_text = false;
    } else if (arg.size() > 4 && _stricmp(arg.c_str() + arg.size() - 4, ".xml") == 0 && file.empty()) {
      file = arg;
    } else {
      Log(L"veterancyBonus: unknown option %hs (expected: [notext] [log] [file.xml]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll("veterancyBonus", {&sites::kSnareApply, &sites::kIsA, &sites::kTechActive, &sites::kTechByName,
                                     &sites::kCivById, &sites::kCivByName}) ||
      !LoadDataFile(file) ||
      !AddTransformObserver({&KillsBeforeTransform, &RestoreAfterTransform}) ||
      // Also with notext: the rank names and the panel row read the same string sites.
      !VerifyFloatingText("veterancyBonus") || !AddProtoTagHandler("VeterancyBonus", &ReadVeterancyBonus) ||
      !AddTechSubtype("VeterancyEnable", &ChangeEnable) || !AddTechSubtype("VeterancyBonus", &ChangeFactor) ||
      !OnDatabaseLoad(&ForgetOnDataLoad) || !AddKillObserver(&VeterancyKill) || !AddWorldTick(&VeterancyTechTick)) {
    return Outcome::kFailed;
  }
  std::fill(std::begin(g_rankModels), std::end(g_rankModels), -2);
  g_marks = VerifyAll("veterancyBonus marks", {&sites::kUnitById}) && VerifyUnitModels("veterancyBonus marks") &&
            AddWorldTick(&Tick);
  if (!AddUnitPanelRow(&UhcVeterancyRow)) {
    Log(L"veterancyBonus: no rank row in the unit panel");
  }
  Log(L"veterancyBonus: the proto tag VeterancyBonus is on (tech= rows too), and the Data subtypes VeterancyEnable and "
      L"VeterancyBonus%ls%ls",
      g_marks ? L"; rank marks on" : L"; no rank marks", g_text ? L"" : L"; no rank text (notext)");
  if (g_defaults.empty() && g_styles.empty()) {
    Log(L"veterancyBonus: no default rows and no rank names (%ls)", g_file.c_str());
  } else {
    const auto civBlocks = std::count_if(g_defaults.begin(), g_defaults.end(), [](const Default& d) { return !d.civ.empty(); });
    Log(L"veterancyBonus: %u unit types with default rows (%u of them in Civilization blocks) and %u rank names from %ls",
        static_cast<unsigned>(g_defaults.size()), static_cast<unsigned>(civBlocks), static_cast<unsigned>(g_styles.size()),
        g_file.c_str());
  }
  g_unitInfoOn = true;
  return Outcome::kApplied;
}

}  // namespace uhc

namespace uhc::unitinfo {

bool Veterancy(const char* unit, std::wstring* out) {
  if (!g_unitInfoOn || unit == nullptr || Field<const char*>(unit, 0x5C) == nullptr) {
    return false;
  }
  const float kills = KillsOf(unit);
  const std::int32_t rank = RankOfUnit(unit);
  if (rank <= 0 && kills <= 0.0f) {
    return false;
  }
  wchar_t text[32];
  swprintf_s(text, L" (%d)", static_cast<int>(kills));
  *out = (rank > 0 ? RankName(rank) : std::wstring(L"-")) + text;
  return true;
}

}  // namespace uhc::unitinfo
```

## killSpawn

Contract: [killSpawn](../porting-to-another-dll.md#killspawn).

Besides the core helpers, it needs: [`civtags.h`](helpers.md#civ-tags), [`killobservers.h`](helpers.md#kill-observers), [`techsubtypes.h`](helpers.md#tech-subtypes), [`unittypes.h`](helpers.md#extra-abstract-unit-types), [`worldtick.h`](helpers.md#world-tick).

Sites: `CivById` `0x405C2E` (24 B), `SyncRandom` `0x407CE7` (64 B), `IsA` `0x44D7FA` (105 B), `PlayerProtoEntry` `0x45311B` (8 B), `CivOfPlayer` `0x4539D3` (16 B), `UnitCreate` `0x498ACC` (9 B), `KillSpawnPlace` `0x50703D` (12 B), `ProtoByName` `0x5A2346` (32 B), `EffectValueApply` `0x7F892A` (16 B).

### src/features/killspawn.cpp

```cpp
// killSpawn [log]: a civ whose players turn the enemies they kill into animals. In civs.xml, per <civ>:
//
//   <killSpawn>LivestockCamel 80, ypGoat 20</killSpawn>    protos and weights (a weight left out is 1)
//   <killSpawnChance>100</killSpawnChance>                 optional: the % of kills that give an animal (default 100)
//   <killSpawnVictims>Military, Hero</killSpawnVictims>    optional: the victim must be of one of these types or protos
//   <killSpawnKillers>Military, Ship</killSpawnKillers>    optional: the killer must be of one of these (default: any
//                                                          killer but a Building, so no tower or Town Center farms herds)
//
// A unit of such a player that lands the killing blow on an enemy unit (TakeDamage's kill path, killobservers.h, shared
// with veterancyBonus) may get an animal of the list, owned by its player, where the victim stood. Gaia, the killer's
// own and allied units, buildings, ships and herdables (no chains) never give one; with no room for the animal within
// 4 m (water, a cliff, a building, the animals of the kills before) it gives none. The chance and the pick are rolls of
// the game's synced RNG 0x407CE7 (stream 2, as the stock dodge), drawn at the blow, so every machine draws the same and
// nothing needs saving.
//
// The kill path runs inside TakeDamage, which the attack applier may call for each unit of an area attack: the unit is
// not created there. The kill queues it, and the world tick (worldtick.h), after the stock world update, places it the
// way the stock death replacement 0x506F61 does from the kill handler: the placement test (world vtable +14h,
// FUN_0050703D) at the victim's position and axes, then the creation 0x498ACC(world, proto, player, pos, forward, 0, -1,
// 0, -1). An animal waits at most kMaxUpdates updates for its victim's kill handler, so a save rarely holds one, and it
// is not saved.
//
// A tech effect type="Data" subtype="KillSpawnChance" on the killer's proto changes the chance for that player's copy,
// from the civ's: Assign sets it, Absolute adds to it, Percent multiplies it (0 turns it off, 100 makes every kill count).
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdlib>
#include <cwchar>
#include <string>
#include <unordered_map>
#include <vector>

#include "../civtags.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../killobservers.h"
#include "../log.h"
#include "../patch.h"
#include "../techsubtypes.h"
#include "../unittypes.h"
#include "../worldtick.h"

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +140h database
constexpr std::int32_t kMaxTotalWeight = 1000;      // the RNG gives 0..32767: a larger total skews the pick
constexpr int kMaxLogLines = 2000;
constexpr std::uint32_t kPlaceSlot = 0x14;  // the world's placement test PLACE, FUN_0050703D
// PLACE's seventh argument is a set of flags. The stock death replacement passes 2; 4 also takes bit 1 out of the
// obstruction mask of its query (0x5074BD → 0x508A45), the bit the living units around fill: without it a melee
// refused one animal in four. Terrain (water, cliffs) and buildings are still tested.
constexpr std::int32_t kPlaceFlags = 2 | 4;
constexpr std::int32_t kMaxUpdates = 10;  // world updates an animal waits for its victim's kill handler
// Where PLACE is asked, in turn, on the ground plane (x, z) from the victim's position: the spot, then 8 points at 2 m,
// then 8 at 4 m. The order is fixed, so every machine picks the same one.
constexpr int kSpots = 17;
constexpr float kSpotOffsets[kSpots][2] = {
    {0.0f, 0.0f},   {2.0f, 0.0f},   {0.0f, 2.0f},   {-2.0f, 0.0f},  {0.0f, -2.0f},  {1.41f, 1.41f},
    {-1.41f, 1.41f}, {-1.41f, -1.41f}, {1.41f, -1.41f}, {4.0f, 0.0f},   {0.0f, 4.0f},   {-4.0f, 0.0f},
    {0.0f, -4.0f},  {2.83f, 2.83f},  {-2.83f, 2.83f}, {-2.83f, -2.83f}, {2.83f, -2.83f}};
constexpr float kSpotReach = 4.0f;

using CivByIdFn = const char*(__thiscall*)(const char* database, std::int32_t id);
using ProtoByNameFn = std::int32_t(__thiscall*)(const char* database, const char* name);
using NameBucketFn = std::int32_t(__thiscall*)(const char* table, const char* name);
using NameFindFn = bool(__thiscall*)(const char* table, const char* name, std::int32_t bucket, std::int32_t* id);
using ProtoIsTypeFn = bool(__thiscall*)(const char* proto, std::int32_t typeId);
using PlayerProtoFn = char*(__thiscall*)(const char* player, std::int32_t protoId);
using SyncRandomFn = std::int32_t(__thiscall*)(void* rng, std::int32_t stream, std::int32_t max);
using EffectValueFn = void(__cdecl*)(std::uint8_t relativity, float* target, float base, float amount, bool unapply);
using PlaceFn = bool(__thiscall*)(char* world, std::int32_t proto, std::int32_t player, const float* position,
                                  const float* forward, const float* right, std::int32_t a, std::int32_t b,
                                  std::int32_t c, std::int32_t d, std::int32_t e, std::int32_t f);
using CreateFn = char*(__thiscall*)(char* world, std::int32_t proto, std::int32_t player, const float* position,
                                    const float* forward, std::int32_t a, std::int32_t b, std::int32_t c, std::int32_t d);

const auto kCivById = reinterpret_cast<CivByIdFn>(0x00405C2E);
const auto kProtoByName = reinterpret_cast<ProtoByNameFn>(0x005A2346);
const auto kNameBucket = reinterpret_cast<NameBucketFn>(0x0058E685);
const auto kNameFind = reinterpret_cast<NameFindFn>(0x0040295B);
const auto kProtoIsType = reinterpret_cast<ProtoIsTypeFn>(0x0044D7FA);
const auto kPlayerProto = reinterpret_cast<PlayerProtoFn>(0x0045311B);
const auto kSyncRandom = reinterpret_cast<SyncRandomFn>(0x00407CE7);
void* const kSyncRng = reinterpret_cast<void*>(0x00C66588);
const auto kEffectValue = reinterpret_cast<EffectValueFn>(0x007F892A);
const auto kCreate = reinterpret_cast<CreateFn>(0x00498ACC);

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

const char* GameField(std::uint32_t offset) {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  return game == nullptr ? nullptr : Field<const char*>(game, offset);
}

const char* ProtoName(const char* proto) {
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name == nullptr ? "?" : name;
}

const char* CivName(const char* civ) {
  const char* name = civ == nullptr ? nullptr : Field<const char*>(civ, 0x04);
  return name == nullptr ? "?" : name;
}

// A player's civ ID (0x4539D3): [[player+20h]] when [player+24h] > 0, else -1.
std::int32_t CivIdOf(const char* player) {
  return Field<std::int32_t>(player, 0x24) > 0 ? *Field<const std::int32_t*>(player, 0x20) : -1;
}

std::string Narrow(const wchar_t* text) {
  std::string out;
  for (; text != nullptr && *text != L'\0'; ++text) {
    out += *text < 0x80 ? static_cast<char>(*text) : '?';
  }
  return out;
}

std::string Trim(const std::string& text) {
  const auto first = text.find_first_not_of(" \t\r\n");
  if (first == std::string::npos) {
    return {};
  }
  return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

std::vector<std::string> SplitCommas(const std::string& text) {
  std::vector<std::string> parts;
  std::size_t start = 0;
  while (start <= text.size()) {
    const std::size_t comma = text.find(',', start);
    const std::string part = Trim(text.substr(start, comma == std::string::npos ? std::string::npos : comma - start));
    if (!part.empty()) {
      parts.push_back(part);
    }
    if (comma == std::string::npos) {
      break;
    }
    start = comma + 1;
  }
  return parts;
}

struct Animal {
  std::string name;
  std::int32_t weight;
  std::int32_t proto = -1;
};

struct CivSpawn {
  const char* civ = nullptr;  // the civ object the tags were read for; a new parse makes new ones
  std::vector<Animal> animals;  // as read
  float chance = 100.0f;
  std::vector<std::string> victimNames;
  bool hasVictims = false;
  std::vector<std::string> killerNames;
  bool hasKillers = false;
  // Resolved against the database whose proto array is `table`:
  const char* table = nullptr;
  std::vector<Animal> pick;  // the valid ones
  std::int32_t total = 0;
  std::vector<std::int32_t> victimTypes;
  std::vector<std::int32_t> killerTypes;
};

std::vector<CivSpawn> g_civs;  // by civ ID

// The exclusions, by name, once per database.
const char* g_typesTable = nullptr;
std::int32_t g_building = -1;
std::int32_t g_ship = -1;
std::int32_t g_herdable = -1;

// KillSpawnChance effects on a player's copy of a proto, in the order they came: the chance is the civ's, then each
// effect in turn through the stock value function, so a relative effect acts on that player's civ chance.
struct TechEffect {
  std::uint8_t relativity;
  float amount;
  bool unapply;
};
struct TechSlot {
  std::int32_t id = -1;  // the copy's proto ID, so a reused pointer is not taken for another proto
  std::vector<TechEffect> effects;
};
std::unordered_map<const char*, TechSlot> g_tech;

struct Pending {
  std::int32_t player;
  std::int32_t proto;
  std::int32_t victim;
  float position[3];
  float forward[3];
  float right[3];
  std::int32_t updates;  // world updates waited
  const char* world;      // the world and its game time [world+108h] at the kill: a new or loaded game drops it
  std::uint32_t time;
};
std::vector<Pending> g_pending;  // filled by the kills, emptied by the ticks after them

bool g_log = false;
int g_logLines = 0;
std::uint32_t g_spawned = 0;
std::uint32_t g_noRoom = 0;

void LogLine(const wchar_t* format, ...) {
  if (!g_log || g_logLines >= kMaxLogLines) {
    return;
  }
  ++g_logLines;
  wchar_t text[512];
  va_list args;
  va_start(args, format);
  _vsnwprintf_s(text, _TRUNCATE, format, args);
  va_end(args);
  uhc::Log(L"%ls", text);
}

CivSpawn& CivSlot(std::int32_t civId, const char* civ) {
  if (civId >= static_cast<std::int32_t>(g_civs.size())) {
    g_civs.resize(civId + 1);
  }
  CivSpawn& slot = g_civs[civId];
  if (slot.civ != civ) {
    slot = CivSpawn{};
    slot.civ = civ;
  }
  return slot;
}

void ReadKillSpawn(const char* civ, std::int32_t civId, const wchar_t* text) {
  if (civId < 0) {
    return;
  }
  CivSpawn& slot = CivSlot(civId, civ);
  slot.animals.clear();
  slot.table = nullptr;
  for (const std::string& part : SplitCommas(Narrow(text))) {
    const std::size_t space = part.find_last_of(" \t");
    std::string name = part;
    std::int32_t weight = 1;
    if (space != std::string::npos) {
      const std::string number = Trim(part.substr(space + 1));
      char* end = nullptr;
      const long value = std::strtol(number.c_str(), &end, 10);
      if (!number.empty() && end != nullptr && *end == '\0') {
        name = Trim(part.substr(0, space));
        weight = static_cast<std::int32_t>(value);
      }
    }
    if (weight <= 0) {
      uhc::Log(L"killSpawn: civ %d (%hs): %hs has weight %d; ignored", civId, CivName(civ), name.c_str(), weight);
      continue;
    }
    slot.animals.push_back({name, weight});
  }
  uhc::Log(L"killSpawn: civ %d (%hs): %u animal(s) in <killSpawn>", civId, CivName(civ),
           static_cast<unsigned>(slot.animals.size()));
}

void ReadKillSpawnChance(const char* civ, std::int32_t civId, const wchar_t* text) {
  if (civId < 0) {
    return;
  }
  CivSpawn& slot = CivSlot(civId, civ);
  const std::string number = Trim(Narrow(text));
  char* end = nullptr;
  const double value = std::strtod(number.c_str(), &end);
  if (number.empty() || end == nullptr || *end != '\0' || !(value >= 0.0 && value <= 100.0)) {
    uhc::Log(L"killSpawn: civ %d (%hs): <killSpawnChance> \"%hs\" is not a number from 0 to 100; 100 is kept", civId,
             CivName(civ), number.c_str());
    slot.chance = 100.0f;
    return;
  }
  slot.chance = static_cast<float>(value);
}

void ReadKillSpawnVictims(const char* civ, std::int32_t civId, const wchar_t* text) {
  if (civId < 0) {
    return;
  }
  CivSpawn& slot = CivSlot(civId, civ);
  slot.victimNames = SplitCommas(Narrow(text));
  slot.hasVictims = true;
  slot.table = nullptr;
}

void ReadKillSpawnKillers(const char* civ, std::int32_t civId, const wchar_t* text) {
  if (civId < 0) {
    return;
  }
  CivSpawn& slot = CivSlot(civId, civ);
  slot.killerNames = SplitCommas(Narrow(text));
  slot.hasKillers = true;
  slot.table = nullptr;
}

std::int32_t TypeByName(const char* database, const char* name) {
  const char* table = database + 0x190;
  std::int32_t id = -1;
  return kNameFind(table, name, kNameBucket(table, name), &id) ? id : -1;
}

void ResolveExclusions(const char* database) {
  const char* table = Field<const char*>(database, 0x54);
  if (g_typesTable == table) {
    return;
  }
  g_typesTable = table;
  g_building = TypeByName(database, "Building");
  g_ship = TypeByName(database, "Ship");
  g_herdable = TypeByName(database, "Herdable");
  uhc::Log(L"killSpawn: no animal from a Building (%d), a Ship (%d) or a Herdable (%d)", g_building, g_ship, g_herdable);
}

// The civ's list for this player, resolved against the current database; null when it has none.
const CivSpawn* SpawnFor(const char* database, const char* player) {
  const std::int32_t civId = CivIdOf(player);
  if (civId < 0 || civId >= static_cast<std::int32_t>(g_civs.size())) {
    return nullptr;
  }
  CivSpawn& slot = g_civs[civId];
  if (slot.animals.empty() || kCivById(database, civId) != slot.civ) {
    return nullptr;
  }
  const char* table = Field<const char*>(database, 0x54);
  if (slot.table != table) {
    slot.table = table;
    slot.pick.clear();
    slot.total = 0;
    for (const Animal& animal : slot.animals) {
      const std::int32_t proto = kProtoByName(database, animal.name.c_str());
      if (proto < 0) {
        uhc::Log(L"killSpawn: civ %d (%hs): <killSpawn> names no proto unit (%hs); ignored", civId, CivName(slot.civ),
                 animal.name.c_str());
        continue;
      }
      if (slot.total + animal.weight > kMaxTotalWeight) {
        uhc::Log(L"killSpawn: civ %d (%hs): the weights add up to more than %d; %hs and the rest are ignored", civId,
                 CivName(slot.civ), kMaxTotalWeight, animal.name.c_str());
        break;
      }
      Animal resolved = animal;
      resolved.proto = proto;
      slot.pick.push_back(resolved);
      slot.total += animal.weight;
    }
    slot.victimTypes.clear();
    for (const std::string& name : slot.victimNames) {
      const std::int32_t type = TypeByName(database, name.c_str());
      if (type < 0) {
        uhc::Log(L"killSpawn: civ %d (%hs): <killSpawnVictims> names no unit type or proto (%hs); ignored", civId,
                 CivName(slot.civ), name.c_str());
        continue;
      }
      slot.victimTypes.push_back(type);
    }
    slot.killerTypes.clear();
    for (const std::string& name : slot.killerNames) {
      const std::int32_t type = TypeByName(database, name.c_str());
      if (type < 0) {
        uhc::Log(L"killSpawn: civ %d (%hs): <killSpawnKillers> names no unit type or proto (%hs); ignored", civId,
                 CivName(slot.civ), name.c_str());
        continue;
      }
      slot.killerTypes.push_back(type);
    }
    if (slot.pick.empty()) {
      uhc::Log(L"killSpawn: civ %d (%hs): no valid animal in <killSpawn>; its players spawn nothing", civId,
               CivName(slot.civ));
    } else if (slot.hasVictims && slot.victimTypes.empty()) {
      uhc::Log(L"killSpawn: civ %d (%hs): no valid type in <killSpawnVictims>; its players spawn nothing", civId,
               CivName(slot.civ));
    } else if (slot.hasKillers && slot.killerTypes.empty()) {
      uhc::Log(L"killSpawn: civ %d (%hs): no valid type in <killSpawnKillers>; its players spawn nothing", civId,
               CivName(slot.civ));
    } else {
      uhc::Log(L"killSpawn: civ %d (%hs): %u animal(s), total weight %d, chance %g %%, %u victim type(s)%ls, "
               L"%u killer type(s)%ls",
               civId, CivName(slot.civ), static_cast<unsigned>(slot.pick.size()), slot.total,
               static_cast<double>(slot.chance), static_cast<unsigned>(slot.victimTypes.size()),
               slot.hasVictims ? L"" : L" (any)", static_cast<unsigned>(slot.killerTypes.size()),
               slot.hasKillers ? L"" : L" (any but a Building)");
    }
  }
  if (slot.pick.empty() || (slot.hasVictims && slot.victimTypes.empty()) ||
      (slot.hasKillers && slot.killerTypes.empty())) {
    return nullptr;
  }
  return &slot;
}

float ChanceFor(const CivSpawn& spawn, const char* copy) {
  float chance = spawn.chance;
  if (copy != nullptr && !g_tech.empty()) {
    const auto found = g_tech.find(copy);
    if (found != g_tech.end() && found->second.id == Field<std::int32_t>(copy, 8)) {
      for (const TechEffect& effect : found->second.effects) {
        kEffectValue(effect.relativity, &chance, spawn.chance, effect.amount, effect.unapply);
      }
    }
  }
  return chance < 0.0f ? 0.0f : (chance > 100.0f ? 100.0f : chance);
}

void ChangeChance(char* proto, const char*, float amount, std::uint8_t relativity, bool unapply) {
  TechSlot& slot = g_tech[proto];
  const std::int32_t id = Field<std::int32_t>(proto, 8);
  if (slot.id != id) {
    slot = TechSlot{};
    slot.id = id;
  }
  slot.effects.push_back({relativity, amount, unapply});
  LogLine(L"killSpawn: proto %d (%hs), tech subtype KillSpawnChance, relativity %u, amount %g%ls", id, ProtoName(proto),
          relativity, static_cast<double>(amount), unapply ? L" (removed)" : L"");
}

void ForgetOnDataLoad(char*) {
  g_tech.clear();
  g_pending.clear();
  g_typesTable = nullptr;
}

bool IsType(const char* proto, std::int32_t type) { return type >= 0 && kProtoIsType(proto, type); }

void OnKill(char* attacker, char* attackerPlayer, std::int32_t attackerProto, char* victim) {
  if (attackerPlayer == nullptr || g_civs.empty()) {
    return;
  }
  const char* database = GameField(0x140);
  if (database == nullptr) {
    return;
  }
  const CivSpawn* spawn = SpawnFor(database, attackerPlayer);
  if (spawn == nullptr) {
    return;
  }
  const char* victimPlayer = Field<const char*>(victim, 0x44);
  const char* victimProto = Field<const char*>(victim, 0x5C);
  if (victimPlayer == nullptr || victimProto == nullptr) {
    return;
  }
  const std::int32_t owner = Field<std::int32_t>(victimPlayer, 0);
  if (owner == 0 || owner == Field<std::int32_t>(attackerPlayer, 0) ||
      Field<std::int32_t>(victimPlayer, 0x10) == Field<std::int32_t>(attackerPlayer, 0x10)) {
    return;  // Gaia (hunted game too), its own units or an ally's
  }
  ResolveExclusions(database);
  if (IsType(victimProto, g_building) || IsType(victimProto, g_ship) || IsType(victimProto, g_herdable)) {
    return;
  }
  if (spawn->hasVictims) {
    bool match = false;
    for (const std::int32_t type : spawn->victimTypes) {
      if (kProtoIsType(victimProto, type)) {
        match = true;
        break;
      }
    }
    if (!match) {
      return;
    }
  }
  // The killer's proto, the player's copy: the attacker's, or for a shot whose shooter has died since, TakeDamage's
  // attacker proto ID through 0x45311B.
  const char* copy = attacker != nullptr ? Field<const char*>(attacker, 0x5C)
                                         : (attackerProto >= 0 ? kPlayerProto(attackerPlayer, attackerProto) : nullptr);
  if (spawn->hasKillers) {
    bool match = false;
    for (const std::int32_t type : spawn->killerTypes) {
      if (copy != nullptr && kProtoIsType(copy, type)) {
        match = true;
        break;
      }
    }
    if (!match) {
      LogLine(L"killSpawn: unit %d (%hs) killed unit %d (%hs): not one of <killSpawnKillers>: nothing",
              attacker != nullptr ? Field<std::int32_t>(attacker, 0x10) : -1, ProtoName(copy),
              Field<std::int32_t>(victim, 0x10), ProtoName(victimProto));
      return;
    }
  } else if (copy != nullptr && IsType(copy, g_building)) {
    LogLine(L"killSpawn: unit %d (%hs) killed unit %d (%hs): a Building, without <killSpawnKillers>: nothing",
            attacker != nullptr ? Field<std::int32_t>(attacker, 0x10) : -1, ProtoName(copy),
            Field<std::int32_t>(victim, 0x10), ProtoName(victimProto));
    return;  // a Town Center or a tower would farm herds
  }
  const std::int32_t percent = static_cast<std::int32_t>(std::lround(ChanceFor(*spawn, copy)));
  const std::int32_t killer = attacker != nullptr ? Field<std::int32_t>(attacker, 0x10) : -1;
  const std::int32_t victimId = Field<std::int32_t>(victim, 0x10);
  std::int32_t roll = -1;
  if (percent <= 0) {
    return;
  }
  if (percent < 100) {
    roll = kSyncRandom(kSyncRng, 2, 99);
    if (roll >= percent) {
      LogLine(L"killSpawn: unit %d (%hs) killed unit %d (%hs): chance %d %%, roll %d: nothing", killer,
              ProtoName(copy), victimId, ProtoName(victimProto), percent, roll);
      return;
    }
  }
  const Animal* animal = &spawn->pick.front();
  std::int32_t pickRoll = -1;
  if (spawn->pick.size() > 1) {
    pickRoll = kSyncRandom(kSyncRng, 2, spawn->total - 1);
    std::int32_t left = pickRoll;
    for (const Animal& candidate : spawn->pick) {
      animal = &candidate;
      if (left < candidate.weight) {
        break;
      }
      left -= candidate.weight;
    }
  }
  Pending pending{Field<std::int32_t>(attackerPlayer, 0), animal->proto, victimId, {}, {}, {}, 0, nullptr, 0};
  for (int i = 0; i < 3; ++i) {
    pending.position[i] = Field<float>(victim, 0x14 + 4 * i);
    pending.forward[i] = Field<float>(victim, 0x20 + 4 * i);
    pending.right[i] = Field<float>(victim, 0x38 + 4 * i);
  }
  pending.world = GameField(0x13C);
  pending.time = pending.world == nullptr ? 0 : Field<std::uint32_t>(pending.world, 0x108);
  g_pending.push_back(pending);
  LogLine(L"killSpawn: unit %d (%hs) of player %d killed unit %d (%hs): chance %d %%, roll %d, pick %d of %d: %hs",
          killer, ProtoName(copy), pending.player, victimId, ProtoName(victimProto), percent, roll, pickRoll,
          spawn->total, animal->name.c_str());
}

// The victim, while the world still has it and its kill handler has not run (state bit 11 clear): its obstruction
// is still there.
bool VictimStands(const char* world, std::int32_t id) {
  if (id < 0 || (id & 0x3FFFF) >= Field<std::int32_t>(world, 0x10)) {
    return false;
  }
  const char* unit = Field<const char* const*>(world, 0x0C)[id & 0x3FFFF];
  if (unit == nullptr || Field<std::int32_t>(unit, 0x10) != id) {
    return false;
  }
  const auto* bits = Field<const std::uint8_t*>(unit, 4);
  return bits == nullptr || Field<std::uint32_t>(unit, 8) <= 11 || (bits[1] & 0x08) == 0;
}

void Tick(char* world, std::int32_t) {
  if (g_pending.empty()) {
    return;
  }
  const auto place = (*reinterpret_cast<PlaceFn const* const*>(world))[kPlaceSlot / 4];
  std::size_t kept = 0;
  for (std::size_t i = 0; i < g_pending.size(); ++i) {
    Pending pending = g_pending[i];
    if (pending.world != world || Field<std::uint32_t>(world, 0x108) < pending.time) {
      continue;
    }
    ++pending.updates;
    if (VictimStands(world, pending.victim) && pending.updates < kMaxUpdates) {
      g_pending[kept++] = pending;  // its kill handler has not run: its obstruction is still there
      continue;
    }
    // The spot, then rings around it: where many die together, the animals of the first kills fill it.
    float at[3] = {pending.position[0], pending.position[1], pending.position[2]};
    bool found = false;
    for (int k = 0; k < kSpots && !found; ++k) {
      at[0] = pending.position[0] + kSpotOffsets[k][0];
      at[2] = pending.position[2] + kSpotOffsets[k][1];
      found = place(world, pending.proto, pending.player, at, pending.forward, pending.right, 0, kPlaceFlags, 0, 0, 0,
                    0);
    }
    if (!found) {
      ++g_noRoom;
      LogLine(L"killSpawn: no room for proto %d within %g m of (%.1f, %.1f), where unit %d died", pending.proto,
              static_cast<double>(kSpotReach), static_cast<double>(pending.position[0]),
              static_cast<double>(pending.position[2]), pending.victim);
      continue;
    }
    char* unit = kCreate(world, pending.proto, pending.player, at, pending.forward, 0, -1, 0, -1);
    if (unit == nullptr) {
      LogLine(L"killSpawn: proto %d for player %d not created", pending.proto, pending.player);
      continue;
    }
    ++g_spawned;
    LogLine(L"killSpawn: unit %d (%hs) for player %d at (%.1f, %.1f), %.1f m from where unit %d died, update %d (%u so far)",
            Field<std::int32_t>(unit, 0x10), ProtoName(Field<const char*>(unit, 0x5C)), pending.player,
            static_cast<double>(at[0]), static_cast<double>(at[2]),
            std::sqrt(static_cast<double>((at[0] - pending.position[0]) * (at[0] - pending.position[0]) +
                                          (at[2] - pending.position[2]) * (at[2] - pending.position[2]))),
            pending.victim, pending.updates, g_spawned);
  }
  g_pending.resize(kept);
}

}  // namespace

namespace uhc {

Outcome ApplyKillSpawn(const Config& config) {
  const Config::Args* args = config.First("killSpawn");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else {
      Log(L"killSpawn: unknown option %hs; feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll("killSpawn", {&sites::kCivById, &sites::kCivOfPlayer, &sites::kProtoByName, &sites::kIsA,
                               &sites::kPlayerProtoEntry, &sites::kSyncRandom, &sites::kEffectValueApply,
                               &sites::kUnitCreate, &sites::kKillSpawnPlace}) ||
      !AddCivTagHandler("killSpawn", &ReadKillSpawn) || !AddCivTagHandler("killSpawnChance", &ReadKillSpawnChance) ||
      !AddCivTagHandler("killSpawnVictims", &ReadKillSpawnVictims) ||
      !AddCivTagHandler("killSpawnKillers", &ReadKillSpawnKillers) ||
      !AddTechSubtype("KillSpawnChance", &ChangeChance) || !OnDatabaseLoad(&ForgetOnDataLoad) ||
      !AddWorldTick(&Tick) || !AddKillObserver(&OnKill)) {
    return Outcome::kFailed;
  }
  Log(L"killSpawn: the civ tags killSpawn, killSpawnChance, killSpawnVictims and killSpawnKillers and the Data subtype "
      L"KillSpawnChance "
      L"are on%ls (multiplayer unverified)",
      g_log ? L", every kill and animal logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

## partisans

Contract: [partisans](../porting-to-another-dll.md#partisans).

Besides the core helpers, it needs: [`civtags.h`](helpers.md#civ-tags), [`prototags.h`](helpers.md#proto-tags), [`savedmarkers.h`](helpers.md#state-kept-for-a-saved-game), [`techsubtypes.h`](helpers.md#tech-subtypes), [`unittypes.h`](helpers.md#extra-abstract-unit-types).

Sites: `ArrayResize` `0x401113` (24 B), `IdListAppend` `0x401F74` (18 B), `CivById` `0x405C2E` (24 B), `UnitById` `0x44CC6D` (58 B), `IsA` `0x44D7FA` (105 B), `IsBuilt` `0x44DDB4` (31 B), `PlayerProtoEntry` `0x45311B` (8 B), `UnitCreate` `0x498ACC` (9 B), `UnitsNearPoint` `0x4A1C55` (248 B), `PartisanCivFlag` `0x4B4EBD` (15 B), `PartisanCivTest` `0x4B532F` (19 B), `KillSpawnPlace` `0x50703D` (12 B), `CivIdByName` `0x58E71F` (16 B), `ProtoByName` `0x5A2346` (32 B), `PartisanColdBlock` `0x6A3F04` (55 B), `GatherPointUnit` `0x7AE4B2` (56 B), `EffectValueApply` `0x7F892A` (16 B), `PartisanSpawn` `0x9C07D6` (26 B), `GatherPointOrder` `0x9C9147` (35 B).

### src/features/partisans.cpp

```cpp
// partisans [log]: the guerrilla (the stock Partisans tags) per civ, changed by techs, and spawned by nearby buildings.
//
// Stock (docs/engine-symbols.md, "Partisans"): a civ with <Partisans>1</Partisans> (an on/off flag) gets, when one of its
// finished units dies, PartisanCount units of PartisanType inside its footprint. A proto has one type and one count:
// a second <PartisanType> replaces the first. The kill handler 0x4B4F70 decides it at 0x4B532F (the civ test, then the
// count, its first flag and the build in the cold block 0x6A3F04) and calls the spawn 0x9C07D6, which reads the type
// and the count from the dying unit's proto, its player's copy (+160h, +164h). This key replaces that test (one hook,
// partisans_hooks.asm) and adds, in protoy.xml:
//
//   <CivPartisan civ="Spanish" count="3">Rodelero</CivPartisan>   one per civ: that civ's guerrilla on this proto, on
//                                                                 even without <Partisans>; count left out: the
//                                                                 proto's PartisanCount
//
// in civs.xml, in a <civ>:
//
//   <PartisanNearby cooldown="60">30</PartisanNearby>             the nearby mode for that civ, radius 30 m; with
//                                                                 cooldown: a building that gave waits 60 s of game
//                                                                 time before it gives again
//
// and three Data subtypes on a ProtoUnit target, for the player who gets the tech:
//
//   <Effect type="Data" subtype="PartisanType" amount="0" relativity="Assign" unittype="Rodelero">
//   <Effect type="Data" subtype="PartisanCount" amount="2" relativity="Assign">   (Absolute adds, Percent multiplies)
//   <Effect type="Data" subtype="PartisanCooldown" amount="0.5" relativity="Percent">   (the same; seconds)
//
// The type and the count of a unit: the civ's line if it has one, else the copy's PartisanType and PartisanCount; then
// each effect on that copy, in the order they came (a removed PartisanType goes back to the value before it). The stock
// conditions stay: the owner's civ has <Partisans> (or a line), the count is above 0, the kill is not a trigger's (its
// first flag), the unit is built. With the stock type and count the stock spawn runs as it is; with others, the copy's
// two fields hold them for the call and get their values back after it.
//
// Nearby: when a finished Building (not an AbstractWall) of a player whose civ has <PartisanNearby> dies, with the
// same stock conditions (flag, build), every living, finished Building of that player within the radius that has a
// guerrilla of its own (not a wall) spawns its own type and count beside itself, closest first, placed with the
// placement test PLACE; then that building's new units get the order a freshly trained unit gets, the Train action's
// gather point order 0x9C9147 (to the building's gather point; none: they stay). The dying building never gives its
// own in this mode: with no such building in range, nothing comes out. <PartisanFromNearby>, the per-building radius
// of 0.7.0, is no longer read: it logs that once per proto.
//
// The cooldown, the attribute cooldown="S" of <PartisanNearby> (0 to 3600 s; 0 or absent: no limit; a bad value is
// logged and ignored, the radius still holds): a building in range that gave at least one unit gives nothing for the
// next S seconds of game time ([world+108h], in ms, compared as an unsigned difference so a wraparound does not
// matter), and asking it does not restart its wait. Each building has its own. A building's S is the civ's, then each
// PartisanCooldown effect on its player's copy of its proto, in the order they came, clamped to 0..3600; it is asked
// at each death, against the time the building last gave, so a tech that shortens it frees a building already
// waiting. The civ tag <PartisanCooldown> of v3 (never released) is no longer read: the log says so, once per civ.
//
// Saved games: the time a building last gave is a saved marker on it (savedmarkers.h, stat 6Dh, word 0 'PCDN', word
// 1 the game time), so a save keeps the wait and nothing stays in the DLL between games; a building that transforms
// loses it (ready again). Everything else comes from the data, the effects run again when a game loads, and the
// spawn picks no random number of its own (the stock spawn draws the game's synced random as before).
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdlib>
#include <cwchar>
#include <string>
#include <unordered_map>
#include <vector>

#include "../civtags.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../prototags.h"
#include "../savedmarkers.h"
#include "../techsubtypes.h"
#include "../unittypes.h"

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +140h database
constexpr std::uint32_t kCivTestSite = 0x004B532F;
constexpr std::size_t kCivTestLength = 16;
constexpr std::uint32_t kProtoTable = 0x54;       // in the database: the proto array (new for each data load)
constexpr std::uint32_t kTypeNames = 0x190;       // in the database: the unit type name table
constexpr std::uint32_t kFirstAbstract = 0x19B0;  // in the database: the first abstract type's ID
constexpr std::uint32_t kPartisanType = 0x160;    // in a proto
constexpr std::uint32_t kPartisanCount = 0x164;
constexpr std::uint32_t kAliveSlot = 0xA4;     // unit vtable: bool thiscall(unit)
constexpr std::uint32_t kDistanceSlot = 0xB8;  // unit vtable: float thiscall(unit, const float* point)
constexpr std::uint32_t kPlaceSlot = 0x14;     // world vtable: PLACE, FUN_0050703D
constexpr std::uint32_t kBuildingData = 0x68;  // unit: its building data (the gather points, 0x7AE43E / 0x7AE4B2)
constexpr std::int32_t kPlaceFlags = 2 | 4;    // as killSpawn: terrain and buildings tested, living units not
constexpr std::int32_t kMaxCount = 100;
constexpr float kMaxRadius = 200.0f;
constexpr double kMaxCooldown = 3600.0;              // seconds
constexpr std::int32_t kStatCooldown = 0x6D;         // savedmarkers.h: no other key uses it
constexpr std::uint32_t kCooldownWord = 0x5043444E;  // 'PCDN', word 0; word 1: the game time it last gave
constexpr std::uint32_t kGameTime = 0x108;           // world: the game time in ms
constexpr int kMaxLogLines = 2000;
// Where PLACE is asked around a building, on the ground plane: rings at its size plus these metres, 12 points each,
// in a fixed order so every machine picks the same one.
constexpr float kRingGaps[] = {1.0f, 2.5f, 4.0f, 6.0f};
constexpr int kRingPoints = 12;

struct IdList {  // the engine's dynamic array FUN_004A1C55 fills (resize 0x401113, append 0x401F74)
  std::int32_t* data;
  std::int32_t count;
  std::int32_t capacity;
};

// The two fields of an action the gather point order 0x9C9147 reads: +0Ch a counted handle in [world+8] (-1: none,
// as 0x48DBEE leaves it), +10h the trainer. It reads nothing else of the action.
struct OrderAction {
  std::uint8_t head[0x0C];
  std::int32_t handle;
  char* trainer;
  std::uint8_t tail[0x10];
};

using CivTestFn = bool(__thiscall*)(const char* player);
using SpawnFn = void(__thiscall*)(char* unit);
using IsBuiltFn = bool(__thiscall*)(const char* unit);
using CivIdByNameFn = std::int32_t(__thiscall*)(const char* database, const char* name);
using CivByIdFn = const char*(__thiscall*)(const char* database, std::int32_t id);
using ProtoByNameFn = std::int32_t(__thiscall*)(const char* database, const char* name);
using NameBucketFn = std::int32_t(__thiscall*)(const char* table, const char* name);
using NameFindFn = bool(__thiscall*)(const char* table, const char* name, std::int32_t bucket, std::int32_t* id);
using ProtoIsTypeFn = bool(__thiscall*)(const char* proto, std::int32_t typeId);
using PlayerProtoFn = char*(__thiscall*)(const char* player, std::int32_t protoId);
using EffectValueFn = void(__cdecl*)(std::uint8_t relativity, float* target, float base, float amount, bool unapply);
using XmlAttributeFn = bool(__thiscall*)(const void* node, const char* name, const void** out);
using XmlTextFn = const char*(__thiscall*)(const void* text);
using UnitsNearFn = std::int32_t(__thiscall*)(char* world, const float* point, float radius, char precise, IdList* out);
using UnitByIdFn = char*(__thiscall*)(char* world, std::int32_t id);
using UnitIsAliveFn = bool(__thiscall*)(const char* unit);
using UnitDistanceFn = float(__thiscall*)(const char* unit, const float* point);
using PlaceFn = bool(__thiscall*)(char* world, std::int32_t proto, std::int32_t player, const float* position,
                                  const float* forward, const float* right, std::int32_t a, std::int32_t b,
                                  std::int32_t c, std::int32_t d, std::int32_t e, std::int32_t f);
using CreateFn = char*(__thiscall*)(char* world, std::int32_t proto, std::int32_t player, const float* position,
                                    const float* forward, std::int32_t a, std::int32_t b, std::int32_t c, std::int32_t d);
using IdAppendFn = std::int32_t(__thiscall*)(IdList* list, const std::int32_t* id);
using GatherOrderFn = void(__thiscall*)(OrderAction* action, IdList* units, char together);

const auto kCivTest = reinterpret_cast<CivTestFn>(0x004B4EBD);
const auto kSpawn = reinterpret_cast<SpawnFn>(0x009C07D6);
const auto kIsBuilt = reinterpret_cast<IsBuiltFn>(0x0044DDB4);
const auto kCivIdByName = reinterpret_cast<CivIdByNameFn>(0x0058E71F);
const auto kCivById = reinterpret_cast<CivByIdFn>(0x00405C2E);
const auto kProtoByName = reinterpret_cast<ProtoByNameFn>(0x005A2346);
const auto kNameBucket = reinterpret_cast<NameBucketFn>(0x0058E685);
const auto kNameFind = reinterpret_cast<NameFindFn>(0x0040295B);
const auto kProtoIsType = reinterpret_cast<ProtoIsTypeFn>(0x0044D7FA);
const auto kPlayerProto = reinterpret_cast<PlayerProtoFn>(0x0045311B);
const auto kEffectValue = reinterpret_cast<EffectValueFn>(0x007F892A);
const auto kXmlAttribute = reinterpret_cast<XmlAttributeFn>(0x00598F37);
const auto kXmlText = reinterpret_cast<XmlTextFn>(0x00402733);
const auto kUnitsNear = reinterpret_cast<UnitsNearFn>(0x004A1C55);
const auto kUnitById = reinterpret_cast<UnitByIdFn>(0x0044CC6D);
const auto kCreate = reinterpret_cast<CreateFn>(0x00498ACC);
const auto kIdAppend = reinterpret_cast<IdAppendFn>(0x00401F74);
const auto kGatherOrder = reinterpret_cast<GatherOrderFn>(0x009C9147);

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

template <typename Fn>
Fn Virtual(const char* object, std::uint32_t slot) {
  return reinterpret_cast<Fn>(Field<void* const*>(object, 0)[slot / 4]);
}

const char* GameField(std::uint32_t offset) {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  return game == nullptr ? nullptr : Field<const char*>(game, offset);
}

std::int32_t ProtoId(const char* proto) { return proto == nullptr ? -1 : Field<std::int32_t>(proto, 8); }

const char* ProtoName(const char* proto) {
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name == nullptr ? "?" : name;
}

const char* CivName(const char* civ) {
  const char* name = civ == nullptr ? nullptr : Field<const char*>(civ, 0x04);
  return name == nullptr ? "?" : name;
}

// A player's civ ID (0x4539D3): [[player+20h]] when [player+24h] > 0, else -1.
std::int32_t CivIdOf(const char* player) {
  return Field<std::int32_t>(player, 0x24) > 0 ? *Field<const std::int32_t*>(player, 0x20) : -1;
}

std::string Trim(const std::string& text) {
  const auto first = text.find_first_not_of(" \t\r\n");
  if (first == std::string::npos) {
    return {};
  }
  return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

std::string NarrowWide(const wchar_t* text) {
  std::string out;
  for (; text != nullptr && *text != L'\0'; ++text) {
    out += *text < 0x80 ? static_cast<char>(*text) : '?';
  }
  return Trim(out);
}

bool Attribute(const char* node, const char* name, std::string* out) {
  const void* value = nullptr;
  out->clear();
  if (node == nullptr || !kXmlAttribute(node, name, &value) || value == nullptr) {
    return false;
  }
  const char* text = kXmlText(value);
  *out = Trim(text == nullptr ? std::string() : std::string(text));
  return true;
}

bool g_log = false;
int g_logLines = 0;

void LogLine(const wchar_t* format, ...) {
  if (!g_log || g_logLines >= kMaxLogLines) {
    return;
  }
  if (++g_logLines == kMaxLogLines) {
    uhc::Log(L"partisans: %d lines logged; no more", kMaxLogLines);
    return;
  }
  wchar_t text[512];
  va_list args;
  va_start(args, format);
  _vsnwprintf_s(text, _TRUNCATE, format, args);
  va_end(args);
  uhc::Log(L"%ls", text);
}

// --- Data ---------------------------------------------------------------------------------------------------------

struct CivLine {
  std::string civ;
  std::string unit;
  std::int32_t count = -1;  // -1: the proto's PartisanCount
  // Resolved against the database whose proto array is `table`:
  std::int32_t civId = -1;
  std::int32_t unitId = -1;
};

struct ProtoData {
  std::vector<CivLine> lines;
  const char* table = nullptr;
};

std::unordered_map<std::int32_t, ProtoData> g_protos;  // by base proto ID

// <PartisanNearby> per civ ID, with the civ object it was read for (a reload of civs.xml gives new ones), and its
// cooldown in seconds (0: none).
struct CivNearby {
  const char* civ = nullptr;
  float radius = 0.0f;
  float cooldown = 0.0f;
};
std::unordered_map<std::int32_t, CivNearby> g_civNearby;

std::unordered_map<std::int32_t, bool> g_oldCooldownLogged;  // the old <PartisanCooldown> tag, per civ ID

// The abstract types Building and AbstractWall, per data load.
std::int32_t g_building = -1;
std::int32_t g_wall = -1;
const char* g_typesTable = nullptr;

// The effects on a player's copy of a proto, in the order they came.
enum class Subtype : std::uint8_t { kType, kCount, kCooldown };
struct TechEffect {
  Subtype subtype;
  std::int32_t unit;
  std::uint8_t relativity;
  float amount;
  bool unapply;
};
struct TechSlot {
  std::int32_t id = -1;  // the copy's proto ID, so a reused pointer is not taken for another proto
  std::vector<TechEffect> effects;
};
std::unordered_map<const char*, TechSlot> g_tech;

IdList g_found = {nullptr, 0, 0};    // the units near the dying building
IdList g_spawned = {nullptr, 0, 0};  // one building's new units, for the gather point order
OrderAction g_order = {};

const char* Database() { return GameField(0x140); }

bool __cdecl ReadCivPartisan(void*, const char* node, char* proto) {
  const std::int32_t id = ProtoId(proto);
  CivLine line;
  line.unit = NarrowWide(*reinterpret_cast<const wchar_t* const*>(node + 0x14));
  if (!Attribute(node, "civ", &line.civ) || line.civ.empty()) {
    uhc::Log(L"partisans: proto %d (%hs): <CivPartisan> has no civ=\"...\"; ignored", id, ProtoName(proto));
    return true;
  }
  if (line.unit.empty()) {
    uhc::Log(L"partisans: proto %d (%hs): <CivPartisan civ=\"%hs\"> names no unit; ignored", id, ProtoName(proto),
             line.civ.c_str());
    return true;
  }
  std::string text;
  if (Attribute(node, "count", &text)) {
    char* end = nullptr;
    const long n = std::strtol(text.c_str(), &end, 10);
    if (text.empty() || *end != '\0' || n < 0 || n > kMaxCount) {
      uhc::Log(L"partisans: proto %d (%hs): <CivPartisan civ=\"%hs\"> count=\"%hs\" is not a number from 0 to %d; the "
               L"proto's PartisanCount is used",
               id, ProtoName(proto), line.civ.c_str(), text.c_str(), kMaxCount);
    } else {
      line.count = static_cast<std::int32_t>(n);
    }
  }
  ProtoData& data = g_protos[id];
  for (CivLine& old : data.lines) {
    if (_stricmp(old.civ.c_str(), line.civ.c_str()) == 0) {
      uhc::Log(L"partisans: proto %d (%hs): a second <CivPartisan civ=\"%hs\">; it replaces the first", id,
               ProtoName(proto), line.civ.c_str());
      old = line;
      data.table = nullptr;
      return true;
    }
  }
  data.lines.push_back(line);
  data.table = nullptr;
  LogLine(L"partisans: proto %d (%hs): civ %hs gets %hs x %d", id, ProtoName(proto), line.civ.c_str(),
          line.unit.c_str(), line.count);
  return true;
}

// The tag of 0.7.0: read only to say it is no longer used.
bool __cdecl ReadFromNearby(void*, const char*, char* proto) {
  uhc::Log(L"partisans: proto %d (%hs): <PartisanFromNearby> is no longer used, see <PartisanNearby> in civs.xml; "
           L"ignored",
           ProtoId(proto), ProtoName(proto));
  return true;
}

void ReadPartisanNearby(const char* civ, std::int32_t civId, const char* node, const wchar_t* text) {
  if (civId < 0) {
    return;
  }
  const std::string number = NarrowWide(text);
  char* end = nullptr;
  const double radius = std::strtod(number.c_str(), &end);
  if (number.empty() || *end != '\0' || !(radius >= 0.0) || !(radius <= kMaxRadius)) {
    uhc::Log(L"partisans: civ %d (%hs): <PartisanNearby> \"%hs\" is not a radius from 0 to %g m; ignored", civId,
             CivName(civ), number.c_str(), static_cast<double>(kMaxRadius));
    return;
  }
  double cooldown = 0.0;
  std::string attribute;
  if (Attribute(node, "cooldown", &attribute)) {
    end = nullptr;
    const double seconds = std::strtod(attribute.c_str(), &end);
    if (attribute.empty() || *end != '\0' || !(seconds >= 0.0) || !(seconds <= kMaxCooldown)) {
      uhc::Log(L"partisans: civ %d (%hs): <PartisanNearby> cooldown=\"%hs\" is not a number of seconds from 0 to %g; "
               L"no cooldown (the radius holds)",
               civId, CivName(civ), attribute.c_str(), kMaxCooldown);
    } else {
      cooldown = seconds;
    }
  }
  g_civNearby[civId] = {civ, static_cast<float>(radius), static_cast<float>(cooldown)};
  if (radius <= 0.0) {
    uhc::Log(L"partisans: civ %d (%hs): nearby mode, radius 0 m (0: off)", civId, CivName(civ));
  } else if (cooldown > 0.0) {
    uhc::Log(L"partisans: civ %d (%hs): nearby mode, radius %g m, cooldown %g s per building", civId, CivName(civ),
             radius, cooldown);
  } else {
    uhc::Log(L"partisans: civ %d (%hs): nearby mode, radius %g m, no cooldown", civId, CivName(civ), radius);
  }
}

// The tag of v3 (never released): read only to say where the cooldown went, once per civ.
void ReadOldCooldown(const char* civ, std::int32_t civId, const wchar_t*) {
  bool& logged = g_oldCooldownLogged[civId];
  if (!logged) {
    logged = true;
    uhc::Log(L"partisans: civ %d (%hs): <PartisanCooldown> is no longer read: the cooldown is now the attribute "
             L"cooldown=\"S\" of <PartisanNearby>, as in <PartisanNearby cooldown=\"60\">30</PartisanNearby>; ignored",
             civId, CivName(civ));
  }
}

// The civ's <PartisanNearby> for this player's civ, or nullptr (none, or radius 0).
const CivNearby* NearbyOf(const char* database, const char* player) {
  const std::int32_t civId = CivIdOf(player);
  const auto found = g_civNearby.find(civId);
  if (found == g_civNearby.end() || found->second.radius <= 0.0f || kCivById(database, civId) != found->second.civ) {
    return nullptr;
  }
  return &found->second;
}

std::int32_t TypeByName(const char* database, const char* name) {
  const char* table = database + kTypeNames;
  std::int32_t id = -1;
  return kNameFind(table, name, kNameBucket(table, name), &id) ? id : -1;
}

void ResolveTypes(const char* database) {
  const char* table = Field<const char*>(database, kProtoTable);
  if (g_typesTable != table) {
    g_typesTable = table;
    g_building = TypeByName(database, "Building");
    g_wall = TypeByName(database, "AbstractWall");
  }
}

void Resolve(const char* database, std::int32_t protoId, ProtoData& data) {
  const char* table = Field<const char*>(database, kProtoTable);
  if (data.table == table) {
    return;
  }
  data.table = table;
  const std::int32_t firstAbstract = Field<std::int32_t>(database, kFirstAbstract);
  for (CivLine& line : data.lines) {
    line.civId = kCivIdByName(database, line.civ.c_str());
    line.unitId = kProtoByName(database, line.unit.c_str());
    if (line.civId < 0) {
      uhc::Log(L"partisans: proto %d: <CivPartisan civ=\"%hs\">: no such civ; ignored", protoId, line.civ.c_str());
    }
    if (line.unitId < 0 || line.unitId >= firstAbstract) {
      uhc::Log(L"partisans: proto %d: <CivPartisan civ=\"%hs\">: %hs is not a proto unit; ignored", protoId,
               line.civ.c_str(), line.unit.c_str());
      line.unitId = -1;
    }
  }
}

void ForgetOnDataLoad(char*) {
  g_protos.clear();
  g_tech.clear();
  g_typesTable = nullptr;
  g_building = -1;
  g_wall = -1;
}

// --- Tech subtypes ----------------------------------------------------------------------------------------------

bool ParseType(void* db, char* effect, const char* node) {
  std::string name;
  if (!Attribute(node, "unittype", &name) || name.empty()) {
    uhc::Log(L"partisans: a PartisanType effect names no unittype; effect dropped");
    return false;
  }
  const char* database = static_cast<const char*>(db);
  const std::int32_t id = kProtoByName(database, name.c_str());
  if (id < 0 || id >= Field<std::int32_t>(database, kFirstAbstract)) {
    uhc::Log(L"partisans: a PartisanType effect names %hs, not a proto unit; effect dropped", name.c_str());
    return false;
  }
  *reinterpret_cast<std::int32_t*>(effect + 0x10) = id;
  return true;
}

TechSlot& SlotOf(char* proto) {
  TechSlot& slot = g_tech[proto];
  const std::int32_t id = ProtoId(proto);
  if (slot.id != id) {
    slot = TechSlot{};
    slot.id = id;
  }
  return slot;
}

void ChangeType(char* proto, const char*, std::int32_t unit, float, std::uint8_t, bool unapply) {
  SlotOf(proto).effects.push_back({Subtype::kType, unit, 0, 0.0f, unapply});
  LogLine(L"partisans: proto %d (%hs), tech subtype PartisanType, unit %d%ls", ProtoId(proto), ProtoName(proto), unit,
          unapply ? L" (removed)" : L"");
}

void ChangeCount(char* proto, const char*, float amount, std::uint8_t relativity, bool unapply) {
  SlotOf(proto).effects.push_back({Subtype::kCount, -1, relativity, amount, unapply});
  LogLine(L"partisans: proto %d (%hs), tech subtype PartisanCount, relativity %u, amount %g%ls", ProtoId(proto),
          ProtoName(proto), relativity, static_cast<double>(amount), unapply ? L" (removed)" : L"");
}

void ChangeCooldown(char* proto, const char*, float amount, std::uint8_t relativity, bool unapply) {
  SlotOf(proto).effects.push_back({Subtype::kCooldown, -1, relativity, amount, unapply});
  LogLine(L"partisans: proto %d (%hs), tech subtype PartisanCooldown, relativity %u, amount %g%ls", ProtoId(proto),
          ProtoName(proto), relativity, static_cast<double>(amount), unapply ? L" (removed)" : L"");
}

// --- The death ----------------------------------------------------------------------------------------------------

struct Guerrilla {
  bool on = false;
  std::int32_t type = -1;
  std::int32_t count = 0;
};

Guerrilla GuerrillaOf(const char* database, const char* player, const char* copy) {
  Guerrilla g;
  g.type = Field<std::int32_t>(copy, kPartisanType);
  g.count = Field<std::int32_t>(copy, kPartisanCount);
  const CivLine* line = nullptr;
  const auto found = g_protos.find(ProtoId(copy));
  if (found != g_protos.end()) {
    Resolve(database, found->first, found->second);
    const std::int32_t civId = CivIdOf(player);
    for (const CivLine& candidate : found->second.lines) {
      if (candidate.civId >= 0 && candidate.civId == civId && candidate.unitId >= 0) {
        line = &candidate;
        break;
      }
    }
  }
  if (line != nullptr) {
    g.on = true;
    g.type = line->unitId;
    if (line->count >= 0) {
      g.count = line->count;
    }
  } else {
    g.on = kCivTest(player);
  }
  const auto tech = g_tech.find(copy);
  if (tech != g_tech.end() && tech->second.id == ProtoId(copy)) {
    const std::int32_t baseType = g.type;
    std::vector<std::int32_t> types;  // the type before each PartisanType effect still applied
    const float baseCount = static_cast<float>(g.count);
    float count = baseCount;
    for (const TechEffect& effect : tech->second.effects) {
      if (effect.subtype == Subtype::kCooldown) {
        continue;
      }
      if (effect.subtype == Subtype::kCount) {
        kEffectValue(effect.relativity, &count, baseCount, effect.amount, effect.unapply);
      } else if (!effect.unapply) {
        types.push_back(g.type);
        g.type = effect.unit;
      } else if (!types.empty()) {
        g.type = types.back();
        types.pop_back();
      } else {
        g.type = baseType;
      }
    }
    const long rounded = std::lround(count);
    g.count = rounded < 0 ? 0 : (rounded > kMaxCount ? kMaxCount : static_cast<std::int32_t>(rounded));
  }
  return g;
}

// A building's cooldown in ms: the civ's seconds, then each PartisanCooldown effect on its player's copy of its proto,
// in the order they came, clamped to 0..3600 s. 0: no limit.
std::uint32_t CooldownMs(float civSeconds, const char* copy) {
  float seconds = civSeconds;
  const auto tech = g_tech.find(copy);
  if (tech != g_tech.end() && tech->second.id == ProtoId(copy)) {
    for (const TechEffect& effect : tech->second.effects) {
      if (effect.subtype == Subtype::kCooldown) {
        kEffectValue(effect.relativity, &seconds, civSeconds, effect.amount, effect.unapply);
      }
    }
  }
  if (!(seconds > 0.0f)) {
    return 0;  // NaN too
  }
  return static_cast<std::uint32_t>(std::lround(std::min(static_cast<double>(seconds), kMaxCooldown) * 1000.0));
}

bool IsType(const char* proto, std::int32_t type) { return proto != nullptr && type >= 0 && kProtoIsType(proto, type); }

struct Near {
  char* unit;
  std::int32_t id;
  float distance;
  Guerrilla g;
  const char* partisan;  // the player's copy of g.type
};

struct NearCounts {
  int without = 0;     // finished buildings with no guerrilla
  int unfinished = 0;  // foundations
  int walls = 0;
};

// The owner's living, finished Buildings (not walls) within the radius of the dying unit that have a guerrilla, closest
// first (then by ID).
std::vector<Near> NearbyBuildings(char* world, const char* database, char* dying, float radius, NearCounts* counts) {
  std::vector<Near> out;
  const char* owner = Field<const char*>(dying, 0x44);
  const auto* position = reinterpret_cast<const float*>(dying + 0x14);
  const std::int32_t dyingId = Field<std::int32_t>(dying, 0x10);
  kUnitsNear(world, position, radius, 1, &g_found);
  for (std::int32_t i = 0; i < g_found.count && g_found.data != nullptr; ++i) {
    char* unit = kUnitById(world, g_found.data[i]);
    if (unit == nullptr || Field<std::int32_t>(unit, 0x10) == dyingId || Field<const char*>(unit, 0x44) != owner) {
      continue;
    }
    const char* proto = Field<const char*>(unit, 0x5C);
    if (!IsType(proto, g_building) || !Virtual<UnitIsAliveFn>(unit, kAliveSlot)(unit)) {
      continue;
    }
    if (IsType(proto, g_wall)) {
      ++counts->walls;
      continue;
    }
    if (!kIsBuilt(unit)) {
      ++counts->unfinished;
      continue;
    }
    const Guerrilla g = GuerrillaOf(database, owner, proto);
    const char* partisan = g.on && g.count > 0 && g.type >= 0 ? kPlayerProto(owner, g.type) : nullptr;
    if (partisan == nullptr) {
      ++counts->without;
      continue;
    }
    out.push_back({unit, Field<std::int32_t>(unit, 0x10), Virtual<UnitDistanceFn>(unit, kDistanceSlot)(unit, position),
                   g, partisan});
  }
  std::sort(out.begin(), out.end(), [](const Near& a, const Near& b) {
    return a.distance != b.distance ? a.distance < b.distance : a.id < b.id;
  });
  return out;
}

// One unit of `proto` beside `building`: the first point of the rings PLACE accepts.
char* SpawnBeside(char* world, std::int32_t proto, std::int32_t player, const char* building) {
  const auto place = Virtual<PlaceFn>(world, kPlaceSlot);
  const char* buildingProto = Field<const char*>(building, 0x5C);
  const float size = std::max(Field<float>(buildingProto, 0x88), Field<float>(buildingProto, 0x8C));
  const auto* centre = reinterpret_cast<const float*>(building + 0x14);
  const auto* forward = reinterpret_cast<const float*>(building + 0x20);
  const auto* right = reinterpret_cast<const float*>(building + 0x38);
  for (const float gap : kRingGaps) {
    const float reach = size + gap;
    for (int k = 0; k < kRingPoints; ++k) {
      const double angle = 6.283185307179586 * k / kRingPoints;
      float at[3] = {centre[0] + reach * static_cast<float>(std::cos(angle)), centre[1],
                     centre[2] + reach * static_cast<float>(std::sin(angle))};
      if (place(world, proto, player, at, forward, right, 0, kPlaceFlags, 0, 0, 0, 0)) {
        return kCreate(world, proto, player, at, forward, 1, -1, 1, -1);  // the stock spawn's arguments
      }
    }
  }
  return nullptr;
}

// The building's gather point for `playerId`, as 0x7AE43E / 0x7AE4B2 read it: the records of its building data,
// 28h B each ({+4 player, +0Ch point, +18h unit}), land at +10h/+14h, water at +1Ch/+20h. False with none.
struct GatherPoint {
  float x = -1.0f;
  float z = -1.0f;
  std::int32_t unit = -1;
};

bool GatherOf(const char* building, std::int32_t playerId, bool water, GatherPoint* out) {
  const char* data = Field<const char*>(building, kBuildingData);
  if (data == nullptr) {
    return false;
  }
  const char* records = Field<const char*>(data, water ? 0x1C : 0x10);
  const std::int32_t count = Field<std::int32_t>(data, water ? 0x20 : 0x14);
  for (std::int32_t i = 0; i < count && records != nullptr; ++i) {
    const char* record = records + 0x28 * i;
    if (Field<std::int32_t>(record, 4) == playerId) {
      out->x = Field<float>(record, 0x0C);
      out->z = Field<float>(record, 0x14);
      out->unit = Field<std::int32_t>(record, 0x18);
      return true;
    }
  }
  return false;
}

// The building's new units get the order a freshly trained unit gets (the Train action's 0x9C9147, with an action
// that names the building as the trainer). Not when the gather point is on the dying building.
void SendToGatherPoint(char* building, std::int32_t playerId, std::int32_t dyingId) {
  GatherPoint land;
  GatherPoint water;
  const bool hasLand = GatherOf(building, playerId, false, &land);
  const bool hasWater = GatherOf(building, playerId, true, &water);
  if ((hasLand && land.unit == dyingId) || (hasWater && water.unit == dyingId)) {
    LogLine(L"partisans:   gather point on the dying building: no order, they stay");
    return;
  }
  if (g_spawned.count <= 0 || Field<const char*>(building, kBuildingData) == nullptr) {
    return;
  }
  if (!hasLand && !hasWater) {
    LogLine(L"partisans:   no gather point: they stay beside it");
    return;
  }
  if (hasLand) {
    LogLine(L"partisans:   to the gather point (%.1f, %.1f)%ls", static_cast<double>(land.x),
            static_cast<double>(land.z), land.unit >= 0 ? L" on a unit" : L"");
  } else {
    LogLine(L"partisans:   to the water gather point (%.1f, %.1f)", static_cast<double>(water.x),
            static_cast<double>(water.z));
  }
  g_order.handle = -1;
  g_order.trainer = building;
  kGatherOrder(&g_order, &g_spawned, 0);
  g_order.trainer = nullptr;
}

// The stock spawn with this type and count: the copy holds them for the call.
void StockSpawn(char* unit, char* copy, const Guerrilla& g) {
  auto* type = reinterpret_cast<std::int32_t*>(copy + kPartisanType);
  auto* count = reinterpret_cast<std::int32_t*>(copy + kPartisanCount);
  const std::int32_t oldType = *type;
  const std::int32_t oldCount = *count;
  *type = g.type;
  *count = g.count;
  kSpawn(unit);
  *type = oldType;
  *count = oldCount;
}

// Says why a player's dead building (not a wall) gave nothing: a civ without a guerrilla looks like a key that does not work.
// `nearby`: its civ has the nearby mode, so the kill or the build held it back.
void LogNoGuerrilla(const char* database, const char* unit, const Guerrilla& g, bool nearby) {
  const char* copy = Field<const char*>(unit, 0x5C);
  ResolveTypes(database);
  if (!IsType(copy, g_building) || IsType(copy, g_wall)) {
    return;
  }
  const char* player = Field<const char*>(unit, 0x44);
  if (Field<std::int32_t>(player, 0) == 0) {
    return;  // player 0's treasures are typed Building too
  }
  const std::int32_t civId = CivIdOf(player);
  const wchar_t* why = nearby ? L"a foundation, a delete or a trigger's kill sets off nothing"
                       : g.on ? L"this building's count is 0"
                              : L"the civ has no <Partisans> and no <PartisanNearby>, and this building has no "
                                L"<CivPartisan> line for it";
  LogLine(L"partisans: unit %d (%hs) of player %d (civ %d, %hs) died: no guerrilla: %ls", Field<std::int32_t>(unit, 0x10),
          ProtoName(copy), Field<std::int32_t>(player, 0), civId,
          civId < 0 ? "none" : CivName(kCivById(database, civId)), why);
}

// The cooldown marker of a building (stat 6Dh, word 0 'PCDN'), or nullptr.
char* CooldownMarker(const char* building) {
  return uhc::markers::Find(building, kStatCooldown, kCooldownWord);
}

// Notes that the building gave at `now`: its marker, made the first time.
void NoteGiven(char* building, std::uint32_t now) {
  char* marker = CooldownMarker(building);
  if (marker == nullptr) {
    marker = uhc::markers::Take(building, kStatCooldown);
    if (marker == nullptr) {
      LogLine(L"partisans:   unit %d: no action manager, no cooldown kept", Field<std::int32_t>(building, 0x10));
      return;
    }
    uhc::markers::Word(marker, 0) = kCooldownWord;
  }
  uhc::markers::Word(marker, 1) = now;
}

// The nearby mode: each building with a guerrilla in range gives its own, unless it is on cooldown; the dying one
// never gives its own.
void NearbySpawn(char* world, const char* database, char* unit, const CivNearby& nearby) {
  const float radius = nearby.radius;
  const std::int32_t unitId = Field<std::int32_t>(unit, 0x10);
  const char* player = Field<const char*>(unit, 0x44);
  const std::int32_t playerId = Field<std::int32_t>(player, 0);
  NearCounts counts;
  const std::vector<Near> near = NearbyBuildings(world, database, unit, radius, &counts);
  if (near.empty()) {
    LogLine(L"partisans: unit %d (%hs) of player %d died: no building with a guerrilla within %g m (%d without, %d "
            L"unfinished, %d walls); nothing (none in range)",
            unitId, ProtoName(Field<const char*>(unit, 0x5C)), playerId, static_cast<double>(radius), counts.without,
            counts.unfinished, counts.walls);
    return;
  }
  LogLine(L"partisans: unit %d (%hs) of player %d died: %u building(s) with a guerrilla within %g m (%d without, %d "
          L"unfinished, %d walls left out)",
          unitId, ProtoName(Field<const char*>(unit, 0x5C)), playerId, static_cast<unsigned>(near.size()),
          static_cast<double>(radius), counts.without, counts.unfinished, counts.walls);
  const std::uint32_t now = Field<std::uint32_t>(world, kGameTime);
  int waiting = 0;
  int gave = 0;
  for (const Near& at : near) {
    const std::uint32_t cooldownMs = CooldownMs(nearby.cooldown, Field<const char*>(at.unit, 0x5C));
    if (cooldownMs > 0) {
      char* marker = CooldownMarker(at.unit);
      const std::uint32_t since = marker == nullptr ? cooldownMs : now - uhc::markers::Word(marker, 1);
      if (since < cooldownMs) {
        ++waiting;
        LogLine(L"partisans:   unit %d (%hs, %.1f m): on cooldown, %.1f s left", at.id,
                ProtoName(Field<const char*>(at.unit, 0x5C)), static_cast<double>(at.distance),
                (cooldownMs - since) / 1000.0);
        continue;
      }
    }
    g_spawned.count = 0;
    int made = 0;
    for (std::int32_t i = 0; i < at.g.count; ++i) {
      const char* spawned = SpawnBeside(world, ProtoId(at.partisan), playerId, at.unit);
      if (spawned == nullptr) {
        continue;
      }
      const std::int32_t id = Field<std::int32_t>(spawned, 0x10);
      kIdAppend(&g_spawned, &id);
      ++made;
    }
    LogLine(L"partisans:   unit %d (%hs, %.1f m): %d of %d x %hs", at.id, ProtoName(Field<const char*>(at.unit, 0x5C)),
            static_cast<double>(at.distance), made, at.g.count, ProtoName(at.partisan));
    if (made > 0) {
      ++gave;
      SendToGatherPoint(at.unit, playerId, unitId);
      if (cooldownMs > 0) {
        NoteGiven(at.unit, now);
      } else if (char* marker = CooldownMarker(at.unit)) {
        uhc::markers::Word(marker, 1) = now;  // no wait now, but a tech may give one later: keep when it gave
      }
    }
  }
  g_spawned.count = 0;
  if (gave == 0) {
    if (waiting == static_cast<int>(near.size())) {
      LogLine(L"partisans:   nothing: all %d on cooldown", waiting);
    } else {
      LogLine(L"partisans:   nothing: %d on cooldown, no free spot beside the other %d", waiting,
              static_cast<int>(near.size()) - waiting);
    }
  }
}

}  // namespace

extern "C" {

void UhcPartisansHook();

void __stdcall UhcPartisansOnDeath(char* unit, std::int32_t flag) {
  char* player = unit == nullptr ? nullptr : Field<char*>(unit, 0x44);
  char* copy = unit == nullptr ? nullptr : Field<char*>(unit, 0x5C);
  const char* database = Database();
  char* world = const_cast<char*>(GameField(0x13C));
  if (player == nullptr || copy == nullptr || database == nullptr || world == nullptr) {
    return;
  }
  // The nearby mode: a finished building (not a wall) of a civ with <PartisanNearby>, with the stock exclusions. The
  // dying building never gives its own then.
  const CivNearby* nearby = NearbyOf(database, player);
  if (nearby != nullptr && flag == 0) {
    ResolveTypes(database);
    if (IsType(copy, g_building) && !IsType(copy, g_wall) && kIsBuilt(unit)) {
      NearbySpawn(world, database, unit, *nearby);
      return;
    }
  }
  const Guerrilla g = GuerrillaOf(database, player, copy);
  if (!g.on || g.count <= 0) {
    if (g_log) {
      LogNoGuerrilla(database, unit, g, nearby != nullptr);
    }
    return;  // the stock order of the tests does not matter: none has an effect
  }
  if (flag != 0 || !kIsBuilt(unit)) {
    const char* build = Field<const char*>(unit, 0x68);
    LogLine(L"partisans: unit %d (%hs) of player %d died: no guerrilla (%ls, build %.0f %%)",
            Field<std::int32_t>(unit, 0x10), ProtoName(copy), Field<std::int32_t>(player, 0),
            flag != 0 ? L"the kill's first flag is set" : L"not finished",
            build == nullptr ? 100.0 : 100.0 * static_cast<double>(Field<float>(build, 8)));
    return;
  }
  const std::int32_t playerId = Field<std::int32_t>(player, 0);
  const char* partisan = g.type >= 0 ? kPlayerProto(player, g.type) : nullptr;
  if (partisan == nullptr) {
    LogLine(L"partisans: unit %d (%hs) of player %d died: type %d is no proto; nothing", Field<std::int32_t>(unit, 0x10),
            ProtoName(copy), playerId, g.type);
    return;
  }
  LogLine(L"partisans: unit %d (%hs) of player %d (civ %d) died: %d x %hs", Field<std::int32_t>(unit, 0x10),
          ProtoName(copy), playerId, CivIdOf(player), g.count, ProtoName(partisan));
  StockSpawn(unit, copy, g);
}

}  // extern "C"

namespace uhc {

Outcome ApplyPartisans(const Config& config) {
  const Config::Args* args = config.First("partisans");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") != 0) {
      Log(L"partisans: unknown option %hs (expected: [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
    g_log = true;
  }
  if (!VerifyAll("partisans",
                 {&sites::kPartisanCivTest, &sites::kPartisanColdBlock, &sites::kPartisanSpawn,
                  &sites::kPartisanCivFlag, &sites::kIsBuilt, &sites::kCivIdByName, &sites::kCivById,
                  &sites::kProtoByName, &sites::kIsA, &sites::kPlayerProtoEntry, &sites::kEffectValueApply,
                  &sites::kUnitsNearPoint, &sites::kUnitById, &sites::kUnitCreate, &sites::kKillSpawnPlace,
                  &sites::kArrayResize, &sites::kIdListAppend, &sites::kGatherPointOrder,
                  &sites::kGatherPointUnit}) ||
      !AddProtoTagHandler("CivPartisan", &ReadCivPartisan) ||
      !AddProtoTagHandler("PartisanFromNearby", &ReadFromNearby) ||
      !AddCivTagNodeHandler("PartisanNearby", &ReadPartisanNearby) ||
      !AddCivTagHandler("PartisanCooldown", &ReadOldCooldown) ||
      !AddTechProtoSubtype("PartisanType", &ParseType, &ChangeType) || !AddTechSubtype("PartisanCount", &ChangeCount) ||
      !AddTechSubtype("PartisanCooldown", &ChangeCooldown) || !OnDatabaseLoad(&ForgetOnDataLoad) ||
      !WriteJmp(kCivTestSite, reinterpret_cast<const void*>(&UhcPartisansHook), kCivTestLength)) {
    return Outcome::kFailed;
  }
  Log(L"partisans: the proto tag CivPartisan, the civ tag PartisanNearby (with cooldown=\"S\") and the Data subtypes "
      L"PartisanType, PartisanCount and PartisanCooldown are on%ls",
      g_log ? L", every guerrilla logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/partisans_hooks.asm

```asm
; Hook for partisans. Entered through a jmp written over the kill handler's civ test of the
; guerrilla; leaves through an explicit jmp to its verified continuation (docs/engine-symbols.md,
; "Partisans").
.686
.model flat, c
option casemap :none

include common.inc

; Decides and spawns the guerrilla of a dying unit; `flag` is the kill handler's first byte argument.
UhcPartisansOnDeath PROTO STDCALL unit:DWORD, flag:DWORD

.data
civTestNext     dd 004B533Fh    ; mov ecx,[esi+5Ch]: the proto flag 44h test after the guerrilla

.code

; Replaces mov ecx,[esi+44h] / call 4B4EBDh / cmp al,1 / je 6A3F04h (16 bytes) at 0x4B532F in the
; kill handler FUN_004B4F70 (ESI = the dying unit; its frame: 8Ch of locals, then EBP, ESI, EDI and
; EBX pushed, so the first byte argument is at [esp+0A0h]). The stock code tests the owner's civ,
; and its cold block 0x6A3F04 the count, that argument and the build, then calls the spawn
; 0x9C07D6; UhcPartisansOnDeath makes the same tests with the key's data and calls that spawn
; itself. EAX, ECX and EDX are dead at the continuation (it loads ECX, and EAX is written before
; it is read on every path, 0x4B5348 / 0x4B5362); EBX, ESI, EDI and EBP are kept by the stdcall.
UhcPartisansHook PROC
    TRACE_ONCE "partisans (0x4B532F)"
    movzx eax, byte ptr [esp+0A0h]  ; the kill handler's first byte argument
    push eax
    push esi                        ; the dying unit
    call UhcPartisansOnDeath
    jmp civTestNext
UhcPartisansHook ENDP

END
```

## lowHitpointHeal

Contract: [lowHitpointHeal](../porting-to-another-dll.md#lowhitpointheal).

Besides the core helpers, it needs: [`hploss.h`](helpers.md#hit-point-losses), [`protoswitch.h`](helpers.md#onoff-switch-of-a-passive-ability), [`prototags.h`](helpers.md#proto-tags), [`savedmarkers.h`](helpers.md#state-kept-for-a-saved-game), [`techsubtypes.h`](helpers.md#tech-subtypes), [`unittypes.h`](helpers.md#extra-abstract-unit-types), [`worldtick.h`](helpers.md#world-tick).

Sites: `XmlText` `0x402733` (9 B), `IsBuilt` `0x44DDB4` (31 B), `MaxHitpointsGetter` `0x480408` (38 B), `HpSetter` `0x4820A1` (34 B), `OverhealAddEntry` `0x4823A3` (10 B), `KnockoutTest` `0x4B51CB` (32 B), `XmlAttribute` `0x598F37` (16 B), `EffectValueApply` `0x7F892A` (16 B), `UnitAliveSlot` `0xB9355C` (4 B).

### src/features/lowhitpointheal.cpp

```cpp
// lowHitpointHeal [log]: a unit whose hit points get very low heals at once, then not again for a long time.
//
// <LowHitpointHeal below="0.1" cooldown="300">1</LowHitpointHeal> in a proto: when the unit is left with less than
// that share of its 100 % hit points, it heals to the share in the text, and cannot do it again for that many seconds
// of game time. Whatever is left out takes the defaults shown. active="0": the proto starts without the ability, for a
// tech to turn it on. The Data tech subtype LowHitpointHeal (1 on, 0 off) does that on the player's copy of the proto;
// on a proto with no tag it uses the defaults.
//
// The shared add-HP hook (hploss.h) only notes the unit that loses hit points. After the world update of that step
// (worldtick.h), with every hit of the step applied, a noted unit that is alive, built, on its feet and under its
// threshold heals through the stock setter 0x4820A1. So a hit that kills is never undone, and several hits in one step
// count together. A unit under its threshold with its cooldown still running stays noted, and heals when it ends.
// Noted units are walked in unit ID order, the same on every machine.
//
// Saved games: the time of the last heal is a marker of stat 72h on the unit (savedmarkers.h), and it is the only copy.
// In a game that just started or loaded, one walk over the units notes those already under their threshold.
//
// "100 %" is overhealHitpointBars' reference: the maximum for a unit it does not mark, or with that key off.
#include <windows.h>

#include <cstdint>
#include <cstdlib>
#include <cwctype>
#include <set>
#include <string>
#include <unordered_map>

#include "../features.h"
#include "../generated/sites.h"
#include "../hploss.h"
#include "../log.h"
#include "../patch.h"
#include "../protoswitch.h"
#include "../prototags.h"
#include "../savedmarkers.h"
#include "../techsubtypes.h"
#include "../unittypes.h"
#include "../worldtick.h"

extern "C" float UhcOverhealReferenceOf(const char* unit);  // overheal_hooks.asm, cdecl

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;     // game; +13Ch world
constexpr std::int32_t kStat = 0x72;                  // words: kMagic, the game time of the last heal
constexpr std::uint32_t kMagic = 0x4C484801;          // 'LHH', kind 1
constexpr std::uint8_t kKnockedOutAction = 0x2B;      // the type byte [+60h] of a knocked out unit's action
constexpr std::int32_t kDeadBit = 11;                 // in the unit's state bits [+4], count [+8]
constexpr unsigned kMaxLogLines = 400;

using XmlAttributeFn = bool(__thiscall*)(const void* node, const char* name, const void** out);
const auto kXmlAttribute = reinterpret_cast<XmlAttributeFn>(0x00598F37);
using XmlTextFn = const char*(__thiscall*)(const void* text);
const auto kXmlText = reinterpret_cast<XmlTextFn>(0x00402733);
using SetHpFn = void(__thiscall*)(char* unit, float value, std::int32_t flag);
const auto kSetHp = reinterpret_cast<SetHpFn>(0x004820A1);
using UnitTestFn = bool(__thiscall*)(const char* unit);
const auto kIsBuilt = reinterpret_cast<UnitTestFn>(0x0044DDB4);

struct Ability {
  float below = 0.1f;               // share of the 100 % hit points
  float heal = 1.0f;                // heals to this share
  std::uint32_t cooldownMs = 300000;
  bool active = true;
};
const Ability kDefaults;

std::unordered_map<std::int32_t, Ability> g_tags;  // by proto ID; cleared at each data load
uhc::ProtoSwitch g_techs;
std::set<std::int32_t> g_noted;  // unit IDs to look at after the step
bool g_walk = false;             // look at every unit after the step: a tech turned the ability on
const char* g_world = nullptr;
std::uint32_t g_lastTime = 0;
std::uint32_t g_lastStep = 0;
bool g_log = false;
unsigned g_logLines = 0;
std::set<std::int32_t> g_waiting;  // "log" only: units whose wait for the cooldown is logged

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

bool LogLine() { return g_log && g_logLines < kMaxLogLines && ++g_logLines != 0; }

const char* ProtoName(const char* proto) {
  const char* name = Field<const char*>(proto, 0x10);
  return name == nullptr ? "?" : name;
}

const char* World() {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  return game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
}

char* UnitById(const char* world, std::int32_t id) {
  if (id < 0 || (id & 0x3FFFF) >= Field<std::int32_t>(world, 0x10)) {
    return nullptr;
  }
  char* unit = Field<char* const*>(world, 0x0C)[id & 0x3FFFF];
  return unit != nullptr && Field<std::int32_t>(unit, 0x10) == id ? unit : nullptr;
}

// The unit's ability, by its proto (its player's copy), or nullptr without one.
const Ability* AbilityOf(const char* unit) {
  const char* proto = Field<const char*>(unit, 0x5C);
  if (proto == nullptr) {
    return nullptr;
  }
  const auto found = g_tags.find(Field<std::int32_t>(proto, 8));
  const Ability* tag = found == g_tags.end() ? nullptr : &found->second;
  if (!g_techs.On(proto, tag != nullptr && tag->active)) {
    return nullptr;
  }
  return tag == nullptr ? &kDefaults : tag;
}

// Alive, built and not knocked out (a knocked out unit recovers its hit points slowly, under an action of its own).
bool CanHeal(const char* unit) {
  if (!(Field<float>(unit, 0x64) > 0.0f)) {
    return false;
  }
  if (Field<std::int32_t>(unit, 8) > kDeadBit &&
      (Field<const std::uint8_t*>(unit, 4)[kDeadBit >> 3] & (1u << (kDeadBit & 7))) != 0) {
    return false;
  }
  const char* manager = Field<const char*>(unit, 0x58);
  const char* action = manager == nullptr ? nullptr : Field<const char*>(manager, 0x24);
  if (action != nullptr && Field<std::uint8_t>(action, 0x60) == kKnockedOutAction) {
    return false;
  }
  return (*reinterpret_cast<UnitTestFn const* const*>(unit))[0xA4 / 4](unit) && kIsBuilt(unit);
}

void HpLoss(const char* unit, float) {
  if ((g_tags.empty() && g_techs.Empty()) || AbilityOf(unit) == nullptr) {
    return;
  }
  g_noted.insert(Field<std::int32_t>(unit, 0x10));
}

void WriteLastHeal(char* unit, std::uint32_t now) {
  namespace markers = uhc::markers;
  char* marker = markers::Find(unit, kStat, kMagic);
  if (marker == nullptr) {
    marker = markers::Take(unit, kStat);
  }
  if (marker != nullptr) {
    markers::Word(marker, 0) = kMagic;
    markers::Word(marker, 1) = now;
  }
}

// After the step: heals the unit if it is time. False: nothing more to do with it until it loses hit points again.
bool Check(char* unit, std::uint32_t now) {
  const Ability* ability = AbilityOf(unit);
  if (ability == nullptr || !CanHeal(unit)) {
    return false;
  }
  const float full = UhcOverhealReferenceOf(unit);
  const float hp = Field<float>(unit, 0x64);
  if (!(full > 0.0f) || !(hp < full * ability->below)) {
    return false;
  }
  const std::int32_t id = Field<std::int32_t>(unit, 0x10);
  if (char* marker = uhc::markers::Find(unit, kStat, kMagic)) {
    const std::uint32_t since = now - uhc::markers::Word(marker, 1);
    if (since < ability->cooldownMs) {
      if (g_log && g_waiting.insert(id).second && LogLine()) {
        uhc::Log(L"lowHitpointHeal: unit %d (%hs) of player %d at %.1f of %.1f waits %.1f s more", id,
                 ProtoName(Field<const char*>(unit, 0x5C)), Field<std::int32_t>(Field<const char*>(unit, 0x44), 0),
                 static_cast<double>(hp), static_cast<double>(full), (ability->cooldownMs - since) / 1000.0);
      }
      return true;
    }
  }
  kSetHp(unit, full * ability->heal, 0);
  WriteLastHeal(unit, now);
  g_waiting.erase(id);
  if (LogLine()) {
    uhc::Log(L"lowHitpointHeal: %.1f s: unit %d (%hs) of player %d heals from %.1f to %.1f of %.1f; not again for %g s",
             now / 1000.0, id, ProtoName(Field<const char*>(unit, 0x5C)),
             Field<std::int32_t>(Field<const char*>(unit, 0x44), 0), static_cast<double>(hp),
             static_cast<double>(Field<float>(unit, 0x64)), static_cast<double>(full), ability->cooldownMs / 1000.0);
  }
  return false;
}

// Notes every unit with the ability; the check that follows forgets those above their threshold.
void NoteAll(const char* world) {
  const std::int32_t count = Field<std::int32_t>(world, 0x10);
  char* const* units = Field<char* const*>(world, 0x0C);
  for (std::int32_t i = 0; i < count; ++i) {
    if (units[i] != nullptr && AbilityOf(units[i]) != nullptr) {
      g_noted.insert(Field<std::int32_t>(units[i], 0x10));
    }
  }
}

void Tick(char* world, std::int32_t) {
  if (world != World()) {
    return;  // the home city's world, for example
  }
  const std::uint32_t now = Field<std::uint32_t>(world, 0x108);
  const std::uint32_t step = Field<std::uint32_t>(world, 0xF8);
  const bool sameGame = world == g_world && now >= g_lastTime && step - g_lastStep <= 1;
  g_world = world;
  g_lastTime = now;
  g_lastStep = step;
  if (g_tags.empty() && g_techs.Empty()) {
    return;
  }
  if (!sameGame) {
    g_noted.clear();
    g_waiting.clear();
    g_walk = true;
  }
  if (g_walk) {
    g_walk = false;
    NoteAll(world);
  }
  for (auto it = g_noted.begin(); it != g_noted.end();) {
    char* unit = UnitById(world, *it);
    it = unit != nullptr && Check(unit, now) ? std::next(it) : g_noted.erase(it);
  }
}

void Reset(char*) {
  g_tags.clear();
  g_techs.Clear();
  g_noted.clear();
  g_waiting.clear();
  g_logLines = 0;
}

bool Number(const std::string& text, double low, double high, float* out) {
  char* end = nullptr;
  const double value = std::strtod(text.c_str(), &end);
  if (text.empty() || end != text.c_str() + text.size() || !(value >= low) || value > high) {
    return false;
  }
  *out = static_cast<float>(value);
  return true;
}

const char* Attribute(const char* node, const char* name) {
  const void* text = nullptr;
  return kXmlAttribute(node, name, &text) && text != nullptr ? kXmlText(text) : nullptr;
}

bool __cdecl ReadTag(void*, const char* node, char* proto) {
  Ability ability;
  const wchar_t* text = Field<const wchar_t*>(node, 0x14);
  std::string heal;
  for (const wchar_t* c = text; c != nullptr && *c != L'\0'; ++c) {
    if (!std::iswspace(*c)) {
      heal += static_cast<char>(*c);
    }
  }
  const char* below = Attribute(node, "below");
  const char* cooldown = Attribute(node, "cooldown");
  const char* active = Attribute(node, "active");
  float seconds = ability.cooldownMs / 1000.0f;
  if ((below != nullptr && !Number(below, 0.0, 1.0, &ability.below)) ||
      (cooldown != nullptr && !Number(cooldown, 0.0, 86400.0, &seconds)) ||
      (!heal.empty() && !Number(heal, 0.0, 1.0, &ability.heal)) || !(ability.heal > ability.below)) {
    uhc::Log(L"lowHitpointHeal: proto %hs: expected <LowHitpointHeal below=\"share\" cooldown=\"seconds\">share</LowHitpointHeal>, "
             L"shares from 0 to 1, the text above \"below\", 0 to 86400 seconds; the tag is ignored",
             ProtoName(proto));
    return true;
  }
  ability.cooldownMs = static_cast<std::uint32_t>(static_cast<double>(seconds) * 1000.0 + 0.5);
  ability.active = active == nullptr || std::string(active) != "0";
  g_tags[Field<std::int32_t>(proto, 8)] = ability;
  if (g_log) {
    uhc::Log(L"lowHitpointHeal: proto %hs heals to %g %% below %g %% of its hit points, every %g s at most%ls", ProtoName(proto),
             static_cast<double>(ability.heal * 100.0f), static_cast<double>(ability.below * 100.0f),
             static_cast<double>(seconds), ability.active ? L"" : L", off until a tech turns it on");
  }
  return true;
}

void ChangeByTech(char* proto, const char* base, float amount, std::uint8_t relativity, bool unapply) {
  const auto tag = g_tags.find(Field<std::int32_t>(base, 8));
  const bool on = g_techs.Change(proto, tag != g_tags.end() && tag->second.active, amount, relativity, unapply);
  g_walk = true;
  if (LogLine()) {
    uhc::Log(L"lowHitpointHeal: a tech turns it %ls for a player's %hs", on ? L"on" : L"off", ProtoName(proto));
  }
}

}  // namespace

namespace uhc {

Outcome ApplyLowHitpointHeal(const Config& config) {
  const Config::Args* args = config.First("lowHitpointHeal");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") != 0) {
      Log(L"lowHitpointHeal: unexpected argument %hs (only \"log\"); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
    g_log = true;
  }
  // An earlier key may already have written the add-HP hook: its bytes are then ours.
  const Site* addEntry = OverhealAddHookInstalled() ? &sites::kHpSetter : &sites::kOverhealAddEntry;
  if (!VerifyAll("lowHitpointHeal", {addEntry, &sites::kHpSetter, &sites::kMaxHitpointsGetter, &sites::kUnitAliveSlot,
                                     &sites::kIsBuilt, &sites::kKnockoutTest, &sites::kXmlAttribute, &sites::kXmlText,
                                     &sites::kEffectValueApply}) ||
      !OnDatabaseLoad(&Reset) || !AddProtoTagHandler("LowHitpointHeal", &ReadTag) ||
      !AddTechSubtype("LowHitpointHeal", &ChangeByTech) || !AddHpLossObserver(&HpLoss) || !InstallOverhealAddHook() ||
      !AddWorldTick(&Tick)) {
    return Outcome::kFailed;
  }
  Log(L"lowHitpointHeal: units with <LowHitpointHeal> heal when their hit points get low (Data subtype "
      L"LowHitpointHeal; multiplayer unverified)");
  return Outcome::kApplied;
}

}  // namespace uhc
```

## detonationDeath

Contract: [detonationDeath](../porting-to-another-dll.md#detonationdeath).

Besides the core helpers, it needs: [`deathobservers.h`](helpers.md#death-observers), [`hploss.h`](helpers.md#hit-point-losses), [`prototags.h`](helpers.md#proto-tags), [`unittypes.h`](helpers.md#extra-abstract-unit-types), [`worldtick.h`](helpers.md#world-tick).

Sites: `MaxHitpointsGetter` `0x480408` (38 B), `HpSetter` `0x4820A1` (34 B), `OverhealAddEntry` `0x4823A3` (10 B), `DetonationTakeDamageHp` `0x49B822` (5 B), `KillQueueAsk` `0x4B4DC2` (8 B), `KnockoutTest` `0x4B51CB` (32 B), `DetonationAreaHead` `0x4C9D89` (10 B), `TerrainImpact` `0x4CB11C` (21 B), `ImpactEffectByName` `0x58F017` (12 B), `DeleteCommandRegister` `0x7CCF89` (3 B), `DeleteCommandFlags` `0x7CD002` (12 B), `DeleteSetHpCall` `0x7CD0CF` (5 B), `DeleteKillCall` `0x7CD0DC` (5 B), `UnitAliveSlot` `0xB9355C` (4 B).

### src/features/detonation.cpp

```cpp
// detonationDeath: <DetonationProtoAction>Name</DetonationProtoAction> in a proto fires that action around
// the unit when it dies.
//
// Every death goes through one queue: TakeDamage, a lifespan, a delete and the rest ask 0x4B4DC2, and the
// queue's drain 0x493D46 calls the kill handler 0x4B4F70 for each, from a single call, 0x493D8F. The key
// observes that call through the shared wrapper (deathobservers.h). Before the stock handler runs, the unit still exists, so the stock area damage
// 0x4C9D89 gets it as the attacker, in the same call the game makes for a unit that hits around
// itself (0x6A4A6B). Units that die from the blast join the queue, and the drain reads its count again,
// so a chain runs one by one and does not recurse.
//
// The action is the player's copy, so a tech that changes its damage counts. The names are read once and
// are the same for every player.
//
// The three other tags (the names of another edition of the game):
// - <DetonationCommand>Name</DetonationCommand>: the unit detonates when it is deleted. The modder gives
//   the proto a command of that name wired to the console command uiDeleteSelectedUnit (the stock Delete
//   does the same), so the button and the Delete key both send the synced delete command (type 7),
//   whose executor FUN_007CCF7F sets the unit's HP to 0 through 0x4820A1 (flag 1) for most protos, or
//   asks the kill queue with flags 1 0 0 for a proto with flag 0Dh. The two calls are wrapped: the first
//   fires the blast before the setter, the second marks the unit as deleted so the kill handler's wrapper
//   knows the kill is a delete. Without the tag a delete gives no blast.
// - <DetonationHitpointThreshold>Ratio</DetonationHitpointThreshold>: when a loss of HP leaves the unit
//   at or under that share of its max HP, it detonates by itself: the shared add-HP hook of
//   overhealSources (0x4823A3, which TakeDamage's subtraction 0x49B822 reaches) reports every loss, and
//   the unit's kill is asked from the queue with the combat flags, so the drain fires the blast.
// - <DetonationHitpointDecay>HP per second</DetonationHitpointDecay>: with a threshold, the unit does
//   not die at once but loses that many HP per second of game time from the threshold on, through the
//   HP setter, and detonates when it reaches 0 (or when anything else kills it). Healed back over the
//   threshold, it stops decaying until the next loss. The decaying units are kept by unit ID (the same
//   order on every machine) and forgotten on a new game and a data load; a saved game does not keep them.
//
// Which deaths. A unit whose proto has KnockoutDeath (proto flag 123, [proto+50h] byte 0Fh bit 3) is knocked out by
// the kill handler, not killed (the test right after its HP setter call, 0x4B51CB): by default it does not detonate;
// <DetonationOnKnockout>1</DetonationOnKnockout> on the proto makes it detonate at each knockout. The trigger Kill
// (trUnitDelete(false)) builds the same delete command (type 7) as the Delete button, through FUN_0082F923, which sets
// bit 3 of the command's flag bits [cmd+58h] (and bit 16); the button's builder FUN_0082F1E3 and the AI's calls of
// FUN_0082F923 (0x724FC2, 0x73E668) leave them clear. The two wrapped calls of the executor are asm hooks that pass
// the command (EDI there): a command with bit 3 is a trigger's kill and detonates like a death, without
// <DetonationCommand>.
//
// The blast on screen: the stock terrain impact FUN_004CB11C, the visual of a shot that lands on the ground
// (a mortar shell, a missed cannon ball), plays the impact effect of a projectile's action ([proj+10h],
// whose [+70h] is the <impacteffect> ID) at a point, with the impact type of the terrain there. The key
// calls it with a record that has only the three fields it reads: the action, [+28h] = 0 (the entry's
// particleSet, not its secondaryParticleSet) and the origin [+64h] = the point (no direction: the stock
// default). By default the action's own <impacteffect>; <DetonationImpactEffect>path</DetonationImpactEffect>
// names another, loaded at the data load as the tactics parser does (FUN_0058F017), and none plays nothing.
// The stock function draws only what the local player sees, and only drawing and sound follow from it.
// A wide unit (obstruction radius [proto+88h] or [proto+8Ch] from 1.5 m: a building, a ship) gets the effect
// at a grid of points over its footprint, about one every 3 m and at most 3 x 3, so the whole building
// bursts; a smaller unit gets it once, at its position.
//
// The victims. The area damage draws nothing on them: each one goes through TakeDamage 0x49B3D9 with no
// impact (its last argument -2), which plays their flinch and, unless the flag argument is set, their hit
// and pain sounds. The key sets that flag, so the only explosion seen and heard is the one on the unit
// that dies; the damage does not read the flag.
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <map>
#include <set>
#include <string>
#include <unordered_map>

#include "../deathobservers.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../hploss.h"
#include "../log.h"
#include "../patch.h"
#include "../prototags.h"
#include "../unittypes.h"
#include "../worldtick.h"

namespace {

constexpr std::size_t kUnitState = 4;       // bit array; +8h its size in bits
constexpr std::size_t kUnitId = 0x10;
constexpr std::size_t kUnitPosition = 0x14;
constexpr std::size_t kUnitProto = 0x5C;
constexpr std::size_t kProtoId = 8;
constexpr std::size_t kProtoActions = 0x44;  // the action set
constexpr std::size_t kActionList = 0x1C;    // in the set: the array of actions, its count at +20h
constexpr std::size_t kActionId = 4;
constexpr std::size_t kActionNames = 0x1FD8; // in the database: the names by action ID, the count at +1FDCh
constexpr std::uint32_t kDeadBit = 11;       // the kill handler returns at once when it is set
constexpr std::uint32_t kZeroVector = 0x00CF0618;
constexpr std::size_t kUnitForward = 0x20;        // the unit's forward vector; +2Ch up, +38h right
constexpr std::size_t kUnitRight = 0x38;
constexpr std::size_t kProtoObstructionX = 0x88;  // <ObstructionRadiusX> (handler 0x5F5972), half the width
constexpr std::size_t kProtoObstructionZ = 0x8C;  // <ObstructionRadiusZ> (handler 0x5F59C8)
constexpr float kBlastWideRadius = 1.5f;          // from this obstruction radius on, the blast covers the footprint
constexpr float kBlastSpacing = 3.0f;             // metres between two of its points, about one impact effect
constexpr int kBlastMaxPerSide = 3;
constexpr int kMaxLogLines = 200;

using AreaFn = void(__thiscall*)(const char* world, std::int32_t unit, char* action, const void* point, float multiplier,
                                 std::int32_t a, std::int32_t b, std::int32_t c, std::int32_t* hit, std::uint32_t flag,
                                 const void* offset);
const auto kArea = reinterpret_cast<AreaFn>(0x004C9D89);
using KillAskFn = void(__thiscall*)(char* unit, std::int32_t a, std::int32_t b, std::int32_t c);
const auto kKillAsk = reinterpret_cast<KillAskFn>(0x004B4DC2);
using SetHpFn = void(__thiscall*)(char* unit, float value, std::int32_t flag);
const auto kSetHp = reinterpret_cast<SetHpFn>(0x004820A1);
using MaxHpFn = float(__thiscall*)(const char* unit);
const auto kMaxHp = reinterpret_cast<MaxHpFn>(0x00480408);
using IsAliveFn = bool(__thiscall*)(const char* unit);
using TerrainImpactFn = void(__thiscall*)(const void* projectile, const float* point);
const auto kTerrainImpact = reinterpret_cast<TerrainImpactFn>(0x004CB11C);
using EffectByNameFn = std::int32_t(__thiscall*)(void* manager, const void* name);
const auto kEffectByName = reinterpret_cast<EffectByNameFn>(0x0058F017);
constexpr std::size_t kActionImpactEffect = 0x70;  // the <impacteffect> ID, -1 for none
constexpr std::size_t kActionFlags = 0x64;  // the action's flag bits; bit 0 is <active>, which ActionEnable sets per player
constexpr std::size_t kGameEffects = 0xBB8;        // the impact effect manager
constexpr std::uint32_t kDeleteSetHpCall = 0x007CD0CF;
constexpr std::uint32_t kDeleteKillCall = 0x007CD0DC;
constexpr std::size_t kUnitContainer = 0x6C;  // -1 when the unit is not inside another
constexpr std::size_t kProtoFlags = 0x50;     // bit array; +54h its size in bits
constexpr std::uint32_t kKnockoutFlag = 123;  // KnockoutDeath, set by the proto parser at 0x5FCEBE
constexpr std::size_t kCommandFlags = 0x58;   // in a command: bit array; +5Ch its size in bits
constexpr std::uint32_t kTriggerCommandBit = 3;  // set only by trUnitDelete's builder FUN_0082F923

struct Detonation {
  std::wstring name;
  std::int32_t action = -2;  // -2: not looked up yet, -1: the proto has no action of that name
  std::wstring command;      // <DetonationCommand>: the proto command that detonates (a delete)
  float threshold = -1.0f;   // <DetonationHitpointThreshold>: the HP ratio that detonates by itself
  float decay = -1.0f;       // <DetonationHitpointDecay>: HP lost per second under the threshold
  std::int32_t effect = -2;  // <DetonationImpactEffect>: -2 the action's own, -1 none, else the effect's ID
  bool onKnockout = false;   // <DetonationOnKnockout>: a KnockoutDeath unit detonates when knocked out
};

enum class Cause { kDeath, kDelete, kTriggerKill };

std::unordered_map<std::int32_t, Detonation> g_protos;  // by proto ID; the map's shape is fixed after the load
bool g_log = false;
int g_logLines = 0;

struct Decay {
  float perSecond;
  std::uint32_t lastMs;  // game time of the last step applied
};
std::set<std::int32_t> g_deleting;    // unit IDs the delete executor sent to the kill queue
std::set<std::int32_t> g_triggerKills;  // the same for a trigger's Kill
std::set<std::int32_t> g_asked;       // unit IDs whose kill the threshold asked, until the handler runs
std::map<std::int32_t, Decay> g_decay;  // by unit ID
const char* g_world = nullptr;
std::uint32_t g_lastTime = 0;
std::uint32_t g_lastStep = 0;

bool IsAlive(const char* unit) { return (*reinterpret_cast<IsAliveFn const* const*>(unit))[0xA4 / 4](unit); }

const char* World() {
  const char* game = *reinterpret_cast<const char* const*>(0x00C66234);
  return game == nullptr ? nullptr : *reinterpret_cast<const char* const*>(game + 0x13C);
}

char* UnitById(const char* world, std::int32_t id) {
  if (id < 0 || (id & 0x3FFFF) >= *reinterpret_cast<const std::int32_t*>(world + 0x10)) {
    return nullptr;
  }
  char* unit = (*reinterpret_cast<char* const* const*>(world + 0x0C))[id & 0x3FFFF];
  return unit != nullptr && *reinterpret_cast<const std::int32_t*>(unit + 0x10) == id ? unit : nullptr;
}

void Forget(char*) {
  g_deleting.clear();
  g_triggerKills.clear();
  g_asked.clear();
  g_decay.clear();
}

bool Bit(const char* owner, std::size_t array, std::uint32_t bit) {
  const auto* bits = *reinterpret_cast<const std::uint8_t* const*>(owner + array);
  const std::uint32_t size = *reinterpret_cast<const std::uint32_t*>(owner + array + 4);
  return bits != nullptr && bit < size && (bits[bit / 8] & (1u << (bit % 8))) != 0;
}

const char* Game() { return *reinterpret_cast<const char* const*>(0x00C66234); }

// Whether the player's copy of the action is active: <active>0</active> in the tactics file turns it off for
// every player, and a tech's Data effect of subtype ActionEnable turns it on for its player only (the same bit
// unitresource.cpp reads). An inactive action does not detonate, so one civ's tech can give a shared proto its blast.
bool Active(const char* action) {
  const auto* flags = *reinterpret_cast<const std::uint8_t* const*>(action + kActionFlags);
  return flags == nullptr || (flags[0] & 1) != 0;
}

// The action of the player's copy with that name, by its ID in the database's list of names.
char* FindAction(const char* proto, Detonation& detonation) {
  const char* game = Game();
  const char* db = *reinterpret_cast<const char* const*>(game + 0x140);
  const char* set = *reinterpret_cast<const char* const*>(proto + kProtoActions);
  if (set == nullptr) {
    return nullptr;
  }
  const auto* names = *reinterpret_cast<const wchar_t* const* const*>(db + kActionNames);
  const std::int32_t nameCount = *reinterpret_cast<const std::int32_t*>(db + kActionNames + 4);
  char* const* actions = *reinterpret_cast<char* const* const*>(set + kActionList);
  const std::int32_t count = *reinterpret_cast<const std::int32_t*>(set + kActionList + 4);
  for (std::int32_t i = 0; i < count; ++i) {
    const std::int32_t id = *reinterpret_cast<const std::int32_t*>(actions[i] + kActionId);
    if (detonation.action >= 0) {
      if (id == detonation.action) {
        return actions[i];
      }
      continue;
    }
    if (id >= 0 && id < nameCount && names[id] != nullptr && _wcsicmp(names[id], detonation.name.c_str()) == 0) {
      detonation.action = id;
      return actions[i];
    }
  }
  if (detonation.action == -2) {
    detonation.action = -1;
    uhc::Log(L"detonationDeath: proto %d has no action %ls", *reinterpret_cast<const std::int32_t*>(proto + kProtoId),
             detonation.name.c_str());
  }
  return nullptr;
}

bool __cdecl ReadDetonation(void*, const char* node, char* proto) {
  const wchar_t* text = *reinterpret_cast<const wchar_t* const*>(node + 0x14);
  const std::int32_t id = *reinterpret_cast<const std::int32_t*>(proto + kProtoId);
  if (text == nullptr || text[0] == L'\0') {
    uhc::Log(L"detonationDeath: proto %d: <DetonationProtoAction> names no action, ignored", id);
    return true;
  }
  g_protos[id].name = text;
  if (g_log) {
    uhc::Log(L"detonationDeath: proto %d fires %ls", id, text);
  }
  return true;
}

const wchar_t* NodeText(const char* node) { return *reinterpret_cast<const wchar_t* const*>(node + 0x14); }

bool __cdecl ReadCommand(void*, const char* node, char* proto) {
  const wchar_t* text = NodeText(node);
  const std::int32_t id = *reinterpret_cast<const std::int32_t*>(proto + kProtoId);
  if (text == nullptr || text[0] == L'\0') {
    uhc::Log(L"detonationDeath: proto %d: <DetonationCommand> names no command, ignored", id);
    return true;
  }
  g_protos[id].command = text;
  if (g_log) {
    uhc::Log(L"detonationDeath: proto %d detonates on its command %ls (a delete)", id, text);
  }
  return true;
}

bool ReadRatio(const char* node, char* proto, const wchar_t* tag, float* out, float low, float high) {
  const wchar_t* text = NodeText(node);
  const std::int32_t id = *reinterpret_cast<const std::int32_t*>(proto + kProtoId);
  wchar_t* end = nullptr;
  const double value = text == nullptr ? -1.0 : std::wcstod(text, &end);
  if (text == nullptr || end == text || !(value >= low) || !(value <= high)) {
    uhc::Log(L"detonationDeath: proto %d: <%ls> needs a number from %g to %g, ignored", id, tag, static_cast<double>(low),
             static_cast<double>(high));
    return true;
  }
  *out = static_cast<float>(value);
  return true;
}

bool __cdecl ReadImpactEffect(void*, const char* node, char* proto) {
  const wchar_t* text = NodeText(node);
  const std::int32_t id = *reinterpret_cast<const std::int32_t*>(proto + kProtoId);
  if (text == nullptr || text[0] == L'\0') {
    uhc::Log(L"detonationDeath: proto %d: <DetonationImpactEffect> names no effect, ignored", id);
    return true;
  }
  if (_wcsicmp(text, L"none") == 0) {
    g_protos[id].effect = -1;
    if (g_log) {
      uhc::Log(L"detonationDeath: proto %d: its blast plays no impact effect", id);
    }
    return true;
  }
  char* game = *reinterpret_cast<char* const*>(0x00C66234);
  void* manager = game == nullptr ? nullptr : *reinterpret_cast<void* const*>(game + kGameEffects);
  const std::int32_t effect = manager == nullptr ? -1 : kEffectByName(manager, node + 0x14);
  if (effect < 0) {
    uhc::Log(L"detonationDeath: proto %d: <DetonationImpactEffect> %ls is not an impact effect, ignored", id, text);
    return true;
  }
  g_protos[id].effect = effect;
  if (g_log) {
    uhc::Log(L"detonationDeath: proto %d: its blast plays the impact effect %ls (%d)", id, text, effect);
  }
  return true;
}

bool __cdecl ReadOnKnockout(void*, const char* node, char* proto) {
  const wchar_t* text = NodeText(node);
  const std::int32_t id = *reinterpret_cast<const std::int32_t*>(proto + kProtoId);
  const bool on = text == nullptr || text[0] == L'\0' || _wcsicmp(text, L"1") == 0 || _wcsicmp(text, L"true") == 0;
  if (!on && !(_wcsicmp(text, L"0") == 0 || _wcsicmp(text, L"false") == 0)) {
    uhc::Log(L"detonationDeath: proto %d: <DetonationOnKnockout> needs 1 or 0, ignored", id);
    return true;
  }
  g_protos[id].onKnockout = on;
  if (g_log) {
    uhc::Log(L"detonationDeath: proto %d %ls when knocked out", id, on ? L"detonates" : L"does not detonate");
  }
  return true;
}

bool __cdecl ReadThreshold(void*, const char* node, char* proto) {
  const std::int32_t id = *reinterpret_cast<const std::int32_t*>(proto + kProtoId);
  float value = -1.0f;
  ReadRatio(node, proto, L"DetonationHitpointThreshold", &value, 0.0f, 1.0f);
  if (value >= 0.0f) {
    g_protos[id].threshold = value;
    if (g_log) {
      uhc::Log(L"detonationDeath: proto %d detonates at %.0f %% of its hit points", id, static_cast<double>(value * 100.0f));
    }
  }
  return true;
}

bool __cdecl ReadDecay(void*, const char* node, char* proto) {
  const std::int32_t id = *reinterpret_cast<const std::int32_t*>(proto + kProtoId);
  float value = -1.0f;
  ReadRatio(node, proto, L"DetonationHitpointDecay", &value, 0.0f, 1.0e6f);
  if (value >= 0.0f) {
    g_protos[id].decay = value;
    if (g_log) {
      uhc::Log(L"detonationDeath: proto %d loses %.2f hit points a second under its threshold", id,
               static_cast<double>(value));
    }
  }
  return true;
}

// The points the blast is drawn at: the unit's position, or for a wide unit (a building, a ship) a grid over its
// obstruction, one point every kBlastSpacing metres or so along each side, at most kBlastMaxPerSide per side.
struct BlastPoints {
  float points[kBlastMaxPerSide * kBlastMaxPerSide][3];
  int count = 0;
};

int PerSide(float radius) {
  if (!(radius >= kBlastWideRadius)) {
    return 1;
  }
  const int n = static_cast<int>(2.0f * radius / kBlastSpacing + 0.5f);
  return n < 2 ? 2 : n > kBlastMaxPerSide ? kBlastMaxPerSide : n;
}

BlastPoints BlastPointsOf(const char* unit, const float* centre) {
  BlastPoints out;
  const char* proto = *reinterpret_cast<const char* const*>(unit + kUnitProto);
  const float rx = *reinterpret_cast<const float*>(proto + kProtoObstructionX);
  const float rz = *reinterpret_cast<const float*>(proto + kProtoObstructionZ);
  const int nx = rx >= kBlastWideRadius || rz >= kBlastWideRadius ? PerSide(rx) : 1;
  const int nz = rx >= kBlastWideRadius || rz >= kBlastWideRadius ? PerSide(rz) : 1;
  const auto* forward = reinterpret_cast<const float*>(unit + kUnitForward);
  const auto* right = reinterpret_cast<const float*>(unit + kUnitRight);
  for (int i = 0; i < nx; ++i) {
    // From -0.75 to +0.75 of the half side: inside the footprint, clear of its edge.
    const float ox = nx == 1 ? 0.0f : (2.0f * (static_cast<float>(i) + 0.5f) / static_cast<float>(nx) - 1.0f) * rx * 0.75f;
    for (int k = 0; k < nz; ++k) {
      const float oz = nz == 1 ? 0.0f : (2.0f * (static_cast<float>(k) + 0.5f) / static_cast<float>(nz) - 1.0f) * rz * 0.75f;
      float* p = out.points[out.count++];
      for (int c = 0; c < 3; ++c) {
        p[c] = centre[c] + right[c] * ox + forward[c] * oz;
      }
      p[1] = centre[1];
    }
  }
  return out;
}

// The blast on screen, as a shot landing on the ground at each point (FUN_004CB11C).
void ShowBlast(const char* action, std::int32_t effect, const BlastPoints& blast) {
  if (effect == -1) {
    return;
  }
  alignas(4) char custom[kActionImpactEffect + 4] = {};
  if (effect >= 0) {
    *reinterpret_cast<std::int32_t*>(custom + kActionImpactEffect) = effect;
    action = custom;
  } else if (*reinterpret_cast<const std::int32_t*>(action + kActionImpactEffect) < 0) {
    return;  // the action has no <impacteffect>
  }
  for (int i = 0; i < blast.count; ++i) {
    alignas(4) char projectile[0x70] = {};
    *reinterpret_cast<const char**>(projectile + 0x10) = action;
    std::memcpy(projectile + 0x64, blast.points[i], 3 * sizeof(float));
    kTerrainImpact(projectile, blast.points[i]);
  }
}

void Detonate(char* unit, std::uint32_t a, std::uint32_t b, std::uint32_t c, Cause cause) {
  const bool deleted = cause == Cause::kDelete;
  const char* proto = *reinterpret_cast<const char* const*>(unit + kUnitProto);
  if (proto == nullptr) {
    return;
  }
  const std::int32_t protoId = *reinterpret_cast<const std::int32_t*>(proto + kProtoId);
  const auto found = g_protos.find(protoId);
  if (found == g_protos.end() || found->second.action == -1 || Bit(unit, kUnitState, kDeadBit)) {
    return;
  }
  if (deleted && found->second.command.empty()) {
    if (g_log && g_logLines < kMaxLogLines) {
      ++g_logLines;
      uhc::Log(L"detonationDeath: unit %d, proto %d: deleted without a DetonationCommand, no blast",
               *reinterpret_cast<std::int32_t*>(unit + kUnitId), protoId);
    }
    return;
  }
  if (!deleted && !found->second.onKnockout && Bit(proto, kProtoFlags, kKnockoutFlag)) {
    if (g_log && g_logLines < kMaxLogLines) {
      ++g_logLines;
      uhc::Log(L"detonationDeath: unit %d, proto %d: knocked out (KnockoutDeath), no blast",
               *reinterpret_cast<std::int32_t*>(unit + kUnitId), protoId);
    }
    return;
  }
  const char* game = Game();
  const char* world = game == nullptr ? nullptr : *reinterpret_cast<const char* const*>(game + 0x13C);
  if (world == nullptr) {
    return;
  }
  char* action = FindAction(proto, found->second);
  if (action == nullptr) {
    return;
  }
  if (!Active(action)) {
    if (g_log && g_logLines < kMaxLogLines) {
      ++g_logLines;
      uhc::Log(L"detonationDeath: unit %d, proto %d: its action %ls is not active for its player, no blast",
               *reinterpret_cast<std::int32_t*>(unit + kUnitId), protoId, found->second.name.c_str());
    }
    return;
  }
  const auto* position = reinterpret_cast<const float*>(unit + kUnitPosition);
  const float point[3] = {position[0], position[1], position[2]};  // the unit may move or go in the blast
  const BlastPoints blast = BlastPointsOf(unit, point);
  std::int32_t hit = 0;
  // The flag argument goes to each victim's TakeDamage (0x49B3D9), whose only use of it is to skip the hit and
  // pain sounds of the sound manager [world+950h] (0x484136 with 3 and 2, 0x49BC87): set, the victims stay
  // silent and only the blast on the dying unit is heard. The damage does not read it.
  kArea(world, *reinterpret_cast<const std::int32_t*>(unit + kUnitId), action, point, 1.0f, 0, 0, -1, &hit, 1,
        reinterpret_cast<const void*>(kZeroVector));
  ShowBlast(action, found->second.effect, blast);
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    uhc::Log(L"detonationDeath: unit %d, proto %d, at %.1f, %.1f, kill flags %u %u %u%ls; blast drawn at %d point%ls",
             *reinterpret_cast<std::int32_t*>(unit + kUnitId), protoId, static_cast<double>(position[0]),
             static_cast<double>(position[2]), a & 0xFF, b & 0xFF, c & 0xFF,
             deleted ? L" (a delete)" : cause == Cause::kTriggerKill ? L" (a trigger's Kill)" : L"", blast.count,
             blast.count == 1 ? L"" : L"s over its footprint");
  }
}

// Before the drain's call of the kill handler (the shared death observer).
void Kill(char* unit, std::uint32_t a, std::uint32_t b, std::uint32_t c) {
  const std::int32_t id = *reinterpret_cast<const std::int32_t*>(unit + kUnitId);
  const bool deleted = g_deleting.erase(id) > 0;
  const bool trigger = g_triggerKills.erase(id) > 0;
  g_asked.erase(id);
  g_decay.erase(id);
  Detonate(unit, a, b, c, deleted ? Cause::kDelete : trigger ? Cause::kTriggerKill : Cause::kDeath);
}

bool FromTrigger(const char* command) {
  return command != nullptr && Bit(command, kCommandFlags, kTriggerCommandBit);
}

// The threshold: from the shared add-HP hook, for every loss, before it is applied.
void HpLoss(const char* unit, float amount) {
  const char* proto = *reinterpret_cast<const char* const*>(unit + kUnitProto);
  if (proto == nullptr || g_protos.empty()) {
    return;
  }
  const auto found = g_protos.find(*reinterpret_cast<const std::int32_t*>(proto + kProtoId));
  if (found == g_protos.end() || found->second.threshold < 0.0f || found->second.action == -1) {
    return;
  }
  const std::int32_t id = *reinterpret_cast<const std::int32_t*>(unit + kUnitId);
  if (Bit(unit, kUnitState, kDeadBit) || !IsAlive(unit) ||
      *reinterpret_cast<const std::int32_t*>(unit + kUnitContainer) >= 0 || g_asked.count(id) != 0) {
    return;
  }
  const float after = *reinterpret_cast<const float*>(unit + 0x64) + amount;
  const float max = kMaxHp(unit);
  if (after < 1e-6f || !(max > 0.0f) || after / max > found->second.threshold) {
    return;  // the killing blow's own path, or still above the threshold
  }
  const char* action = FindAction(proto, found->second);
  if (action == nullptr || !Active(action)) {
    return;  // no blast for this player: the unit takes its losses as any other
  }
  if (found->second.decay > 0.0f) {
    const char* world = World();
    if (world == nullptr || g_decay.count(id) != 0) {
      return;
    }
    g_decay[id] = Decay{found->second.decay, *reinterpret_cast<const std::uint32_t*>(world + 0x108)};
    if (g_log && g_logLines < kMaxLogLines) {
      ++g_logLines;
      uhc::Log(L"detonationDeath: unit %d, proto %d: HP %.1f of %.1f (%.0f %%) under the threshold %.0f %%: loses %.2f HP a "
               L"second from here",
               id, found->first, static_cast<double>(after), static_cast<double>(max),
               static_cast<double>(after / max * 100.0f), static_cast<double>(found->second.threshold * 100.0f),
               static_cast<double>(found->second.decay));
    }
    return;
  }
  g_asked.insert(id);
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    uhc::Log(L"detonationDeath: unit %d, proto %d: HP %.1f of %.1f (%.0f %%) under the threshold %.0f %%: kill queued", id,
             found->first, static_cast<double>(after), static_cast<double>(max),
             static_cast<double>(after / max * 100.0f), static_cast<double>(found->second.threshold * 100.0f));
  }
  kKillAsk(const_cast<char*>(unit), 0, 0, 0);
}

// The decay: after each world update of the game world, by game time; a new game forgets every unit.
void Tick(char* world, std::int32_t) {
  if (world != World()) {
    return;
  }
  const std::uint32_t now = *reinterpret_cast<const std::uint32_t*>(world + 0x108);
  const std::uint32_t step = *reinterpret_cast<const std::uint32_t*>(world + 0xF8);
  const bool sameGame = world == g_world && now >= g_lastTime && step - g_lastStep <= 1;
  if (!sameGame) {
    Forget(nullptr);
    g_world = world;
  }
  g_lastTime = now;
  g_lastStep = step;
  for (auto it = g_decay.begin(); it != g_decay.end();) {
    char* unit = UnitById(world, it->first);
    if (unit == nullptr || !IsAlive(unit) || Bit(unit, kUnitState, kDeadBit)) {
      it = g_decay.erase(it);
      continue;
    }
    const char* proto = *reinterpret_cast<const char* const*>(unit + kUnitProto);
    const auto found = proto == nullptr ? g_protos.end() : g_protos.find(*reinterpret_cast<const std::int32_t*>(proto + kProtoId));
    const float hp = *reinterpret_cast<const float*>(unit + 0x64);
    const float max = kMaxHp(unit);
    if (found == g_protos.end() || found->second.threshold < 0.0f || !(max > 0.0f) || hp / max > found->second.threshold) {
      if (g_log && g_logLines < kMaxLogLines && found != g_protos.end()) {
        ++g_logLines;
        uhc::Log(L"detonationDeath: unit %d is back over its threshold (HP %.1f): the decay stops", it->first,
                 static_cast<double>(hp));
      }
      it = g_decay.erase(it);
      continue;
    }
    const std::uint32_t elapsed = now - it->second.lastMs;
    it->second.lastMs = now;
    if (elapsed == 0) {
      ++it;
      continue;
    }
    const float value = hp - it->second.perSecond * static_cast<float>(elapsed) * 0.001f;
    if (value < 1e-6f) {
      if (g_log && g_logLines < kMaxLogLines) {
        ++g_logLines;
        uhc::Log(L"detonationDeath: unit %d decayed to 0: kill queued", it->first);
      }
      g_asked.insert(it->first);
      it = g_decay.erase(it);
      kKillAsk(unit, 0, 0, 0);
      continue;
    }
    kSetHp(unit, value, 0);
    ++it;
  }
}

}  // namespace

// The asm hooks (hooks/detonation_hooks.asm) in place of the delete executor's two calls, with the command.
// Before the HP setter (a proto without flag 0Dh): the blast first, while the unit is whole.
extern "C" void __stdcall UhcDetonationDeleteSetHp(char* unit, const char* command) {
  Detonate(unit, 1, 0, 0, FromTrigger(command) ? Cause::kTriggerKill : Cause::kDelete);
}

// Before the ask of the kill queue (a proto with flag 0Dh): the kill handler's observer then knows the cause.
extern "C" void __stdcall UhcDetonationDeleteKill(char* unit, const char* command) {
  const std::int32_t id = *reinterpret_cast<const std::int32_t*>(unit + kUnitId);
  (FromTrigger(command) ? g_triggerKills : g_deleting).insert(id);
}

extern "C" void UhcDetonationSetHpHook();
extern "C" void UhcDetonationKillAskHook();

namespace uhc {

Outcome ApplyDetonationDeath(const Config& config) {
  const Config::Args* args = config.First("detonationDeath");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") != 0) {
      Log(L"detonationDeath: unknown option %hs; feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
    g_log = true;
  }
  // overhealSources or overhealDecay may already have written the add-HP hook: its bytes are then ours.
  const Site* addEntry = OverhealAddHookInstalled() ? &sites::kHpSetter : &sites::kOverhealAddEntry;
  if (!VerifyAll("detonationDeath", {&sites::kDetonationAreaHead, addEntry, &sites::kHpSetter,
                                     &sites::kMaxHitpointsGetter, &sites::kUnitAliveSlot, &sites::kKillQueueAsk,
                                     &sites::kDeleteSetHpCall, &sites::kDeleteKillCall, &sites::kDetonationTakeDamageHp,
                                     &sites::kTerrainImpact, &sites::kImpactEffectByName,
                                     &sites::kDeleteCommandRegister, &sites::kDeleteCommandFlags,
                                     &sites::kKnockoutTest}) ||
      !AddProtoTagHandler("DetonationProtoAction", &ReadDetonation) ||
      !AddProtoTagHandler("DetonationCommand", &ReadCommand) ||
      !AddProtoTagHandler("DetonationHitpointThreshold", &ReadThreshold) ||
      !AddProtoTagHandler("DetonationHitpointDecay", &ReadDecay) ||
      !AddProtoTagHandler("DetonationImpactEffect", &ReadImpactEffect) ||
      !AddProtoTagHandler("DetonationOnKnockout", &ReadOnKnockout) || !OnDatabaseLoad(&Forget) ||
      !AddDeathObserver(&Kill) ||
      !WriteCall(kDeleteSetHpCall, reinterpret_cast<const void*>(&UhcDetonationSetHpHook)) ||
      !WriteCall(kDeleteKillCall, reinterpret_cast<const void*>(&UhcDetonationKillAskHook)) || !InstallOverhealAddHook() ||
      !AddHpLossObserver(&HpLoss) || !AddWorldTick(&Tick)) {
    return Outcome::kFailed;
  }
  Log(L"detonationDeath: the proto tags DetonationProtoAction, DetonationCommand, DetonationHitpointThreshold, "
      L"DetonationHitpointDecay, DetonationImpactEffect and DetonationOnKnockout are on (multiplayer unverified)");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/detonation_hooks.asm

```asm
; detonationDeath (src/features/detonation.cpp): the delete command's executor FUN_007CCF7F calls the HP setter (0x7CD0CF)
; or the kill queue (0x7CD0DC); both calls are rewritten to these hooks, which hand the helper the unit and the command
; (EDI in the executor, from its mov edi,ecx at 0x7CCF8A), then jump to the stock callee with the caller's arguments and
; return address untouched, so it returns to the executor as before.
.686
.model flat, c
option casemap :none

include common.inc

UhcDetonationDeleteSetHp PROTO STDCALL unit:DWORD, command:DWORD
UhcDetonationDeleteKill PROTO STDCALL unit:DWORD, command:DWORD

.data
hpSetter dd 004820A1h    ; thiscall(unit, float, int), ret 8
killAsk  dd 004B4DC2h    ; thiscall(unit, a, b, c), ret 0Ch

.code

; In place of call 4820A1h at 0x7CD0CF: ECX = the unit, [esp+4] = 0.0, [esp+8] = 1, EDI = the command. The helper may
; fire the blast while the unit is whole; ECX is restored for the setter (the stdcall helper keeps EDI, ESI, EBX, EBP).
UhcDetonationSetHpHook PROC
    TRACE_ONCE "detonationDeath delete command, HP setter (0x7CD0CF)"
    push ecx
    push edi
    push ecx
    call UhcDetonationDeleteSetHp
    pop ecx
    jmp hpSetter
UhcDetonationSetHpHook ENDP

; In place of call 4B4DC2h at 0x7CD0DC (a proto with flag 0Dh): ECX = the unit, three flag arguments on the stack,
; EDI = the command. The helper notes whether the kill is a delete or a trigger's Kill for the death observer.
UhcDetonationKillAskHook PROC
    TRACE_ONCE "detonationDeath delete command, kill queue (0x7CD0DC)"
    push ecx
    push edi
    push ecx
    call UhcDetonationDeleteKill
    pop ecx
    jmp killAsk
UhcDetonationKillAskHook ENDP

END
```

## impactBoneFix

Contract: [impactBoneFix](../porting-to-another-dll.md#impactbonefix).

Sites: `BoneFrameGetter` `0x407272` (8 B), `ImpactBoneFrame1` `0x4BE21E` (13 B), `ImpactBoneFrame2` `0x4BE88D` (13 B).

### src/features/impactbones.cpp

```cpp
// impactBoneFix [all] [log]: an impact effect that is a visual (an impacteffect particleSet naming an .xml, as
// cannon.impacteffect's <wood> does) is attached to the dummy bone of the impact point it hit (FUN_004CA908 from
// the impact spawn FUN_0049C1E5), and the visual's attachment update takes the bone's frame from the model
// (FUN_00407272) with its scale. A model exported with its bones scaled by 100 (centimetres, as some mods'
// buildings are) gives the attached effect axes of length 100, and its splinters cover the screen. Particle set
// impacts (<stone>) are placed at the hit point and never read the bone, so only the visual ones break.
//
// The key scales the three axes the getter returns to unit length for the impact dummies (the type the damage
// templates use, [[0D6F678h]]); with "all", for every dummy a visual is attached to. The position is kept.
#include <cmath>
#include <cstdint>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"

extern "C" void UhcImpactBoneFrame1();
extern "C" void UhcImpactBoneFrame2();

namespace {

bool g_allDummies = false;
bool g_log = false;
bool g_loggedScale = false;

constexpr float kTolerance = 0.01f;  // a bone this close to unit length is left as it is

std::int32_t ImpactDummyType() {
  const auto* holder = *reinterpret_cast<const std::int32_t* const*>(0x00D6F678);
  return holder == nullptr ? -1 : *holder;
}

}  // namespace

// Called after a successful FUN_00407272 in the dummy attachment update. frame is ESP after the call; the axes
// are at frame+firstAxis, frame+30h and frame+40h, three floats each.
extern "C" void __stdcall UhcFixDummyAxes(std::int32_t dummyType, char* frame, std::int32_t firstAxis) {
  if (!g_allDummies && dummyType != ImpactDummyType()) {
    return;
  }
  float* axes[3] = {reinterpret_cast<float*>(frame + firstAxis), reinterpret_cast<float*>(frame + 0x30),
                    reinterpret_cast<float*>(frame + 0x40)};
  for (float* axis : axes) {
    const float length = std::sqrt(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]);
    if (!(length > 1e-6f) || std::fabs(length - 1.0f) <= kTolerance) {
      continue;
    }
    if (g_log && !g_loggedScale) {
      g_loggedScale = true;
      uhc::Log(L"impactBoneFix: a dummy bone of type %d had an axis of length %.3f; scaled to 1", dummyType,
               static_cast<double>(length));
    }
    axis[0] /= length;
    axis[1] /= length;
    axis[2] /= length;
  }
}

namespace uhc {

Outcome ApplyImpactBoneFix(const Config& config) {
  const Config::Args* args = config.First("impactBoneFix");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "all") == 0) {
      g_allDummies = true;
    } else if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else {
      Log(L"impactBoneFix: unknown argument '%hs' (expected all, log); not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll("impactBoneFix", {&sites::kImpactBoneFrame1, &sites::kImpactBoneFrame2, &sites::kBoneFrameGetter})) {
    return Outcome::kFailed;
  }
  if (!WriteJmp(sites::kImpactBoneFrame1.va, reinterpret_cast<const void*>(&UhcImpactBoneFrame1), 5) ||
      !WriteJmp(sites::kImpactBoneFrame2.va, reinterpret_cast<const void*>(&UhcImpactBoneFrame2), 5)) {
    return Outcome::kFailed;
  }
  Log(L"impactBoneFix: effects attached to %ls bones get unit-length axes", g_allDummies ? L"any dummy" : L"impact");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/impactbone_hooks.asm

```asm
; Hooks for impactBoneFix (src/features/impactbones.cpp). Each replaces a call of the model's bone frame
; getter FUN_00407272 in the visual's dummy attachment update (5 B), makes that call itself with the
; arguments the stock code pushed, and, when it succeeded, lets UhcFixDummyAxes scale the three axis vectors
; it wrote back to unit length. EAX (the getter's bool), ECX and EDX are kept; the stock test al,al / je
; follows at the continuation. ESP after the call is the frame both paths read the axes from.
.686
.model flat, c
option casemap :none

include common.inc

UhcFixDummyAxes PROTO STDCALL dummyType:DWORD, frame:DWORD, firstAxis:DWORD

.data
boneFrameGetter dd 00407272h
continue1       dd 004BE223h   ; test al,al / je 4E3B3Ah
continue2       dd 004BE892h   ; test al,al / je 4BEA2Bh

.code

; 0x4BE21E: EDI = the dummy type, the axes at [esp+24h], [esp+30h], [esp+40h] after the call.
UhcImpactBoneFrame1 PROC
    TRACE_ONCE "impactBoneFix dummy frame, path 1 (0x4BE21E)"
    call boneFrameGetter
    test al, al
    jz done
    push eax
    push ecx
    push edx
    lea eax, [esp+0Ch]
    push 24h
    push eax
    push edi
    call UhcFixDummyAxes
    pop edx
    pop ecx
    pop eax
done:
    jmp continue1
UhcImpactBoneFrame1 ENDP

; 0x4BE88D: EBX = the dummy type, the axes at [esp+20h], [esp+30h], [esp+40h] after the call.
UhcImpactBoneFrame2 PROC
    TRACE_ONCE "impactBoneFix dummy frame, path 2 (0x4BE88D)"
    call boneFrameGetter
    test al, al
    jz done
    push eax
    push ecx
    push edx
    lea eax, [esp+0Ch]
    push 20h
    push eax
    push ebx
    call UhcFixDummyAxes
    pop edx
    pop ecx
    pop eax
done:
    jmp continue2
UhcImpactBoneFrame2 ENDP

END
```

## customImpactTypes

Contract: [customImpactTypes](../porting-to-another-dll.md#customimpacttypes).

Sites: `StringCompareW` `0x443C10` (7 B), `ImpactSpawn` `0x49C1E5` (12 B), `ImpactSpawnUnit` `0x49D86E` (6 B), `ImpactSpawnTerrain` `0x4CB30D` (6 B), `ImpactTypeNotFound` `0x59F464` (7 B), `ImpactEffectAdd` `0x5FEC74` (24 B), `ImpactEffectWeights` `0x5FEC99` (11 B).

### src/features/impacttypes.cpp

```cpp
// customImpactTypes <Name> [<Name> ...] [log]: impact types beyond the game's 15 (Wood, Stone, Flesh, Animal,
// TerrainGrass, Snow, Dirt, TerrainWater, TerrainDirt, TerrainStone, TerrainSnow, TerrainSand, RoofTile,
// ExitBuilding, Metal; the wchar[32] table at 0xBA4D70, read by FUN_0059F436).
//
// A type name is read in four places, all through FUN_0059F436: a damage template's impacttype (.dmg), a proto's
// <ImpactType>, a terrain type's ImpactType, and the element names of an .impacteffect file. The key makes that
// lookup answer 15 + the name's index for the names given here. An impact effect keeps one list of entries per
// stock type inside its object ([effect + 4 + type * 12], 15 lists, FUN_005FE8CD); the entries of a custom type
// go to a list the DLL keeps for that effect instead, built with the same list add (FUN_00401F74) and the same
// cumulative weights. The spawn FUN_0049C1E5 refuses a type above 14, so at its two calls (the projectile hit and
// the terrain impact) a custom type is played by lending its list to the effect's Metal slot for the stock call,
// which then picks an entry and plays its particle set, sounds and fire as for any type, and giving the slot
// back. Rendering and sound only: nothing here changes the simulation.
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"

extern "C" void UhcImpactTypeNotFoundHook();
extern "C" void UhcImpactEffectAddHook();
extern "C" void UhcImpactEffectWeightsHook();
extern "C" void UhcImpactSpawnUnitHook();
extern "C" void UhcImpactSpawnTerrainHook();

namespace {

constexpr std::int32_t kStockTypes = 15;
constexpr std::int32_t kLentSlot = 14;  // Metal: its list is lent to a custom type for one spawn
constexpr std::size_t kMaxCustom = 64;

// The game's dynamic array of entry pointers, as at [effect + 4 + type * 12].
struct EntryList {
  void** data;
  std::int32_t count;
  std::int32_t capacity;
};

using StringCompare = std::int32_t(__thiscall*)(const void* string, const wchar_t* text, std::int32_t, std::int32_t);
using ListAdd = std::int32_t(__thiscall*)(EntryList* list, void* const* entry);
using Spawn = std::int32_t(__thiscall*)(void* effect, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t,
                                        std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t);
const auto kStringCompare = reinterpret_cast<StringCompare>(0x00443C10);
const auto kListAdd = reinterpret_cast<ListAdd>(0x00401F74);
const auto kSpawn = reinterpret_cast<Spawn>(0x0049C1E5);

std::vector<std::wstring> g_names;
bool g_log = false;
// The custom lists of each impact effect, one per custom name. Data load only; an effect read again (or a
// new one at a freed effect's address) starts from empty lists (g_parsing).
std::map<const void*, std::vector<EntryList>> g_lists;
const void* g_parsing = nullptr;
std::vector<bool> g_loggedSpawn;

}  // namespace

extern "C" std::int32_t __stdcall UhcCustomImpactType(const void* name) {
  for (std::size_t i = 0; i < g_names.size(); ++i) {
    if (kStringCompare(name, g_names[i].c_str(), 0, -1) == 0) {
      return kStockTypes + static_cast<std::int32_t>(i);
    }
  }
  return -1;
}

extern "C" void __stdcall UhcAddCustomImpact(const void* effect, std::int32_t type, void* entry) {
  const std::int32_t index = type - kStockTypes;
  if (index < 0 || index >= static_cast<std::int32_t>(g_names.size())) {
    return;  // cannot happen: only the lookup above makes such types
  }
  std::vector<EntryList>& lists = g_lists[effect];
  if (g_parsing != effect) {
    g_parsing = effect;
    lists.assign(g_names.size(), EntryList{nullptr, 0, 0});  // a new read of this effect
  }
  kListAdd(&lists[static_cast<std::size_t>(index)], &entry);
}

extern "C" void __stdcall UhcFinishImpactEffect(const void* effect) {
  if (g_parsing != effect) {
    g_lists.erase(effect);  // read again with no custom entry
  }
  g_parsing = nullptr;
  const auto found = g_lists.find(effect);
  if (found == g_lists.end()) {
    return;
  }
  // As FUN_005FE8CD does for the stock lists: each entry's weight [+20h] (0 counts as 1) becomes the running sum.
  for (EntryList& list : found->second) {
    std::int32_t sum = 0;
    for (std::int32_t i = 0; i < list.count; ++i) {
      char* entry = static_cast<char*>(list.data[i]);
      if (entry == nullptr) {
        continue;
      }
      std::int32_t& weight = *reinterpret_cast<std::int32_t*>(entry + 0x20);
      sum += weight == 0 ? 1 : weight;
      weight = sum;
    }
  }
}

extern "C" std::int32_t __stdcall UhcSpawnCustomImpact(char* effect, const std::uint32_t* args) {
  const std::int32_t index = static_cast<std::int32_t>(args[3]) - kStockTypes;
  const auto found = g_lists.find(effect);
  if (effect == nullptr || index < 0 || index >= static_cast<std::int32_t>(g_names.size()) ||
      found == g_lists.end() || found->second[static_cast<std::size_t>(index)].count <= 0) {
    return -1;  // as the stock spawn does for a type with no entry
  }
  if (g_log && !g_loggedSpawn[static_cast<std::size_t>(index)]) {
    g_loggedSpawn[static_cast<std::size_t>(index)] = true;
    uhc::Log(L"customImpactTypes: first impact of type %ls (%d)", g_names[static_cast<std::size_t>(index)].c_str(),
             kStockTypes + index);
  }
  EntryList* slot = reinterpret_cast<EntryList*>(effect + 4 + kLentSlot * 12);
  const EntryList saved = *slot;
  *slot = found->second[static_cast<std::size_t>(index)];
  const std::int32_t result =
      kSpawn(effect, args[0], args[1], args[2], kLentSlot, args[4], args[5], args[6], args[7]);
  found->second[static_cast<std::size_t>(index)] = *slot;  // the spawn does not change a list; kept in step anyway
  *slot = saved;
  return result;
}

namespace uhc {

Outcome ApplyCustomImpactTypes(const Config& config) {
  const Config::Args* args = config.First("customImpactTypes");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  static const wchar_t* const kStock[] = {L"Wood",        L"Stone",        L"Flesh",       L"Animal",
                                          L"TerrainGrass", L"Snow",         L"Dirt",        L"TerrainWater",
                                          L"TerrainDirt", L"TerrainStone", L"TerrainSnow", L"TerrainSand",
                                          L"RoofTile",    L"ExitBuilding", L"Metal"};
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
      continue;
    }
    std::wstring name(arg.begin(), arg.end());
    bool clash = name.empty() || name.size() >= 32;
    for (const wchar_t* stock : kStock) {
      clash = clash || _wcsicmp(stock, name.c_str()) == 0;
    }
    for (const std::wstring& other : g_names) {
      clash = clash || _wcsicmp(other.c_str(), name.c_str()) == 0;
    }
    if (clash || g_names.size() >= kMaxCustom) {
      Log(L"customImpactTypes: '%hs' is a stock or repeated name, too long (31 at most) or one too many (%u at most); "
          L"not applied",
          arg.c_str(), static_cast<unsigned>(kMaxCustom));
      g_names.clear();
      return Outcome::kFailed;
    }
    g_names.push_back(name);
  }
  if (g_names.empty()) {
    Log(L"customImpactTypes: no type name given; not applied");
    return Outcome::kFailed;
  }
  g_loggedSpawn.assign(g_names.size(), false);
  if (!VerifyAll("customImpactTypes",
                 {&sites::kImpactTypeNotFound, &sites::kImpactEffectAdd, &sites::kImpactEffectWeights,
                  &sites::kImpactSpawnUnit, &sites::kImpactSpawnTerrain, &sites::kStringCompareW, &sites::kImpactSpawn})) {
    return Outcome::kFailed;
  }
  if (!WriteJmp(sites::kImpactTypeNotFound.va, reinterpret_cast<const void*>(&UhcImpactTypeNotFoundHook), 7) ||
      !WriteJmp(sites::kImpactEffectAdd.va, reinterpret_cast<const void*>(&UhcImpactEffectAddHook), 0x15) ||
      !WriteJmp(sites::kImpactEffectWeights.va, reinterpret_cast<const void*>(&UhcImpactEffectWeightsHook), 7) ||
      !WriteJmp(sites::kImpactSpawnUnit.va, reinterpret_cast<const void*>(&UhcImpactSpawnUnitHook), 5) ||
      !WriteJmp(sites::kImpactSpawnTerrain.va, reinterpret_cast<const void*>(&UhcImpactSpawnTerrainHook), 5)) {
    return Outcome::kFailed;
  }
  std::wstring list;
  for (std::size_t i = 0; i < g_names.size(); ++i) {
    list += (i == 0 ? L"" : L", ") + g_names[i] + L" (" + std::to_wstring(kStockTypes + static_cast<int>(i)) + L")";
  }
  Log(L"customImpactTypes: %ls", list.c_str());
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/impacttype_hooks.asm

```asm
; Hooks for customImpactTypes (src/features/impacttypes.cpp).
.686
.model flat, c
option casemap :none

include common.inc

UhcCustomImpactType   PROTO STDCALL nameString:DWORD
UhcAddCustomImpact    PROTO STDCALL effect:DWORD, impactType:DWORD, entry:DWORD
UhcFinishImpactEffect PROTO STDCALL effect:DWORD
UhcSpawnCustomImpact  PROTO STDCALL effect:DWORD, args:DWORD

.data
listAdd       dd 00401F74h
weights       dd 005FE8CDh
spawn         dd 0049C1E5h
addContinue   dd 005FEC89h   ; add ebp,1
weightsCont   dd 005FECA0h   ; lea ecx,[esp+24h]
unitContinue  dd 0049D873h   ; push eax
terrainCont   dd 004CB312h   ; pop edi

.code

; 0x59F464, the not-found end of the impact type by name (EBX = the name's string object, EDI/ESI/EBX
; still pushed). Replaces pop edi / pop esi / or eax,-1 / pop ebx / ret: EAX = 15 + the custom type's
; index, or -1.
UhcImpactTypeNotFoundHook PROC
    TRACE_ONCE "customImpactTypes name lookup (0x59F464)"
    push ebx
    call UhcCustomImpactType
    pop edi
    pop esi
    pop ebx
    ret
UhcImpactTypeNotFoundHook ENDP

; 0x5FEC74, the add of a parsed entry to its type's list (EBX = the type, [esp+20h] = the impact effect,
; [esp+14h] = the entry). Stock types run the stock add; custom ones go to the DLL's lists.
UhcImpactEffectAddHook PROC
    TRACE_ONCE "customImpactTypes impact effect entry (0x5FEC74)"
    cmp ebx, 15
    jge custom
    mov edx, dword ptr [esp+20h]
    lea eax, dword ptr [esp+14h]
    lea ecx, dword ptr [ebx+ebx*2]
    push eax
    lea ecx, dword ptr [edx+ecx*4+4]
    call listAdd
    jmp addContinue
custom:
    push dword ptr [esp+14h]
    push ebx
    push dword ptr [esp+28h]      ; [esp+20h] before the two pushes
    call UhcAddCustomImpact
    jmp addContinue
UhcImpactEffectAddHook ENDP

; 0x5FEC99, the cumulative weights of the 15 stock lists (EBX = the impact effect); the custom lists get
; theirs too.
UhcImpactEffectWeightsHook PROC
    TRACE_ONCE "customImpactTypes impact effect weights (0x5FEC99)"
    mov ecx, ebx
    call weights
    push ebx
    call UhcFinishImpactEffect
    jmp weightsCont
UhcImpactEffectWeightsHook ENDP

; The two calls of the spawn FUN_0049C1E5: ECX = the impact effect, its 8 arguments on the stack, the type
; 4th ([esp+0Ch]). A custom type is spawned by the DLL, which lends it a stock list for the stock call; the
; 8 arguments are then dropped as the callee would have.
SPAWN_HOOK MACRO hookName:REQ, traceText:REQ, continueAt:REQ
hookName PROC
    TRACE_ONCE traceText
    cmp dword ptr [esp+0Ch], 15
    jge custom
    call spawn
    jmp continueAt
custom:
    mov eax, esp
    push eax
    push ecx
    call UhcSpawnCustomImpact
    add esp, 20h
    jmp continueAt
hookName ENDP
ENDM

SPAWN_HOOK UhcImpactSpawnUnitHook, "customImpactTypes impact spawn, projectile hit (0x49D86E)", unitContinue
SPAWN_HOOK UhcImpactSpawnTerrainHook, "customImpactTypes impact spawn, terrain (0x4CB30D)", terrainCont

END
```
