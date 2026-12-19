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
