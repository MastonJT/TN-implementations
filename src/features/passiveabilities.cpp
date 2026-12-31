// passiveAbilities [log]: passive abilities a proto's data describes, each with a name of its own.
//
//   <PassiveAbility name="Berserker" stat="Damage" below="0.5">1.25</PassiveAbility>
//
// State abilities (no on=): a stat is multiplied while the unit's share of its 100 % hit points is under below= and / or
// at or over above=. trigger="lifespan" looks at the share of its <Lifespan> that is left instead. ramp="1": the factor
// grows with the distance to the threshold, in steps of 5 %. radius= and unittype=: the units of that type around it
// (its player's) get the factor instead of the unit.
//
// Event abilities, on="low" (it falls under below=), "kill" or "allyDeath" (a unit of unittype= of its player dies
// within radius=), at most once every cooldown= seconds and uses= times: heal= gives back a share of the hit points,
// blast= fires one of its actions around it, stat= with duration= multiplies a stat for some seconds, lifespan= adds
// seconds to its life, transform= turns it into another proto.
//
// A stat is the game's own modifier (0x4DD22D, the call of auras and powers), so it adds up with the others, the panel
// reads it and it is saved. Three stats are modifiers of ours, saved in the same way but read here. Armor and
// DamageTaken: the stock Armor modifier only scales the armor a tactic gives, so both are applied to what the armor
// getter returns, at its only call (0x49B146). ROF, "attacks this many times as often": the stock one only scales the
// wait after an attack, which the animation hides, so it goes through the shared reads of the interval (rofreads.h).
//
// What is kept per unit is in markers of stat 74h (savedmarkers.h), one per ability, so a saved game goes on as it was:
//   state and spread abilities: the ID of the modifier given, its factor, and for a spread one when it ends;
//   event abilities: the game time of the last trigger and how many there were.
//
// Every unit is looked at four times a second of game time, a fifth of the unit table every 50 ms, in table order. The
// events are noted where they happen and handled after the step, in unit ID order. All of it is simulation state and
// the same on every machine.
//
// The Data tech subtype PassiveAbility changes one ability on a player's copy of the proto:
//   <Effect type="Data" amount="1" subtype="PassiveAbility" ability="Berserker" field="active" relativity="Absolute">
#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "../deathobservers.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../hploss.h"
#include "../killobservers.h"
#include "../log.h"
#include "../modifiers.h"
#include "../patch.h"
#include "../prototags.h"
#include "../rofreads.h"
#include "../savedmarkers.h"
#include "../techsubtypes.h"
#include "../transformcalls.h"
#include "../unitinfo.h"
#include "../unittypes.h"
#include "../worldref.h"
#include "../worldtick.h"

extern "C" float UhcOverhealReferenceOf(const char* unit);  // overheal_hooks.asm, cdecl

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // +13Ch world, +140h database, +BB8h impact effects
constexpr std::uint32_t kArmorCall = 0x0049B146;   // the armor getter's only call, in the damage of an action
constexpr std::uint32_t kZeroVector = 0x00CF0618;
constexpr std::int32_t kStat = 0x74;               // savedmarkers.h
constexpr std::uint32_t kOwnMark = 0x50000000;     // word 0: this, and 24 bits of the name's hash
constexpr std::uint32_t kSpreadMark = 0x51000000;
constexpr std::uint32_t kEventMark = 0x52000000;
constexpr std::int32_t kStatDamageTaken = 0x4A;    // ours: no stock stat or other key uses these three
constexpr std::int32_t kStatArmor = 0x4B;
constexpr std::int32_t kStatAttackRate = 0x4C;
constexpr std::int32_t kMultiply = 2;
constexpr std::int32_t kDeadBit = 11;
constexpr std::uint8_t kKnockedOutAction = 0x2B;
constexpr std::size_t kMaxAbilities = 16;          // of one proto
constexpr std::uint32_t kSliceMs = 50;
constexpr std::uint32_t kSlices = 5;
constexpr std::uint32_t kSpreadHoldMs = 600;       // a spread factor outlives the last look at its carrier by this
constexpr float kMaxArmor = 0.95f;
constexpr unsigned kMaxLogLines = 600;

using XmlAttributeFn = bool(__thiscall*)(const void* node, const char* name, const void** out);
using XmlTextFn = const char*(__thiscall*)(const void* text);
using ModifyTypeFn = std::int32_t(__cdecl*)(const void* name);
using ModifierFn = std::int32_t(__thiscall*)(char* unit, std::int32_t stat, float value, float a, float b, std::int32_t c,
                                             std::int32_t operation, std::int32_t ms, std::int32_t d, std::int32_t e,
                                             std::int32_t exclusive);
using RemoveModifierFn = bool(__thiscall*)(char* unit, std::int32_t modifier);
using EffectValueFn = void(__cdecl*)(std::uint8_t relativity, float* target, float base, float amount, bool unapply);
using SetHpFn = void(__thiscall*)(char* unit, float value, std::int32_t flag);
using SetLifespanFn = void(__thiscall*)(char* unit, float seconds, std::int32_t fade);
using UnitTestFn = bool(__thiscall*)(const char* unit);
using IsTypeFn = bool(__thiscall*)(const char* proto, std::int32_t type);
using ArmorFn = float(__thiscall*)(const char* unit, std::int32_t type, std::int32_t arg);
using NameBucketFn = std::int32_t(__thiscall*)(const char* table, const char* name);
using NameFindFn = bool(__thiscall*)(const char* table, const char* name, std::int32_t bucket, std::int32_t* id);
using ProtoByNameFn = std::int32_t(__thiscall*)(const char* database, const char* name);
using AreaFn = void(__thiscall*)(const char* world, std::int32_t unit, char* action, const void* point, float multiplier,
                                 std::int32_t a, std::int32_t b, std::int32_t c, std::int32_t* hit, std::uint32_t flag,
                                 const void* offset);
using TerrainImpactFn = void(__thiscall*)(const void* projectile, const float* point);
using EffectByNameFn = std::int32_t(__thiscall*)(void* manager, const void* name);
using BStringFromIdFn = void*(__thiscall*)(void* self, std::int32_t stringId);
using BStringFreeFn = void(__thiscall*)(void* self);

