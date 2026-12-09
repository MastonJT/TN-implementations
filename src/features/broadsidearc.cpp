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
// The reload of a volley both sides fired is a third longer: when the stock side has fired every slot, 0x4CEE48 gives
// each slot pair a new time, now + a random 0.25 to 1.75 x the action's rate of fire [ua+84h]; when the other side fired
// too (its slots fired since the last timing are the ones at 0), each new delay is multiplied by 1 + 1/3 x the share of
// the other side that fired (fired right / right slots + fired left / left slots - 1), so 4/3 when the whole other side
// fired, less when only part of it did, and 1 (the stock timing) when it did not fire. Integer arithmetic, from
// game state only. An ability's volley (its launch object's power flag) keeps the stock timing.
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
// 0x4CEE48: thiscall(unit action): each slot pair's next time, now + a sync random 0.25..1.75 x [ua+84h].
using TimeVolleyFn = void(__thiscall*)(char* unitAction);

const auto kMuzzle = reinterpret_cast<MuzzleFn>(0x004A98C2);
const auto kShotEffect = reinterpret_cast<ShotEffectFn>(0x004CEB37);
const auto kLaunch = reinterpret_cast<LaunchFn>(0x00499422);
const auto kUnitsNear = reinterpret_cast<UnitsNearFn>(0x004A1C55);
const auto kIsSeeable = reinterpret_cast<SeeableFn>(0x0048A9EF);
const auto kFinderReset = reinterpret_cast<FinderResetFn>(0x00492716);
const auto kFinderRun = reinterpret_cast<FinderRunFn>(0x0049A098);
const auto kTimeVolley = reinterpret_cast<TimeVolleyFn>(0x004CEE48);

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

// From the hook at 0x4C139A when every slot of the stock side has fired: 1 when it timed the next volley itself (the
// other side fired too, so the reload is stretched), 0 for the stock timing at 0x4CEF3D.
std::int32_t __stdcall UhcBroadsideVolleyTimed(char* unitAction) {
  if (!g_bothOn || unitAction == nullptr || g_both.empty()) {
    return 0;
  }
  const ActionKey key = KeyOf(unitAction);
  if (g_both.find(key) == g_both.end()) {
    return 0;
  }
  const char* world = World();
  if (world == nullptr || IsPowerVolley(Field<const char*>(unitAction, 0x94))) {
    return 0;
  }
  const std::int32_t muzzleCount = Field<std::int32_t>(unitAction, 0x6C);
  const std::int32_t timeCount = Field<std::int32_t>(unitAction, 0x78);
  const std::int32_t total = muzzleCount < timeCount ? muzzleCount : timeCount;
  std::int32_t rightCount = Field<std::int32_t>(unitAction, 0x80);
  if (rightCount > total) {
    rightCount = total;
  }
  const std::int32_t leftCount = total - rightCount;
  std::uint32_t* times = Field<std::uint32_t*>(unitAction, 0x74);
  if (times == nullptr || rightCount <= 0 || leftCount <= 0) {
    return 0;
  }
  std::int64_t firedRight = 0;
  std::int64_t firedLeft = 0;
  for (std::int32_t i = 0; i < total; ++i) {
    if (times[i] == 0) {
      ++(i < rightCount ? firedRight : firedLeft);
    }
  }
  // sides = firedRight / rightCount + firedLeft / leftCount = fired / both, from 1 (one side) to 2 (both whole sides);
  // the reload factor 1 + (sides - 1) / 3 = (2 x both + fired) / (3 x both), from 1 to 4/3.
  const std::int64_t both = static_cast<std::int64_t>(rightCount) * leftCount;
  std::int64_t fired = firedRight * leftCount + firedLeft * rightCount;
  if (fired <= both) {
    return 0;
  }
  if (fired > 2 * both) {
    fired = 2 * both;
  }
  const std::int64_t num = 2 * both + fired;
  const std::int64_t den = 3 * both;
  kTimeVolley(unitAction);
  const std::uint32_t now = static_cast<std::uint32_t>(Field<std::int32_t>(world, 0x108));
  std::uint32_t longest = 0;
  for (std::int32_t i = 0; i < timeCount; ++i) {
    if (times[i] > now) {
      const std::uint32_t delay = static_cast<std::uint32_t>((static_cast<std::int64_t>(times[i] - now) * num) / den);
      times[i] = now + delay;
      if (delay > longest) {
        longest = delay;
      }
    }
  }
  if (g_bothLog && g_bothLines < kMaxShotLines) {
    ++g_bothLines;
    const char* unit = Field<const char*>(unitAction, 0x10);
    uhc::Log(L"broadsideBothSides: %d ms unit %d (%hs/%ls) volley of %d right + %d left: reload x %.2f (rate of fire "
             L"%d ms, last cannon in %u ms)",
             static_cast<std::int32_t>(now), unit != nullptr ? Field<std::int32_t>(unit, 0x10) : -1,
             ProtoName(unit != nullptr ? Field<const char*>(unit, 0x5C) : nullptr), ActionName(key.name),
             static_cast<std::int32_t>(firedRight), static_cast<std::int32_t>(firedLeft),
             static_cast<double>(num) / static_cast<double>(den), Field<std::int32_t>(unitAction, 0x84), longest);
  }
  return 1;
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
      L"side at a target of its own, and reloads a third longer after a volley of both sides%ls",
      g_bothLog ? L"; tags and volleys logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
