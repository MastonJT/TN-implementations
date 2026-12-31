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
//
// More tags of the aura's action, all optional: <ShieldDamageType>Ranged</ShieldDamageType> (repeatable, or several
// names in one) shares only the hits of those damage types; <ShieldReflect>0.5</ShieldReflect> deals that part of each
// shared hit back to the attacker. They are kept by {proto, action name}.
//
// The reflected damage goes through the stock function below the handlers, so nothing shares or reflects it again: two
// carriers that shoot at each other's units do not loop. It has no action, so no armor, and it is the carrier's: the
// kill counts for the carrier and its player. An attacker that is gone, dead, inside another unit or a projectile
// takes nothing. With several carriers the largest reflect counts, once.
//
// <ShieldAllies>1</ShieldAllies> also protects the units of allied players. Stock's filter of the aura update takes
// only the owner's units (0x9D0291), while its scan returns every player's: the shared filter hook (aurafilter.h) runs
// the rest of the filter's tests for an ally's unit. The alliance is asked again at every hit.
//
// Techs: the Data subtype ShieldShare changes [tactics+ACh], the field of <ModifyMultiplier>, which no stock subtype
// reaches. The share of a hit is read from the carrier's action, not from the modifier, so it is the tech's at once.
// The radius has a stock subtype, MaximumRange, but a unit's action copies its range when it is set up (0x4B3190), so
// the units already there kept the old one: the scan's call in the aura update (0x9D0443) copies it again for a Shield
// aura. ShieldReflect and ShieldAllies change those, per player's copy of the action; the techs run again after a saved
// game loads, so they are not saved.
#include <algorithm>
#include <compare>
#include <cstdint>
#include <cwctype>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "../actiontags.h"
#include "../aurafilter.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../modifiers.h"
#include "../modifytypes.h"
#include "../patch.h"
#include "../takedamage.h"
#include "../techsubtypes.h"
#include "../unitinfo.h"
#include "../unittypes.h"
#include "../worldref.h"

extern "C" void UhcShieldScanHook();  // hooks/shieldauras_hooks.asm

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
using TypeTestFn = bool(__thiscall*)(const char* proto, std::int32_t abstractIndex);
using ProtoFlagFn = bool(__thiscall*)(const char* proto, std::int32_t flag);
using ActionRangeFn = float(__thiscall*)(const char* tactics, std::int32_t key);
using EffectValueFn = void(__cdecl*)(std::uint8_t relativity, float* target, float base, float amount, bool unapply);

const auto kUnitById = reinterpret_cast<UnitByIdFn>(0x0044CC6D);
const auto kIsEnemy = reinterpret_cast<IsEnemyFn>(0x00484D2D);
const auto kIsDead = reinterpret_cast<UnitBoolFn>(0x004802C6);
const auto kActionRange = reinterpret_cast<ActionRangeFn>(0x004946D6);
const auto kEffectValue = reinterpret_cast<EffectValueFn>(0x007F892A);
const auto kProtoFlag = reinterpret_cast<ProtoFlagFn>(0x0045EE02);
const auto kIsAlly = reinterpret_cast<IsEnemyFn>(0x004707EC);  // also true for the player itself
const auto kIsBuilt = reinterpret_cast<UnitBoolFn>(0x0044DDB4);
const auto kIsAbstract = reinterpret_cast<TypeTestFn>(0x0044CAC4);
constexpr std::int32_t kFlagProjectile = 0x0A;
constexpr std::int32_t kAnyUnitType = 0x10;  // the type an aura with no type takes (0x9D02D7)
constexpr std::uint32_t kShareField = 0xAC;  // <ModifyMultiplier> in a tactics action

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

struct Target {  // one entry of an aura action's list
  std::int32_t unit;
  std::int32_t modifier;
};

struct ActionKey {
  std::int32_t proto;
  std::int32_t name;
  auto operator<=>(const ActionKey&) const = default;
};

struct Rules {  // the extra tags of one aura action
  std::vector<std::string> types;  // <ShieldDamageType>, as written
  std::uint32_t mask = 0;          // the same as bits of the damage type list; 0: every hit
  bool resolved = false;
  float reflect = 0.0f;  // <ShieldReflect>
  float allies = 0.0f;   // <ShieldAllies>
};