const auto kXmlAttribute = reinterpret_cast<XmlAttributeFn>(0x00598F37);
const auto kXmlText = reinterpret_cast<XmlTextFn>(0x00402733);
const auto kModifyType = reinterpret_cast<ModifyTypeFn>(0x005F5645);
const auto kModifier = reinterpret_cast<ModifierFn>(0x004DD22D);
const auto kRemoveModifier = reinterpret_cast<RemoveModifierFn>(0x009C05B8);
const auto kEffectValue = reinterpret_cast<EffectValueFn>(0x007F892A);
const auto kSetHp = reinterpret_cast<SetHpFn>(0x004820A1);
const auto kSetLifespan = reinterpret_cast<SetLifespanFn>(0x0048DCB9);
const auto kIsBuilt = reinterpret_cast<UnitTestFn>(0x0044DDB4);
const auto kIsType = reinterpret_cast<IsTypeFn>(0x0044D7FA);
const auto kArmor = reinterpret_cast<ArmorFn>(0x0049B323);
const auto kNameBucket = reinterpret_cast<NameBucketFn>(0x0058E685);
const auto kNameFind = reinterpret_cast<NameFindFn>(0x0040295B);
const auto kProtoByName = reinterpret_cast<ProtoByNameFn>(0x005A2346);
const auto kArea = reinterpret_cast<AreaFn>(0x004C9D89);
const auto kTerrainImpact = reinterpret_cast<TerrainImpactFn>(0x004CB11C);
const auto kEffectByName = reinterpret_cast<EffectByNameFn>(0x0058F017);
const auto kBStringFromId = reinterpret_cast<BStringFromIdFn>(0x0058EA52);
const auto kBStringFree = reinterpret_cast<BStringFreeFn>(0x004010CA);

struct IdList {  // the engine's dynamic array FUN_004A1C55 fills
  std::int32_t* data;
  std::int32_t count;
  std::int32_t capacity;
};
using UnitsNearFn = std::int32_t(__thiscall*)(const char* world, const float* point, float radius, char precise, IdList* out);
const auto kUnitsNear = reinterpret_cast<UnitsNearFn>(0x004A1C55);
IdList g_found = {nullptr, 0, 0};  // reused

enum class On { kState, kLow, kKill, kAllyDeath };

struct Ability {
  std::string name;
  std::uint32_t hash = 0;
  On on = On::kState;
  bool lifespanTrigger = false;
  bool ramp = false;
  std::int32_t stat = -1;
  std::int32_t nameId = -1;       // nameid=: a string ID shown instead of the name
  std::string unitType;           // unittype=, resolved at the first use in a game
  std::int32_t unitTypeId = -2;   // -2 not yet, -1 unknown
  std::wstring blast;
  std::int32_t blastAction = -2;  // the same
  std::string transform;
  std::int32_t transformId = -2;
  std::int32_t effect = -1;       // impacteffect=
  // What a tech can change.
  float active = 1.0f;
  float value = 1.0f;
  float below = -1.0f;
  float above = -1.0f;
  float radius = 0.0f;
  float cooldown = 0.0f;
  float duration = 0.0f;
  float heal = 0.0f;
  float lifespan = 0.0f;
  float uses = 0.0f;

  bool Spreads() const { return on == On::kState && !unitType.empty(); }
};
using Abilities = std::vector<Ability>;

struct FieldName {
  const char* name;
  float Ability::*field;
};
const FieldName kFields[] = {
    {"active", &Ability::active},     {"value", &Ability::value},       {"below", &Ability::below},
    {"above", &Ability::above},       {"radius", &Ability::radius},     {"cooldown", &Ability::cooldown},
    {"duration", &Ability::duration}, {"heal", &Ability::heal},         {"lifespan", &Ability::lifespan},
    {"uses", &Ability::uses},
};

struct EffectArgs {  // one tech effect
  std::string ability;
  float Ability::*field;
  const char* fieldName;
};

struct Copy {
  std::int32_t id;  // the proto ID the copy had: a reused address with another ID is ignored
  Abilities abilities;
};

std::unordered_map<std::int32_t, Abilities> g_tags;  // by proto ID; cleared at each data load
std::unordered_map<const char*, Copy> g_copies;      // by the player's copy of a proto a tech changed
std::vector<EffectArgs> g_effects;                   // stays: a loaded game reads the protos again but not the techtree

struct Kill {
  std::int32_t unit;
  std::int32_t count;
};
struct Death {
  std::int32_t player;
  const char* proto;
  float point[3];
};
std::set<std::int32_t> g_low;           // unit IDs that lost hit points and have an on="low" ability
std::vector<std::int32_t> g_kills;      // unit IDs, one entry per kill
std::vector<Death> g_deaths;
std::set<std::int32_t> g_mourners;      // unit IDs with an on="allyDeath" ability
// The units with a spread factor, each with a time before which none of its factors can end, and the earliest of those
// times: the end is looked for then, not at every step.
std::map<std::int32_t, std::uint32_t> g_spread;
std::uint32_t g_spreadNext = 0xFFFFFFFF;
uhc::WorldRef g_world;
std::uint32_t g_lastTime = 0;
std::uint32_t g_lastStep = 0;
std::uint32_t g_nextSlice = 0;
bool g_anyDeath = false;                // some tag has on="allyDeath"
bool g_applied = false;
bool g_log = false;
unsigned g_logLines = 0;

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

bool LogLine() { return g_log && g_logLines < kMaxLogLines && ++g_logLines != 0; }

std::int32_t Id(const char* unit) { return Field<std::int32_t>(unit, 0x10); }

const char* ProtoName(const char* proto) {
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name == nullptr ? "?" : name;
}
const char* NameOf(const char* unit) { return ProtoName(Field<const char*>(unit, 0x5C)); }

