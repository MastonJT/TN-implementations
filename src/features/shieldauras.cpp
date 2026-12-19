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