struct Carrier {
  char* unit = nullptr;
  const char* tactics = nullptr;  // its aura's action, the player's copy
};

struct Shield {
  std::int32_t modifier;
  float share;
  char* carrier;
  const Rules* rules;
  float reflect;
  const char* tactics;
};

// What the techs made of a tag's number, by the player's copy of the action.
class TechValues {
 public:
  float Change(const char* action, float tag, float amount, std::uint8_t relativity, bool unapply) {
    float& value = values_.try_emplace(action, tag).first->second;
    kEffectValue(relativity, &value, tag, amount, unapply);
    return value;
  }
  float Of(const char* action, float tag) const {
    const auto found = values_.empty() ? values_.end() : values_.find(action);
    return found == values_.end() ? tag : found->second;
  }
  void Clear() { values_.clear(); }

 private:
  std::unordered_map<const char*, float> values_;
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
uhc::WorldRef g_world;
TechValues g_reflects;
TechValues g_allies;
std::map<ActionKey, Rules> g_rules;  // filled while the data loads, read-only after, but for the masks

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

bool IsShieldAura(const char* action) {
  const char* tactics = Field<std::uint32_t>(action, 0) == kAuraVtable ? Field<const char*>(action, 0x04) : nullptr;
  return tactics != nullptr && Field<std::int8_t>(tactics, 0xB8) == kStatShield;
}

// Calls visit(action) for each Shield aura in the list and in the actions' children, until it returns true.
template <typename Visit>
bool AnyAura(const char* list, Visit& visit, int depth) {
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
    if ((IsShieldAura(action) && visit(action)) || AnyAura(action + 0x40, visit, depth + 1)) {
      return true;
    }
  }
  return false;
}

// The carrier's action that gave `modifier` to the unit, or nullptr.
const char* Carries(const char* carrier, std::int32_t unit, std::int32_t modifier) {
  const char* tactics = nullptr;
  auto holds = [&](const char* action) {
    const Target* targets = Field<const Target*>(action, 0x68);
    const std::int32_t n = Field<std::int32_t>(action, 0x6C);
    for (std::int32_t t = 0; targets != nullptr && t < n; ++t) {
      if (targets[t].unit == unit && targets[t].modifier == modifier) {
        tactics = Field<const char*>(action, 0x04);
        return true;
      }
    }
    return false;
  };
  const char* list = uhc::modifiers::ModifierList(carrier);
  if (list != nullptr) {
    AnyAura(list, holds, 0);
  }
  return tactics;
}

Carrier CarrierOf(const char* world, const char* unit, std::int32_t modifier) {
  if (world != g_world || g_carriers.size() > kMaxRemembered) {
    g_world = world;
    g_carriers.clear();
  }
  const std::int32_t id = UnitId(unit);
  const std::uint64_t key =
      (static_cast<std::uint64_t>(static_cast<std::uint32_t>(id)) << 32) | static_cast<std::uint32_t>(modifier);
  if (const auto found = g_carriers.find(key); found != g_carriers.end()) {
    char* carrier = kUnitById(world, found->second);
    if (const char* tactics = carrier == nullptr ? nullptr : Carries(carrier, id, modifier)) {
      return {carrier, tactics};
    }
    g_carriers.erase(found);
  }
  const std::int32_t count = Field<std::int32_t>(world, 0x10);
  char* const* table = Field<char* const*>(world, 0x0C);
  for (std::int32_t i = 0; table != nullptr && i < count; ++i) {
    if (const char* tactics = table[i] == nullptr ? nullptr : Carries(table[i], id, modifier)) {
      g_carriers[key] = UnitId(table[i]);
      return {table[i], tactics};
    }
  }
  return {};
}

// The index of a damage type in the database's list [db+44h] (count [db+48h]), -1 if absent.
std::int32_t DamageTypeIndex(const char* name) {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  const char* database = game == nullptr ? nullptr : Field<const char*>(game, 0x140);
  const auto* entries = database == nullptr ? nullptr : Field<const char* const*>(database, 0x44);
  for (std::int32_t i = 0; entries != nullptr && i < Field<std::int32_t>(database, 0x48); ++i) {
    const char* entryName = entries[i] == nullptr ? nullptr : Field<const char*>(entries[i], 4);
    if (entryName != nullptr && _stricmp(entryName, name) == 0) {
      return i;
    }
  }
  return -1;
}