std::int32_t PlayerOf(const char* unit) {
  const char* player = Field<const char*>(unit, 0x44);
  return player == nullptr ? -1 : Field<std::int32_t>(player, 0);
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

char* UnitById(const char* world, std::int32_t id) {
  if (id < 0 || (id & 0x3FFFF) >= Field<std::int32_t>(world, 0x10)) {
    return nullptr;
  }
  char* unit = Field<char* const*>(world, 0x0C)[id & 0x3FFFF];
  return unit != nullptr && Id(unit) == id ? unit : nullptr;
}

bool StateBit(const char* unit, std::int32_t bit) {
  return Field<std::int32_t>(unit, 8) > bit &&
         (Field<const std::uint8_t*>(unit, 4)[bit >> 3] & (1u << (bit & 7))) != 0;
}

// Alive, built and not knocked out (a knocked out unit recovers under an action of its own).
bool Fit(const char* unit) {
  if (!(Field<float>(unit, 0x64) > 0.0f) || StateBit(unit, kDeadBit)) {
    return false;
  }
  const char* manager = Field<const char*>(unit, 0x58);
  const char* action = manager == nullptr ? nullptr : Field<const char*>(manager, 0x24);
  if (action != nullptr && Field<std::uint8_t>(action, 0x60) == kKnockedOutAction) {
    return false;
  }
  return (*reinterpret_cast<UnitTestFn const* const*>(unit))[0xA4 / 4](unit) && kIsBuilt(unit);
}

// The abilities of a unit: those of its player's copy of the proto when a tech changed them, else the tags'.
Abilities* AbilitiesOf(const char* unit) {
  const char* proto = Field<const char*>(unit, 0x5C);
  if (proto == nullptr) {
    return nullptr;
  }
  const std::int32_t id = Field<std::int32_t>(proto, 8);
  if (!g_copies.empty()) {
    const auto copy = g_copies.find(proto);
    if (copy != g_copies.end() && copy->second.id == id) {
      return &copy->second.abilities;
    }
  }
  const auto found = g_tags.find(id);
  return found == g_tags.end() ? nullptr : &found->second;
}

float AsFloat(std::uint32_t word) {
  float value;
  std::memcpy(&value, &word, sizeof value);
  return value;
}
std::uint32_t AsWord(float value) {
  std::uint32_t word;
  std::memcpy(&word, &value, sizeof word);
  return word;
}

std::int32_t TypeId(const std::string& name) {
  const char* database = Database();
  std::int32_t id = -1;
  if (database == nullptr || !kNameFind(database + 0x190, name.c_str(), kNameBucket(database + 0x190, name.c_str()), &id)) {
    return -1;
  }
  return id;
}

bool IsOfType(Ability& ability, const char* proto) {
  if (ability.unitType.empty()) {
    return true;
  }
  if (ability.unitTypeId == -2) {
    ability.unitTypeId = TypeId(ability.unitType);
    if (ability.unitTypeId < 0) {
      uhc::Log(L"passiveAbilities: %hs: unknown unit type %hs; it reaches no unit", ability.name.c_str(),
               ability.unitType.c_str());
    }
  }
  return ability.unitTypeId >= 0 && proto != nullptr && kIsType(proto, ability.unitTypeId);
}

// ---- The factor of a state ability ----

// The share the ability looks at; below 0 when the unit has none (no lifespan).
float ShareOf(const Ability& ability, const char* unit) {
  if (ability.lifespanTrigger) {
    const char* proto = Field<const char*>(unit, 0x5C);
    const char* sub = Field<const char*>(unit, 0xB4);
    const float full = proto == nullptr ? 0.0f : Field<float>(proto, 0xAC);
    if (sub == nullptr || !StateBit(unit, 3) || !(full > 0.0f)) {
      return -1.0f;
    }
    return Field<float>(sub, 0x1C) / full;
  }
  const float full = UhcOverhealReferenceOf(unit);
  return full > 0.0f ? Field<float>(unit, 0x64) / full : -1.0f;
}

float FactorOf(const Ability& ability, const char* unit) {
  if (ability.active <= 0.0f || ability.stat < 0) {
    return 1.0f;
  }
  const float share = ShareOf(ability, unit);
  const bool below = ability.below >= 0.0f;
  const bool above = ability.above >= 0.0f;
  if (share < 0.0f || (below && !(share < ability.below)) || (above && !(share >= ability.above))) {
    return 1.0f;
  }
  if (!ability.ramp) {
    return ability.value;
  }
  // 0 at the threshold, 1 at no hit points (below) or at all of them (above), in twentieths.
  float way = 1.0f;
  if (below) {
    way = ability.below > 0.0f ? (ability.below - share) / ability.below : 1.0f;
  } else if (above) {
    way = ability.above < 1.0f ? (share - ability.above) / (1.0f - ability.above) : 1.0f;
  }
  way = (std::min)((std::max)(way, 0.0f), 1.0f);
  const float steps = static_cast<float>(static_cast<int>(way * 20.0f + 0.001f)) / 20.0f;
  return 1.0f + (ability.value - 1.0f) * steps;
}

// The modifier of a factor. ms 0: until it is removed.
std::int32_t Give(char* unit, std::int32_t stat, float factor, std::int32_t ms) {
  return kModifier(unit, stat, factor, -1.0f, -1.0f, 0, kMultiply, ms, -1, -1, 0);
}

// Makes the unit's factor of this ability what it should be. The marker keeps the modifier given.
void SetFactor(char* unit, std::uint32_t mark, const Ability& ability, float factor, std::uint32_t until) {
  namespace markers = uhc::markers;
  char* marker = markers::Find(unit, kStat, mark | ability.hash);
  const float given = marker == nullptr ? 1.0f : AsFloat(markers::Word(marker, 2));
  if (marker == nullptr && factor == 1.0f) {
    return;
  }
  if (marker != nullptr && given == factor) {
    markers::Word(marker, 3) = until;
    return;
  }
  if (marker != nullptr) {
    kRemoveModifier(unit, static_cast<std::int32_t>(markers::Word(marker, 1)));
  }
  if (factor == 1.0f) {
    markers::Free(marker);
  } else {
    if (marker == nullptr) {
      marker = markers::Take(unit, kStat);
      if (marker == nullptr) {
        return;
      }
      markers::Word(marker, 0) = mark | ability.hash;  // taken before the modifier is added
    }
    markers::Word(marker, 1) = static_cast<std::uint32_t>(Give(unit, ability.stat, factor, 0));
    markers::Word(marker, 2) = AsWord(factor);
    markers::Word(marker, 3) = until;
  }
  if (LogLine()) {
    uhc::Log(L"passiveAbilities: unit %d (%hs) of player %d at %.0f %% of its hit points: %hs x%g, was x%g", Id(unit),
             NameOf(unit), PlayerOf(unit),
             static_cast<double>(Field<float>(unit, 0x64) / UhcOverhealReferenceOf(unit) * 100.0f), ability.name.c_str(),
             static_cast<double>(factor), static_cast<double>(given));
  }
}

// A carrier whose spread ability is on gives its factor to the units around it.
void Spread(const char* world, char* carrier, Ability& ability, std::uint32_t now) {
  const float factor = FactorOf(ability, carrier);
  if (factor == 1.0f || !(ability.radius > 0.0f)) {
    return;  // the units it reached lose theirs when its time is over
  }
  const std::int32_t player = PlayerOf(carrier);
  kUnitsNear(world, reinterpret_cast<const float*>(carrier + 0x14), ability.radius, 1, &g_found);
  const std::vector<std::int32_t> ids(g_found.data, g_found.data + (std::max)(g_found.count, 0));
  for (const std::int32_t id : ids) {
    char* unit = UnitById(world, id);
    if (unit == nullptr || PlayerOf(unit) != player || !IsOfType(ability, Field<const char*>(unit, 0x5C)) || !Fit(unit)) {
      continue;
    }
    // Two carriers of one ability do not add up: the larger factor stays while its carrier renews it.
    const char* marker = uhc::markers::Find(unit, kStat, kSpreadMark | ability.hash);
    if (marker != nullptr) {
      char* held = const_cast<char*>(marker);
      const float given = AsFloat(uhc::markers::Word(held, 2));
      const bool stronger = factor > 1.0f ? given > factor : given < factor;
      if (stronger && now < uhc::markers::Word(held, 3)) {
        continue;
      }
    }
    const std::uint32_t until = now + kSpreadHoldMs;
    SetFactor(unit, kSpreadMark, ability, factor, until);
    if (g_spread.try_emplace(id, until).second) {  // a unit already there keeps its time, which is earlier
      g_spreadNext = (std::min)(g_spreadNext, until);
    }
  }
}

// Ends the spread factors no carrier renewed. The marker has the modifier; the ability's name is not needed.
void EndSpread(const char* world, std::uint32_t now) {
  constexpr std::uint32_t kNever = 0xFFFFFFFF;
  std::uint32_t next = kNever;
  for (auto it = g_spread.begin(); it != g_spread.end();) {
    if (now < it->second) {
      next = (std::min)(next, it->second);
      ++it;
      continue;
    }
    char* unit = UnitById(world, it->first);
    std::uint32_t left = kNever;  // when the first of its other factors may end
    if (unit != nullptr) {
      std::vector<char*> over;  // ended after the walk: the call works on the list that is walked
      uhc::markers::ForEach(unit, kStat, [&](char* marker) {
        if ((uhc::markers::Word(marker, 0) & 0xFF000000) == kSpreadMark) {
          if (now < uhc::markers::Word(marker, 3)) {
            left = (std::min)(left, uhc::markers::Word(marker, 3));
          } else {
            over.push_back(marker);
          }
        }
        return true;
      });
      for (char* marker : over) {
        kRemoveModifier(unit, static_cast<std::int32_t>(uhc::markers::Word(marker, 1)));
        uhc::markers::Free(marker);
        if (LogLine()) {
          uhc::Log(L"passiveAbilities: unit %d (%hs) of player %d is out of reach of its carrier", Id(unit), NameOf(unit),
                   PlayerOf(unit));
        }
      }
    }
    if (left == kNever) {
      it = g_spread.erase(it);
    } else {
      it->second = left;
      next = (std::min)(next, left);
      ++it;
    }
  }
  g_spreadNext = next;
}

// ---- Event abilities ----

char* FindAction(const char* proto, Ability& ability) {
  const char* db = Database();
  const char* set = Field<const char*>(proto, 0x44);
  if (db == nullptr || set == nullptr) {
    return nullptr;
  }
  const auto* names = Field<const wchar_t* const*>(db, 0x1FD8);
  const std::int32_t nameCount = Field<std::int32_t>(db, 0x1FDC);
  char* const* actions = Field<char* const*>(set, 0x1C);
  const std::int32_t count = Field<std::int32_t>(set, 0x20);
  for (std::int32_t i = 0; i < count; ++i) {
    const std::int32_t id = Field<std::int32_t>(actions[i], 4);
    if (ability.blastAction == -2 && id >= 0 && id < nameCount && names[id] != nullptr &&
        _wcsicmp(names[id], ability.blast.c_str()) == 0) {
      ability.blastAction = id;
    }
    if (ability.blastAction >= 0 && id == ability.blastAction) {
      return actions[i];
    }
  }
  if (ability.blastAction == -2) {
    ability.blastAction = -1;
    uhc::Log(L"passiveAbilities: %hs: proto %hs has no action %ls; no blast", ability.name.c_str(), ProtoName(proto),
             ability.blast.c_str());
  }
  return nullptr;
}

// An impact effect where the unit stands, as a shot that lands on the ground there. Drawing and sound only.
void ShowImpact(std::int32_t effect, const float* point) {
  if (effect < 0) {
    return;
  }
  alignas(4) char action[0x74] = {};
  *reinterpret_cast<std::int32_t*>(action + 0x70) = effect;
  alignas(4) char projectile[0x70] = {};
  *reinterpret_cast<const char**>(projectile + 0x10) = action;
  std::memcpy(projectile + 0x64, point, 3 * sizeof(float));
  kTerrainImpact(projectile, point);
}

// Does what the ability does, if it is ready. False: nothing happened.
bool Trigger(const char* world, char* unit, Ability& ability, std::uint32_t now) {
  namespace markers = uhc::markers;
  const std::uint32_t word = kEventMark | ability.hash;
  char* marker = markers::Find(unit, kStat, word);
  if (marker != nullptr) {
    if (now - markers::Word(marker, 1) < static_cast<std::uint32_t>(ability.cooldown * 1000.0f + 0.5f) ||
        (ability.uses > 0.0f && static_cast<float>(markers::Word(marker, 2)) >= ability.uses)) {
      return false;
    }
  }
  const float before = Field<float>(unit, 0x64);
  const std::int32_t id = Id(unit);
  if (marker == nullptr && (ability.cooldown > 0.0f || ability.uses > 0.0f)) {
    marker = markers::Take(unit, kStat);
    if (marker != nullptr) {
      markers::Word(marker, 0) = word;
    }
  }
  if (marker != nullptr) {
    markers::Word(marker, 1) = now;
    markers::Word(marker, 2) += 1;
  }
  if (ability.heal > 0.0f) {
    const float full = UhcOverhealReferenceOf(unit);
    const float hp = (std::min)(before + ability.heal * full, full);
    if (hp > before) {
      kSetHp(unit, hp, 0);
    }
  }
  if (ability.stat >= 0 && ability.duration > 0.0f && ability.value != 1.0f) {
    Give(unit, ability.stat, ability.value, static_cast<std::int32_t>(ability.duration * 1000.0f + 0.5f));
  }
  if (ability.lifespan != 0.0f && StateBit(unit, 3)) {
    const char* sub = Field<const char*>(unit, 0xB4);
    const char* proto = Field<const char*>(unit, 0x5C);
    const auto* flags = Field<const std::uint8_t*>(proto, 0x50);
    const bool fade = Field<std::int32_t>(proto, 0x54) > 0x1F && (flags[3] & 0x80) != 0;  // AlphaFadeLifespan
    kSetLifespan(unit, (std::max)(Field<float>(sub, 0x1C) + ability.lifespan, 0.05f), fade ? 1 : 0);
  }
  const auto* position = reinterpret_cast<const float*>(unit + 0x14);
  const float point[3] = {position[0], position[1], position[2]};
  std::int32_t hit = 0;
  if (!ability.blast.empty()) {
    const char* proto = Field<const char*>(unit, 0x5C);
    char* action = FindAction(proto, ability);
    const auto* flags = action == nullptr ? nullptr : Field<const std::uint8_t*>(action, 0x64);
    if (action != nullptr && (flags == nullptr || (flags[0] & 1) != 0)) {
      kArea(world, id, action, point, 1.0f, 0, 0, -1, &hit, 1, reinterpret_cast<const void*>(kZeroVector));
      if (ability.effect < 0) {
        ShowImpact(Field<std::int32_t>(action, 0x70), point);
      }
    }
  }
  ShowImpact(ability.effect, point);
  if (LogLine()) {
    uhc::Log(L"passiveAbilities: %.1f s: unit %d (%hs) of player %d: %hs; hit points %.1f to %.1f", now / 1000.0, id,
             NameOf(unit), PlayerOf(unit), ability.name.c_str(), static_cast<double>(before),
             static_cast<double>(Field<float>(unit, 0x64)));
  }
  if (!ability.transform.empty()) {
    if (ability.transformId == -2) {
      const char* database = Database();
      ability.transformId = database == nullptr ? -1 : kProtoByName(database, ability.transform.c_str());
      if (ability.transformId < 0) {
        uhc::Log(L"passiveAbilities: %hs: transform names the unknown proto %hs", ability.name.c_str(),
                 ability.transform.c_str());
      }
    }
    if (ability.transformId >= 0) {
      uhc::TransformUnit(unit, ability.transformId);  // last: the unit's abilities are another proto's from here on
    }
  }
  return true;
}

// Runs the unit's ready abilities of one event. A transform ends the loop: the list is the old proto's.
void Fire(const char* world, char* unit, On on, std::uint32_t now, const Death* death) {
  Abilities* abilities = AbilitiesOf(unit);
  if (abilities == nullptr || !Fit(unit)) {
    return;
  }
  for (Ability& ability : *abilities) {
    if (ability.on != on || ability.active <= 0.0f) {
      continue;
    }
    if (on == On::kLow) {
      const float share = ShareOf(ability, unit);
      if (share < 0.0f || !(share < ability.below)) {
        continue;
      }
    }
    if (death != nullptr) {
      const auto* at = reinterpret_cast<const float*>(unit + 0x14);
      const float dx = at[0] - death->point[0];
      const float dz = at[2] - death->point[2];
      if (dx * dx + dz * dz > ability.radius * ability.radius || !IsOfType(ability, death->proto)) {
        continue;
      }
    }
    const char* proto = Field<const char*>(unit, 0x5C);
    if (Trigger(world, unit, ability, now) && Field<const char*>(unit, 0x5C) != proto) {
      return;
    }
  }
}

bool Any() { return !g_tags.empty() || !g_copies.empty(); }

bool Has(const char* unit, On on) {
  const Abilities* abilities = AbilitiesOf(unit);
  return abilities != nullptr &&
         std::any_of(abilities->begin(), abilities->end(), [on](const Ability& ability) { return ability.on == on; });
}

void HpLoss(const char* unit, float) {
  if (Any() && Has(unit, On::kLow)) {
    g_low.insert(Id(unit));
  }
}

void OnKill(char* attacker, char*, std::int32_t, char*) {
  if (attacker != nullptr && Any() && Has(attacker, On::kKill)) {
    g_kills.push_back(Id(attacker));
  }
}

void OnDeath(char* unit, std::uint32_t, std::uint32_t, std::uint32_t) {
  if (!g_anyDeath || g_mourners.empty() || StateBit(unit, kDeadBit)) {
    return;
  }
  Death death{PlayerOf(unit), Field<const char*>(unit, 0x5C), {}};
  std::memcpy(death.point, unit + 0x14, sizeof death.point);
  g_deaths.push_back(death);
}

// ---- After each step ----

// One unit of the table: its state abilities, and the sets the events need.
void Look(const char* world, char* unit, std::uint32_t now) {
  Abilities* abilities = AbilitiesOf(unit);
  if (abilities == nullptr || !Fit(unit)) {
    return;
  }
  for (Ability& ability : *abilities) {
    if (ability.on == On::kAllyDeath) {
      g_mourners.insert(Id(unit));
    } else if (ability.on == On::kLow) {
      const float share = ShareOf(ability, unit);
      if (share >= 0.0f && share < ability.below) {
        g_low.insert(Id(unit));  // its cooldown ended, or a tech turned it on
      }
    } else if (ability.Spreads()) {
      Spread(world, unit, ability, now);
    } else if (ability.on == On::kState) {
      SetFactor(unit, kOwnMark, ability, FactorOf(ability, unit), 0);
    }
  }
}

void LookAtSlice(const char* world, std::uint32_t slice, std::uint32_t now) {
  char* const* units = Field<char* const*>(world, 0x0C);
  for (std::int32_t i = static_cast<std::int32_t>(slice); i < Field<std::int32_t>(world, 0x10); i += kSlices) {
    if (units[i] != nullptr) {
      Look(world, units[i], now);
    }
  }
}

// A game that just started or loaded: which units have a spread factor, from their markers.
void FindSpread(const char* world) {
  char* const* units = Field<char* const*>(world, 0x0C);
  const std::int32_t count = Field<std::int32_t>(world, 0x10);
  for (std::int32_t i = 0; i < count; ++i) {
    if (units[i] == nullptr) {
      continue;
    }
    uhc::markers::ForEach(units[i], kStat, [&](char* marker) {
      if ((uhc::markers::Word(marker, 0) & 0xFF000000) != kSpreadMark) {
        return true;
      }
      g_spread[Id(units[i])] = 0;
      g_spreadNext = 0;
      return false;
    });
  }
}

void Forget() {
  g_low.clear();
  g_kills.clear();
  g_deaths.clear();
  g_mourners.clear();
  g_spread.clear();
  g_spreadNext = 0xFFFFFFFF;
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
  if (!Any()) {
    return;
  }
  if (!sameGame) {
    Forget();
    FindSpread(world);
    g_nextSlice = now / kSliceMs;
    for (std::uint32_t slice = 0; slice < kSlices; ++slice) {
      LookAtSlice(world, slice, now);
    }
  }
  // The events of the step. An effect may cause others (a blast that kills): those wait for the next step.
  if (!g_low.empty()) {
    std::set<std::int32_t> low;
    low.swap(g_low);
    for (const std::int32_t id : low) {
      if (char* unit = UnitById(world, id)) {
        Fire(world, unit, On::kLow, now, nullptr);
      }
    }
  }
  if (!g_kills.empty()) {
    std::vector<std::int32_t> kills;
    kills.swap(g_kills);
    for (const std::int32_t id : kills) {
      if (char* unit = UnitById(world, id)) {
        Fire(world, unit, On::kKill, now, nullptr);
      }
    }
  }
  if (!g_deaths.empty()) {
    std::vector<Death> deaths;
    deaths.swap(g_deaths);
    for (auto it = g_mourners.begin(); it != g_mourners.end();) {
      char* unit = UnitById(world, *it);
      if (unit == nullptr || StateBit(unit, kDeadBit) || !Has(unit, On::kAllyDeath)) {
        it = g_mourners.erase(it);
        continue;
      }
      const std::int32_t player = PlayerOf(unit);
      for (const Death& death : deaths) {
        if (death.player == player) {
          Fire(world, unit, On::kAllyDeath, now, &death);
        }
      }
      ++it;
    }
  }
  const std::uint32_t last = now / kSliceMs;
  for (std::uint32_t done = 0; g_nextSlice <= last && done < kSlices; ++g_nextSlice, ++done) {
    LookAtSlice(world, g_nextSlice % kSlices, now);
  }
  g_nextSlice = last + 1;
  if (!g_spread.empty() && now >= g_spreadNext) {
    EndSpread(world, now);
  }
}

// ---- A transform in place ends the unit's modifiers and markers ----

struct Carried {
  std::uint32_t words[uhc::markers::kWords];
};
std::vector<Carried> g_carried;

float BeforeTransform(const char* unit) {
  g_carried.clear();
  if (Any()) {
    uhc::markers::ForEach(unit, kStat, [](char* marker) {
      if ((uhc::markers::Word(marker, 0) & 0xFF000000) == kEventMark) {
        Carried carried;
        for (int w = 0; w < uhc::markers::kWords; ++w) {
          carried.words[w] = uhc::markers::Word(marker, w);
        }
        g_carried.push_back(carried);
      }
      return true;
    });
  }
  return static_cast<float>(g_carried.size());
}

// The cooldowns and uses go on, for an ability of the same name in the new proto. The factors come at the next look.
void AfterTransform(char* unit, float) {
  for (const Carried& carried : g_carried) {
    if (uhc::markers::Find(unit, kStat, carried.words[0]) != nullptr) {
      continue;
    }
    if (char* marker = uhc::markers::Take(unit, kStat)) {
      for (int w = 0; w < uhc::markers::kWords; ++w) {
        uhc::markers::Word(marker, w) = carried.words[w];
      }
    }
  }
  g_carried.clear();
}

// ---- The data ----

std::int32_t __stdcall AttackInterval(const char* unitAction, std::int32_t rof, uhc::RofRead);

void Reset(char*) {
  g_tags.clear();
  g_copies.clear();
  g_anyDeath = false;
  g_logLines = 0;
  uhc::SetRofGate(&AttackInterval, false);
  Forget();
}

std::uint32_t HashOf(const std::string& name) {  // FNV-1a, lower case, 24 bits
  std::uint32_t hash = 2166136261u;
  for (const char c : name) {
    hash = (hash ^ static_cast<std::uint8_t>(std::tolower(static_cast<unsigned char>(c)))) * 16777619u;
  }
  return (hash ^ (hash >> 24)) & 0xFFFFFF;
}

const void* AttributeNode(const char* node, const char* name) {
  const void* text = nullptr;
  return kXmlAttribute(node, name, &text) ? text : nullptr;
}

bool Attribute(const char* node, const char* name, std::string* out) {
  const void* text = AttributeNode(node, name);
  const char* value = text == nullptr ? nullptr : kXmlText(text);
  if (value == nullptr) {
    return false;
  }
  *out = value;
  return true;
}

bool Number(const std::string& text, float* out) {
  char* end = nullptr;
  const double value = std::strtod(text.c_str(), &end);
  while (end != nullptr && std::isspace(static_cast<unsigned char>(*end))) {
    ++end;
  }
  if (end == text.c_str() || *end != '\0' || !(value > -1.0e6) || !(value < 1.0e6)) {
    return false;
  }
  *out = static_cast<float>(value);
  return true;
}

std::int32_t StatOf(const char* node) {
  std::string name;
  Attribute(node, "stat", &name);
  if (_stricmp(name.c_str(), "Armor") == 0) {
    return kStatArmor;
  }
  if (_stricmp(name.c_str(), "DamageTaken") == 0) {
    return kStatDamageTaken;
  }
  if (_stricmp(name.c_str(), "ROF") == 0) {
    return kStatAttackRate;
  }
  return kModifyType(AttributeNode(node, "stat"));  // every other <ModifyType> name
}

// What is wrong with the tag, or nullptr.
const wchar_t* Problem(const Ability& a, bool hasStat) {
  if (hasStat && a.stat < 0) {
    return L"stat= is not a ModifyType name";
  }
  if (a.stat >= 0 && !(a.value > 0.0f)) {
    return L"the text must be a factor above 0";
  }
  if (a.on == On::kState) {
    if (!hasStat) {
      return L"it needs a stat= or an on=";
    }
    if (a.below < 0.0f && a.above < 0.0f) {
      return L"it needs below= or above=";
    }
    if (a.Spreads() && !(a.radius > 0.0f)) {
      return L"unittype= needs a radius=";
    }
    return nullptr;
  }
  if (a.on == On::kLow && !(a.below > 0.0f)) {
    return L"on=\"low\" needs below=";
  }
  if (a.on == On::kAllyDeath && !(a.radius > 0.0f)) {
    return L"on=\"allyDeath\" needs a radius=";
  }
  if (hasStat && !(a.duration > 0.0f)) {
    return L"a stat= with on= needs a duration=";
  }
  if (a.transform.empty() && a.blast.empty() && !hasStat && a.heal <= 0.0f && a.lifespan == 0.0f) {
    return L"it does nothing: give it heal=, stat=, blast=, lifespan= or transform=";
  }
  return nullptr;
}

bool __cdecl ReadTag(void*, const char* node, char* proto) {
  Ability ability;
  std::string text;
  const auto fail = [&](const wchar_t* why) {
    uhc::Log(L"passiveAbilities: proto %hs, %hs: %ls; the tag is ignored", ProtoName(proto),
             ability.name.empty() ? "<PassiveAbility>" : ability.name.c_str(), why);
    return true;
  };
  if (!Attribute(node, "name", &ability.name) || ability.name.empty()) {
    return fail(L"it needs a name=");
  }
  ability.hash = HashOf(ability.name);
  if (Attribute(node, "on", &text)) {
    if (_stricmp(text.c_str(), "low") == 0) {
      ability.on = On::kLow;
    } else if (_stricmp(text.c_str(), "kill") == 0) {
      ability.on = On::kKill;
    } else if (_stricmp(text.c_str(), "allyDeath") == 0) {
      ability.on = On::kAllyDeath;
    } else {
      return fail(L"on= must be low, kill or allyDeath");
    }
  }
  if (Attribute(node, "trigger", &text)) {
    ability.lifespanTrigger = _stricmp(text.c_str(), "lifespan") == 0;
    if (!ability.lifespanTrigger && _stricmp(text.c_str(), "hp") != 0) {
      return fail(L"trigger= must be hp or lifespan");
    }
  }
  ability.ramp = Attribute(node, "ramp", &text) && text != "0";
  if (Attribute(node, "nameid", &text)) {
    ability.nameId = std::atoi(text.c_str());
  }
  Attribute(node, "unittype", &ability.unitType);
  Attribute(node, "transform", &ability.transform);
  if (Attribute(node, "blast", &text)) {
    ability.blast.clear();
    for (const char c : text) {
      ability.blast += static_cast<wchar_t>(static_cast<unsigned char>(c));
    }
  }
  if (const void* effect = AttributeNode(node, "impacteffect")) {
    const char* game = Game();
    void* manager = game == nullptr ? nullptr : Field<void*>(game, 0xBB8);
    ability.effect = manager == nullptr ? -1 : kEffectByName(manager, effect);
    if (ability.effect < 0) {
      return fail(L"impacteffect= is not an impact effect");
    }
  }
  for (const FieldName& field : kFields) {
    if (field.field != &Ability::value && Attribute(node, field.name, &text) && !Number(text, &(ability.*field.field))) {
      return fail(L"one of its numbers is not a number");
    }
  }
  const char* value = kXmlText(node + 0x14);
  text = value == nullptr ? "" : value;
  if (text.find_first_not_of(" \t\r\n") != std::string::npos && !Number(text, &ability.value)) {
    return fail(L"the text must be a factor above 0");
  }
  const bool hasStat = AttributeNode(node, "stat") != nullptr;
  if (hasStat) {
    ability.stat = StatOf(node);
  }
  if (const wchar_t* why = Problem(ability, hasStat)) {
    return fail(why);
  }
  Abilities& list = g_tags[Field<std::int32_t>(proto, 8)];
  const auto same = std::find_if(list.begin(), list.end(), [&](const Ability& other) {
    return other.hash == ability.hash && (other.on != On::kState) == (ability.on != On::kState);
  });
  if (same != list.end()) {
    return fail(L"the proto has another ability of that name");
  }
  if (list.size() == kMaxAbilities) {
    return fail(L"the proto has too many of them");
  }
  g_anyDeath = g_anyDeath || ability.on == On::kAllyDeath;
  if (ability.stat == kStatAttackRate) {
    uhc::SetRofGate(&AttackInterval, true);
  }
  if (g_log) {
    uhc::Log(L"passiveAbilities: proto %hs has %hs%ls", ProtoName(proto), ability.name.c_str(),
             ability.active > 0.0f ? L"" : L", off until a tech turns it on");
  }
  list.push_back(std::move(ability));
  return true;
}

bool ParseEffect(void*, char* effect, const char* node) {
  EffectArgs args{"", &Ability::active, "active"};
  std::string field;
  if (!Attribute(node, "ability", &args.ability) || args.ability.empty()) {
    uhc::Log(L"passiveAbilities: a PassiveAbility effect needs ability=\"name\"; effect dropped");
    return false;
  }
  if (Attribute(node, "field", &field)) {
    const auto* found = std::find_if(std::begin(kFields), std::end(kFields),
                                     [&](const FieldName& f) { return _stricmp(f.name, field.c_str()) == 0; });
    if (found == std::end(kFields)) {
      uhc::Log(L"passiveAbilities: a PassiveAbility effect has the unknown field %hs; effect dropped", field.c_str());
      return false;
    }
    args.field = found->field;
    args.fieldName = found->name;
  }
  *reinterpret_cast<std::int32_t*>(effect + 0x10) = static_cast<std::int32_t>(g_effects.size());
  g_effects.push_back(args);
  return true;
}

void ChangeByTech(char* proto, const char* base, std::int32_t field, float amount, std::uint8_t relativity, bool unapply) {
  if (field < 0 || field >= static_cast<std::int32_t>(g_effects.size())) {
    return;
  }
  const EffectArgs& args = g_effects[static_cast<std::size_t>(field)];
  const std::int32_t id = Field<std::int32_t>(proto, 8);
  const auto tags = g_tags.find(Field<std::int32_t>(base, 8));
  if (tags == g_tags.end()) {
    return;
  }
  auto [copy, added] = g_copies.try_emplace(proto, Copy{id, tags->second});
  if (!added && copy->second.id != id) {
    copy->second = Copy{id, tags->second};  // the address was another proto's copy before
  }
  bool changed = false;
  for (std::size_t i = 0; i < copy->second.abilities.size(); ++i) {
    Ability& ability = copy->second.abilities[i];
    if (_stricmp(ability.name.c_str(), args.ability.c_str()) != 0) {
      continue;
    }
    changed = true;
    float& target = ability.*args.field;
    kEffectValue(relativity, &target, tags->second[i].*args.field, amount, unapply);
    if (LogLine()) {
      uhc::Log(L"passiveAbilities: a tech changes %hs of %hs for a player's %hs: %g", args.fieldName, ability.name.c_str(),
               ProtoName(proto), static_cast<double>(target));
    }
  }
  if (!changed && LogLine()) {
    uhc::Log(L"passiveAbilities: a tech names %hs, which %hs does not have", args.ability.c_str(), ProtoName(proto));
  }
}

// ---- Armor, damage taken and attack rate ----

// The product of the unit's modifiers of up to two of our stats; false when it has none.
bool Factors(const char* unit, std::int32_t stat, float* factor, std::int32_t other = -1, float* otherFactor = nullptr) {
  const char* sub = Field<const char*>(unit, 0xB4);
  const char* list = sub == nullptr || Field<const char*>(sub, 0xC8) == nullptr ? nullptr : uhc::modifiers::ModifierList(unit);
  if (list == nullptr) {
    return false;  // it never had a modifier
  }
  bool any = false;
  auto visit = [&](const char* action) {
    const std::int32_t of = Field<std::int32_t>(action, 0x64);
    if (of == stat || (of == other && otherFactor != nullptr)) {
      *(of == stat ? factor : otherFactor) *= Field<float>(action, 0x68);
      any = true;
    }
    return true;
  };
  uhc::modifiers::WalkModifiers(list, visit, 0);
  return any;
}

// In place of the armor getter's only call, in the damage of an action on a unit. Returns the armor to use.
float __fastcall ArmorCall(const char* unit, void*, std::int32_t type, std::int32_t arg) {
  float armor = kArmor(unit, type, arg);
  float scale = 1.0f;
  float taken = 1.0f;
  if (!Factors(unit, kStatArmor, &scale, kStatDamageTaken, &taken)) {
    return armor;
  }
  if (scale != 1.0f) {
    armor = (std::min)(armor * scale, (std::max)(armor, kMaxArmor));
  }
  return taken == 1.0f ? armor : 1.0f - (1.0f - armor) * taken;
}

// The interval between attacks, in ms, divided by the unit's attack rate.
std::int32_t __stdcall AttackInterval(const char* unitAction, std::int32_t rof, uhc::RofRead) {
  const char* unit = Field<const char*>(unitAction, 0x10);
  float rate = 1.0f;
  if (unit == nullptr || !Factors(unit, kStatAttackRate, &rate) || !(rate > 0.0f)) {
    return rof;
  }
  const double interval = static_cast<double>(rof) / static_cast<double>(rate);
  return interval < 1.0 ? 1 : interval > 2.0e9 ? 2000000000 : static_cast<std::int32_t>(interval);
}

}  // namespace

