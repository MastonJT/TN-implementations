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
// By unit ID, never by the address of its action: a freed action's memory goes to the next one on one PC and not on another,
// and then a rider ordered again within a second would keep its old record in one game alone.
std::unordered_map<std::int32_t, Track> g_tracks;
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
bool Stalled(const char* unit, std::int32_t target, bool inRange, std::int32_t now,
             std::int32_t windowMs, float minProgress) {
  const std::int32_t unitId = Field<std::int32_t>(unit, 0x10);
  Track& t = g_tracks[unitId];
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
bool NotCloser(const char* unit, bool inRange, float distance, std::int32_t now,
               std::int32_t windowMs, float minProgress) {
  const std::int32_t unitId = Field<std::int32_t>(unit, 0x10);
  Track& t = g_tracks[unitId];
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
    if (!Stalled(unit, target, true, now, kReachWindowMs, kReachMinProgress)) {
      return 2;  // inside the max range, still walking in
    }
    ++g_blockedStrikes;
    if (g_reachLog) {
      LogLine(L"handReachCharge: %d ms, unit %d (%hs) blocked at %.2f m from target %d (approach %.2f, max %.2f): "
              L"strikes from there (%u so far)", now, Field<std::int32_t>(unit, 0x10), ProtoName(unit),
              static_cast<double>(distance), target, static_cast<double>(approach),
              static_cast<double>(Field<float>(unitAction, 0x24)), g_blockedStrikes);
    }
    g_tracks.erase(Field<std::int32_t>(unit, 0x10));
    return 1;
  }
  if (!g_retarget) {
    return 0;
  }
  const float currentDistance = Virtual<DistanceFn>(unit, 0xBC)(unit, targetUnit);
  if (!NotCloser(unit, false, currentDistance, now, kRetargetWindowMs, kRetargetMinProgress)) {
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
  g_tracks.erase(Field<std::int32_t>(unit, 0x10));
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
      L"strikes from where it stands when blocked inside its max range%ls (every player needs the same line)",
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
      L"with room around it%ls (every player needs the same line)", g_retargetLog ? L"; logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