const Rules* RulesOf(const char* carrier, const char* tactics) {
  const char* proto = g_rules.empty() ? nullptr : Field<const char*>(carrier, 0x5C);
  if (proto == nullptr) {
    return nullptr;
  }
  const auto found = g_rules.find({Field<std::int32_t>(proto, 0x04), Field<std::int32_t>(tactics, 0x04)});
  if (found == g_rules.end()) {
    return nullptr;
  }
  Rules& rules = found->second;
  if (!rules.resolved) {  // the first use after a data load: the list of damage types is read by then
    rules.resolved = true;
    for (const std::string& name : rules.types) {
      const std::int32_t type = DamageTypeIndex(name.c_str());
      if (type >= 0 && type < 32) {
        rules.mask |= 1u << type;
      } else {
        uhc::Log(L"shieldAuras: proto %hs: <ShieldDamageType> %hs is not a damage type; ignored",
                 Field<const char*>(proto, 0x10), name.c_str());
      }
    }
  }
  return &rules;
}

// The damage type of a hit, -1 without one (damage with no action: a trigger's).
std::int32_t TypeOf(const uhc::TakeDamageArgs& args) {
  const char* info = args.action == nullptr ? nullptr : Field<const char*>(args.action, 0x24);
  return info == nullptr ? -1 : Field<std::uint8_t>(info, 5);
}

constexpr std::int32_t kAnyType = -2;  // the panel: every carrier, whatever it shares

bool Shares(const Rules* rules, std::int32_t type) {
  return type == kAnyType || rules == nullptr || rules->mask == 0 ||
         (type >= 0 && type < 32 && (rules->mask & (1u << type)) != 0);
}

bool CoversAllies(const char* tactics, const Rules* rules) {
  return g_allies.Of(tactics, rules == nullptr ? 0.0f : rules->allies) > 0.0f;
}

// A carrier that can pay for the unit: alive, on the map, and of the same player, or of an ally when its aura covers
// them (an aura keeps a unit that was converted).
bool CanPay(const char* carrier, const char* tactics, const Rules* rules, const char* unit) {
  const char* owner = Field<const char*>(unit, 0x44);
  const char* other = Field<const char*>(carrier, 0x44);
  return owner != nullptr && other != nullptr && Field<std::int32_t>(carrier, 0x6C) == -1 &&
         Hitpoints(carrier) > 0.0f && !kIsDead(carrier) &&
         (other == owner || (CoversAllies(tactics, rules) && kIsAlly(other, Field<std::int32_t>(owner, 0))));
}