namespace uhc {

Outcome ApplyPassiveAbilities(const Config& config) {
  const Config::Args* args = config.First("passiveAbilities");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") != 0) {
      Log(L"passiveAbilities: unexpected argument %hs (only \"log\"); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
    g_log = true;
  }
  // An earlier key may already have written the add-HP hook: its bytes are then ours.
  const Site* addEntry = OverhealAddHookInstalled() ? &sites::kHpSetter : &sites::kOverhealAddEntry;
  if (!VerifyAll("passiveAbilities",
                 {addEntry, &sites::kHpSetter, &sites::kMaxHitpointsGetter, &sites::kUnitAliveSlot, &sites::kIsBuilt,
                  &sites::kKnockoutTest, &sites::kXmlAttribute, &sites::kXmlText, &sites::kEffectValueApply,
                  &sites::kSnareApply, &sites::kRemoveModifier, &sites::kArmorGetterCall, &sites::kArmorGetterHead,
                  &sites::kIsA, &sites::kProtoByName, &sites::kUnitsNearPoint, &sites::kSetLifespanArm,
                  &sites::kDetonationAreaHead, &sites::kTerrainImpact, &sites::kImpactEffectByName,
                  &sites::kBStringFromId, &sites::kBStringFree}) ||
      !OnDatabaseLoad(&Reset) || !AddProtoTagHandler("PassiveAbility", &ReadTag) ||
      !AddTechProtoSubtype("PassiveAbility", &ParseEffect, &ChangeByTech) ||
      !AddRofFilter(&AttackInterval, "passiveAbilities") ||
      !AddBroadsideRofFilter(&AttackInterval, "passiveAbilities") ||
      !AddTransformObserver({&BeforeTransform, &AfterTransform}) || !AddKillObserver(&OnKill) ||
      !AddDeathObserver(&OnDeath) || !AddHpLossObserver(&HpLoss) || !InstallOverhealAddHook() || !AddWorldTick(&Tick) ||
      !WriteCall(kArmorCall, reinterpret_cast<const void*>(&ArmorCall))) {
    return Outcome::kFailed;
  }
  g_applied = true;
  Log(L"passiveAbilities: units have the abilities of their <PassiveAbility> tags (Data subtype PassiveAbility; "
      L"every player needs the same line)");
  return Outcome::kApplied;
}

}  // namespace uhc