// Fills g_shields with the carriers that pay for a hit of that damage type on the unit, the largest share first.
void FindShields(const char* world, const char* unit, std::int32_t type) {
  g_shields.clear();
  const char* sub = Field<const char*>(unit, 0xB4);
  const char* list = uhc::modifiers::ModifierList(unit);
  if (sub == nullptr || Field<const char*>(sub, 0xC8) == nullptr || list == nullptr) {
    return;  // it never had a stat modifier
  }
  auto visit = [](const char* action) {
    if (Field<std::int32_t>(action, 0x64) == kStatShield) {
      g_shields.push_back({Field<std::int32_t>(action, 0x08), 0.0f, nullptr, nullptr, 0.0f, nullptr});
    }
    return true;
  };
  uhc::modifiers::WalkModifiers(list, visit, 0);
  if (g_shields.empty()) {
    return;
  }
  for (Shield& shield : g_shields) {
    const Carrier carrier = CarrierOf(world, unit, shield.modifier);
    if (carrier.unit != nullptr) {
      shield.carrier = carrier.unit;
      shield.tactics = carrier.tactics;
      shield.share = (std::min)(Field<float>(carrier.tactics, kShareField), kMaxShare);
      shield.rules = RulesOf(carrier.unit, carrier.tactics);
      shield.reflect = g_reflects.Of(carrier.tactics, shield.rules == nullptr ? 0.0f : shield.rules->reflect);
    }
  }
  std::erase_if(g_shields, [unit, type](const Shield& shield) {
    return shield.carrier == nullptr || !(shield.share > 0.0f) || !Shares(shield.rules, type) ||
           !CanPay(shield.carrier, shield.tactics, shield.rules, unit);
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

// Deals `damage` to the unit that made the hit, as the carrier's.
void Reflect(const char* world, std::int32_t attackerId, const char* carrier, float damage) {
  char* attacker = attackerId < 0 ? nullptr : kUnitById(world, attackerId);
  const char* proto = attacker == nullptr ? nullptr : Field<const char*>(attacker, 0x5C);
  const char* owner = attacker == nullptr ? nullptr : Field<const char*>(attacker, 0x44);
  const char* player = Field<const char*>(carrier, 0x44);
  const char* carrierProto = Field<const char*>(carrier, 0x5C);
  if (player == nullptr || carrierProto == nullptr || !(damage > 0.0f)) {
    return;
  }
  const std::int32_t ownerId = owner == nullptr ? -1 : Field<std::int32_t>(owner, 0);
  const wchar_t* why = nullptr;  // each can happen while its shot is in the air
  if (proto == nullptr || owner == nullptr) {
    why = L"it is gone";
  } else if (Hitpoints(attacker) <= 0.0f || kIsDead(attacker)) {
    why = L"it is dead";
  } else if (Field<std::int32_t>(attacker, 0x6C) != -1) {
    why = L"it is inside another unit";
  } else if (kProtoFlag(proto, kFlagProjectile)) {
    why = L"it is a projectile";
  } else if (ownerId != 0 && !kIsEnemy(player, ownerId)) {
    why = L"it is no longer an enemy";
  }
  if (why != nullptr) {
    if (g_log && g_logLines < kMaxLogLines) {
      ++g_logLines;
      uhc::Log(L"shieldAuras: carrier %d reflects nothing to unit %d: %ls", UnitId(carrier), attackerId, why);
    }
    return;
  }
  const float dealt = uhc::TakeDamageStock(
      attacker, {Field<std::int32_t>(player, 0), Field<std::int32_t>(carrierProto, 0x04), nullptr, UnitId(carrier),
                 1.0f, damage, 0.0f, 1, 1, 0, 0, -2, 1});
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    uhc::Log(L"shieldAuras: carrier %d (%hs) reflects %.2f to unit %d (%hs), %.1f HP left", UnitId(carrier),
             ProtoName(carrier), static_cast<double>(dealt), attackerId, ProtoName(attacker),
             static_cast<double>(Hitpoints(attacker)));
  }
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
  FindShields(world, unit, TypeOf(args));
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
  std::int32_t reflector = -1;
  float reflect = 0.0f;
  for (const Shield& shield : g_shields) {
    if (shield.reflect > reflect) {
      reflect = shield.reflect;
      reflector = UnitId(shield.carrier);
    }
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
  if (const char* carrier = reflect > 0.0f ? kUnitById(world, reflector) : nullptr) {
    Reflect(world, args.attacker, carrier, total * reflect);
  }
  g_busy = false;
  *dealt = total;
  return true;
}

void NewDatabase(char*) {
  g_rules.clear();
  g_reflects.Clear();
  g_allies.Clear();
}

void ActionTagRead(const uhc::ActionTag& tag) {
  const bool types = _wcsicmp(tag.name, L"ShieldDamageType") == 0;
  const bool allies = _wcsicmp(tag.name, L"ShieldAllies") == 0;
  if (!types && !allies && _wcsicmp(tag.name, L"ShieldReflect") != 0) {
    return;
  }
  const char* proto = Field<const char*>(tag.proto, 0x10);
  const std::int32_t name = Field<std::int32_t>(tag.action, 0x04);
  if (name < 0) {
    uhc::Log(L"shieldAuras: proto %hs: <%ls> goes after the action's <Name>; ignored", proto, tag.name);
    return;
  }
  Rules& rules = g_rules[{Field<std::int32_t>(tag.proto, 0x04), name}];
  if (!types) {
    (allies ? rules.allies : rules.reflect) = tag.text == nullptr ? 0.0f : static_cast<float>(_wtof(tag.text));
  }
  std::string word;
  for (const wchar_t* c = !types || tag.text == nullptr ? L"" : tag.text;; ++c) {
    if (*c != L'\0' && !std::iswspace(*c) && *c != L',') {
      word += static_cast<char>(*c);
      continue;
    }
    if (!word.empty()) {
      rules.types.push_back(word);
      word.clear();
    }
    if (*c == L'\0') {
      break;
    }
  }
  if (g_log) {
    uhc::Log(L"shieldAuras: proto %hs, action %d: %ls %ls", proto, name, tag.name,
             tag.text == nullptr ? L"" : tag.text);
  }
}

void ChangeShare(char* action, const char* baseAction, const char* proto, float amount, std::uint8_t relativity,
                 bool unapply) {
  if (Field<std::int8_t>(action, 0xB8) != kStatShield) {  // another aura's units keep the value they were given
    uhc::Log(L"shieldAuras: a ShieldShare effect on %hs names an action that is not a Shield aura; ignored",
             Field<const char*>(proto, 0x10));
    return;
  }
  auto* share = reinterpret_cast<float*>(action + kShareField);
  const float before = *share;
  const float base = baseAction == nullptr ? before : Field<float>(baseAction, kShareField);
  kEffectValue(relativity, share, base, amount, unapply);
  if (g_log) {
    uhc::Log(L"shieldAuras: a tech%ls changes the share of %hs from %g to %g", unapply ? L" taken back" : L"",
             Field<const char*>(proto, 0x10), static_cast<double>(before), static_cast<double>(*share));
  }
}

// A Shield aura that covers allies takes their units too: the tests the stock filter makes after the player's.
bool AllyFilter(const char* action, const char* target, bool accepted) {
  if (accepted || !IsShieldAura(action)) {
    return accepted;
  }
  const char* tactics = Field<const char*>(action, 0x04);
  const char* carrier = Field<const char*>(action, 0x10);
  const char* player = Field<const char*>(carrier, 0x44);
  const char* other = Field<const char*>(target, 0x44);
  const char* proto = Field<const char*>(target, 0x5C);
  if (player == nullptr || other == nullptr || player == other || proto == nullptr ||
      !CoversAllies(tactics, RulesOf(carrier, tactics))) {
    return false;
  }
  const std::int32_t otherId = Field<std::int32_t>(other, 0);
  if (otherId == 0 || !kIsAlly(player, otherId)) {
    return false;
  }
  const auto alive = reinterpret_cast<UnitBoolFn>(Field<std::uint32_t>(Field<const char*>(target, 0), 0xA4));
  if (!alive(target) || kIsDead(target) || !kIsBuilt(target)) {
    return false;
  }
  const std::int32_t type = Field<std::int16_t>(tactics, 0x9C);
  const std::int32_t protoId = Field<std::int16_t>(tactics, 0x9E);
  if (type < 0 && protoId < 0) {
    return kIsAbstract(proto, kAnyUnitType);
  }
  return Field<std::int32_t>(proto, 0x04) == protoId || kIsAbstract(proto, type);
}

void ChangeAllies(char* action, const char*, const char* proto, float amount, std::uint8_t relativity, bool unapply) {
  if (Field<std::int8_t>(action, 0xB8) != kStatShield) {
    return;
  }
  const auto found = g_rules.find({Field<std::int32_t>(proto, 0x04), Field<std::int32_t>(action, 0x04)});
  const float value =
      g_allies.Change(action, found == g_rules.end() ? 0.0f : found->second.allies, amount, relativity, unapply);
  if (g_log) {
    uhc::Log(L"shieldAuras: a tech%ls turns the allies of %hs %ls", unapply ? L" taken back" : L"",
             Field<const char*>(proto, 0x10), value > 0.0f ? L"on" : L"off");
  }
}

void ChangeReflect(char* action, const char*, const char* proto, float amount, std::uint8_t relativity, bool unapply) {
  if (Field<std::int8_t>(action, 0xB8) != kStatShield) {
    return;
  }
  const auto found = g_rules.find({Field<std::int32_t>(proto, 0x04), Field<std::int32_t>(action, 0x04)});
  const float value =
      g_reflects.Change(action, found == g_rules.end() ? 0.0f : found->second.reflect, amount, relativity, unapply);
  if (g_log) {
    uhc::Log(L"shieldAuras: a tech%ls makes the reflect of %hs %g", unapply ? L" taken back" : L"",
             Field<const char*>(proto, 0x10), static_cast<double>(value));
  }
}

}  // namespace

// From the hook at the scan's call in the aura update 0x9D033E: a Shield aura takes the range of its tactics action
// again, as MaximumRange techs change it. A negative range is stock's "the units inside", which stays.
extern "C" void __stdcall UhcShieldScan(char* action) {
  if (!IsShieldAura(action) || Field<float>(action, 0x24) < 0.0f) {
    return;
  }
  const float range = kActionRange(Field<const char*>(action, 0x04), -1);
  auto* held = reinterpret_cast<float*>(action + 0x24);
  if (g_log && *held != range) {
    uhc::Log(L"shieldAuras: the aura of unit %d goes from %g to %g m", UnitId(Field<const char*>(action, 0x10)),
             static_cast<double>(*held), static_cast<double>(range));
  }
  *held = range;
}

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
                                 &sites::kUnitById, &sites::kUnitIsDead, &sites::kPlayerIsEnemy,
                                 &sites::kShieldAuraShare, &sites::kAuraScanCall, &sites::kAuraScan,
                                 &sites::kActionRangeByKey, &sites::kDamageTypeLoad, &sites::kEffectValueApply,
                                 &sites::kProtoFlag, &sites::kPlayerIsAllyOrSelf, &sites::kIsBuilt,
                                 &sites::kIsAbstractIndex}) ||
      !AddModifyType(L"Shield", kStatShield) || !AddTakeDamageHandler(&OnHit) || !AddActionTagHandler(&ActionTagRead) ||
      !AddTechActionSubtype("ShieldShare", &ChangeShare) ||
      !AddTechActionSubtype("ShieldReflect", &ChangeReflect) ||
      !AddTechActionSubtype("ShieldAllies", &ChangeAllies) || !AddAuraFilter(&AllyFilter) ||
      !OnDatabaseLoad(&NewDatabase) ||
      !WriteCall(sites::kAuraScanCall.va, reinterpret_cast<const void*>(&UhcShieldScanHook))) {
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
  FindShields(world, unit, kAnyType);
  if (g_shields.empty()) {
    return false;
  }
  wchar_t text[48];
  swprintf_s(text, L"%d%% shielded", static_cast<int>((1.0f - Kept()) * 100.0f + 0.5f));
  *out = text;
  return true;
}

// How many units this one would pay for now.
bool ShieldCarrier(const char* unit, std::wstring* out) {
  const char* world = g_applied && unit != nullptr ? World() : nullptr;
  const char* list = world == nullptr ? nullptr : uhc::modifiers::ModifierList(unit);
  if (list == nullptr) {
    return false;
  }
  std::vector<std::int32_t> units;
  auto collect = [&](const char* action) {
    const Target* targets = Field<const Target*>(action, 0x68);
    const char* tactics = Field<const char*>(action, 0x04);
    const Rules* rules = RulesOf(unit, tactics);
    const bool pays = Field<float>(tactics, kShareField) > 0.0f;
    const std::int32_t n = pays ? Field<std::int32_t>(action, 0x6C) : 0;
    for (std::int32_t t = 0; targets != nullptr && t < n; ++t) {
      const char* target = kUnitById(world, targets[t].unit);
      if (target != nullptr && Hitpoints(target) > 0.0f && CanPay(unit, tactics, rules, target)) {
        units.push_back(targets[t].unit);
      }
    }
    return false;
  };
  AnyAura(list, collect, 0);
  std::sort(units.begin(), units.end());
  const auto count = std::unique(units.begin(), units.end()) - units.begin();
  if (count == 0) {
    return false;
  }
  wchar_t text[48];
  swprintf_s(text, L"protecting %d unit%ls", static_cast<int>(count), count == 1 ? L"" : L"s");
  *out = text;
  return true;
}

}  // namespace uhc::unitinfo