namespace uhc::unitinfo {

// How many times as often the unit attacks now, by its ROF abilities and those of the units around it.
float PassiveAttackRate(const char* unit) {
  float rate = 1.0f;
  return g_applied && unit != nullptr && Factors(unit, kStatAttackRate, &rate) && rate > 0.0f ? rate : 1.0f;
}

// The abilities that act on the unit now, and the wait of those that had their turn: "Berserker x1.25, Second Phase 142s".
bool Passives(const char* unit, std::wstring* out) {
  const char* world = g_applied && unit != nullptr && Any() ? World() : nullptr;
  const Abilities* abilities = world == nullptr ? nullptr : AbilitiesOf(unit);
  if (world == nullptr) {
    return false;
  }
  const std::uint32_t now = Field<std::uint32_t>(world, 0x108);
  out->clear();
  const auto add = [&](const Ability& ability, const wchar_t* text) {
    std::wstring name(ability.name.begin(), ability.name.end());
    if (ability.nameId >= 0) {
      wchar_t* buffer = nullptr;
      kBStringFromId(&buffer, ability.nameId);
      if (buffer != nullptr && buffer[0] != L'\0') {
        name = buffer;
      }
      kBStringFree(&buffer);
    }
    *out += (out->empty() ? L"" : L", ") + name + L" " + text;
  };
  wchar_t text[32];
  if (abilities != nullptr) {
    for (const Ability& ability : *abilities) {
      if (ability.active <= 0.0f) {
        continue;
      }
      if (ability.on == On::kState) {
        if (char* marker = markers::Find(unit, kStat, kOwnMark | ability.hash)) {
          swprintf_s(text, L"x%.3g", static_cast<double>(AsFloat(markers::Word(marker, 2))));
          add(ability, text);
        }
      } else if (char* marker = markers::Find(unit, kStat, kEventMark | ability.hash)) {
        const std::uint32_t wait = static_cast<std::uint32_t>(ability.cooldown * 1000.0f + 0.5f);
        const std::uint32_t since = now - markers::Word(marker, 1);
        if (ability.uses > 0.0f && static_cast<float>(markers::Word(marker, 2)) >= ability.uses) {
          add(ability, L"used");
        } else if (since < wait) {
          swprintf_s(text, L"%us", (wait - since + 999) / 1000);
          add(ability, text);
        } else {
          add(ability, L"ready");
        }
      } else if (ability.on == On::kLow) {
        add(ability, L"ready");
      }
    }
  }
  // A factor from a carrier around it: its ability belongs to another proto, found by the marker's hash.
  markers::ForEach(unit, kStat, [&](char* marker) {
    const std::uint32_t word = markers::Word(marker, 0);
    if ((word & 0xFF000000) == kSpreadMark) {
      for (const auto& [id, list] : g_tags) {
        const auto found = std::find_if(list.begin(), list.end(),
                                        [&](const Ability& a) { return a.Spreads() && a.hash == (word & 0xFFFFFF); });
        if (found != list.end()) {
          swprintf_s(text, L"x%.3g", static_cast<double>(AsFloat(markers::Word(marker, 2))));
          add(*found, text);
          break;
        }
      }
    }
    return true;
  });
  return !out->empty();
}

}  // namespace uhc::unitinfo
