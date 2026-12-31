#include "towbend.h"

#include <Windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "../evenpace.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../worldref.h"
#include "../worldtick.h"

namespace {

constexpr float kTwoPi = 6.283185307f, kHalfPi = 1.570796327f;
constexpr std::uint8_t kIdle = 7, kChangesMode = 42;
constexpr std::uintptr_t kGame = 0x00C66234;

std::unordered_map<int, float> g_placed;  // units about to be set elsewhere, and the heading they will have

using UnitByIdFn = char*(__thiscall*)(char* world, std::int32_t id);
using ShowAnimFn = bool(__thiscall*)(char* unit, std::int32_t animation, std::int32_t variant, void* action);
using TacticAnimFn = std::int32_t(__thiscall*)(const char* unit);

const auto kUnitById = reinterpret_cast<UnitByIdFn>(uhc::sites::kUnitById.va);
const auto kShowAnim = reinterpret_cast<ShowAnimFn>(uhc::sites::kMoveStartShowAnim.va);
const auto kWalkAnim = reinterpret_cast<TacticAnimFn>(uhc::sites::kMoveStartWalkAnim.va);

template <class T>
T Field(const void* object, std::size_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(object) + offset);
}

// The unit's idle action, whose [78h] is the animation shown instead of its own while it is not -1.
char* IdleAction(const char* mgr) {
  char* action = Field<char*>(mgr, 0x24);
  return action != nullptr && Field<std::uint8_t>(action, 0x60) == kIdle ? action : nullptr;
}

// How far the piece bends at the hitch. The game keeps the direction the piece had ([visual+6Ch], a vector) and
// brings it 3 % nearer to the unit's at every update, so the angle goes by the frame rate. Here it goes by the
// world's clock, up to a right angle, or by the way the hitch has gone (towBend). Only the drawing reads it.
constexpr float kBendTime = 650.f;  // ms: a turn back on itself at 170 degrees a second bends it 90
constexpr float kStraightTime = 140.f, kStraightSpeed = .0045f;  // once it has turned: straight in half a second
constexpr float kNearer = .97f;
// A piece that rolls: its axle, this far behind the hitch, only goes where its wheels point, so the way the hitch
// goes turns it. The front wheels of a wagon do not turn further than this.
constexpr float kAxle = 1.7f, kMostRolling = 1.134f;  // metres; 65 degrees
constexpr float kJump = 1.5f;                         // metres in one tick: it was placed there, not driven
// Where it stops it comes round behind the team, no faster than the team turns, so that nobody ends beside their piece.
constexpr float kSettleTime = 220.f, kSettleSpeed = .0011f;  // ms; radians a ms, 63 degrees a second
constexpr float kStands = .0006f;                            // metres a ms: slower than this it begins to

void Bend(uhc::towbend::State& t, const char* unit, float heading, float turn, int ms, bool changing = false) {
  auto* visual = Field<char*>(unit, 0x60);
  if (!visual) return;
  auto* late = reinterpret_cast<float*>(visual + 0x6C);
  const float x = Field<float>(unit, 0x14), z = Field<float>(unit, 0x1C), dx = x-t.x, dz = z-t.z;
  t.x = x;
  t.z = z;
  if (ms < 0) {
    t.bend = late[0] == 0 && late[2] == 0 ? 0.f : std::remainder(heading-std::atan2(late[0], late[2]), kTwoPi);
  } else if (t.rolls && (!t.hitched || changing)) {
    const float back = std::min(std::abs(t.bend)*(1.f-std::exp(-float(ms)/kStraightTime)), kStraightSpeed*float(ms));
    t.bend -= std::copysign(back, t.bend);
  } else if (t.rolls) {
    t.bend += turn;
    const float piece = heading + t.stand.off - t.bend, way = std::hypot(dx, dz);
    if (way < kJump) t.bend -= (dx*std::cos(piece) - dz*std::sin(piece))/kAxle;
    const float stands = ms > 0 ? std::max(0.f, 1.f - way/(kStands*float(ms))) : 0.f;
    t.bendRate += (stands-t.bendRate)*(1.f-std::exp(-float(ms)/120.f));
    const float back = std::min(std::abs(t.bend)*(1.f-std::exp(-float(ms)/kSettleTime)), kSettleSpeed*float(ms));
    t.bend -= std::copysign(back*t.bendRate, t.bend);
  } else {
    // From one pace to the other over some 100 ms, so that the piece does not jerk as the turn ends.
    const float want = std::abs(turn) < .0005f*float(ms) ? 1.f/kStraightTime : 1.f/kBendTime;
    t.bendRate += (want-t.bendRate)*(1.f-std::exp(-float(ms)/60.f));
    t.bend += turn;
    const float back = std::min(std::abs(t.bend)*(1.f-std::exp(-t.bendRate*float(ms))), kStraightSpeed*float(ms));
    t.bend -= std::copysign(back, t.bend);
  }
  const float most = t.rolls ? kMostRolling : kHalfPi;
  t.bend = std::clamp(t.bend, -most, most);
  const float before = heading - t.bend/kNearer;
  late[0] = std::sin(before);
  late[1] = 0;
  late[2] = std::cos(before);
}

}  // namespace

namespace uhc::towbend {

// A unit that arrives before it has turned all the way is given its idle animation while the game goes on turning
// it, so its team glides round. They keep walking until the turn ends. The world's clock and the unit's heading
// decide it, for every player's units: the same on every machine.
void Follow(State& t, int id, char* unit, const char* mgr, int now, const wchar_t* key) {
  const float h = std::atan2(Field<float>(unit, 0x20), Field<float>(unit, 0x28));
  if (now == t.last) {
    if (t.rolls) Hold(t.stand, unit, nullptr);
    return Bend(t, unit, h, 0, 0);
  }
  const auto set = g_placed.find(id);
  const bool placed = set != g_placed.end() && std::abs(std::remainder(h-set->second, kTwoPi)) < kHalfPi;
  if (placed) {
    g_placed.erase(set);
    if (auto* visual = Field<char*>(unit, 0x60)) {
      *reinterpret_cast<float*>(visual + 0x6C) = std::sin(h);
      *reinterpret_cast<float*>(visual + 0x74) = std::cos(h);
    }
  }
  const bool next = !placed && t.last >= 0 && now > t.last && now-t.last <= 250;
  const float turn = next ? std::remainder(h-t.heading, kTwoPi) : 0.f;
  const int ms = next ? now-t.last : -1;
  const auto* action = Field<const char*>(mgr, 0x24);
  const bool changing = action && Field<std::uint8_t>(action, 0x60) == kChangesMode;
  float front = 0;
  if (t.rolls) {
    const bool moves = next && std::hypot(Field<float>(unit, 0x14)-t.x, Field<float>(unit, 0x1C)-t.z) > .0003f*float(ms);
    const Doing doing{t.hitched, changing, moves, turn, ms};
    front = Hold(t.stand, unit, &doing);
  }
  Bend(t, unit, h, turn+front, ms, changing);
  t.yaw += turn+front;  // the team's own turn
  t.late = next ? t.yaw - (t.yaw-t.late)*std::exp(-float(now-t.last)/40.f) : t.yaw;
  const bool turns = std::abs(turn+front) > .0003f*float(ms);  // 17 degrees a second
  t.still = turns || !next ? 0 : t.still+ms;
  t.heading = h;
  t.last = now;
  const auto* visual = Field<const char*>(unit, 0x60);
  const auto* model = visual ? Field<const char*>(visual, 0) : nullptr;
  auto* idle = IdleAction(mgr);
  if (!model || !idle || (t.stand.has && !t.hitched)) {  // an order has its own animation, and a turret turns alone
    t.walk = false;
    return;
  }
  auto& instead = *reinterpret_cast<int*>(idle + 0x78);
  if (t.walk) {
    if (t.still > 120) {  // the unit does not turn at every tick
      t.walk = false;
      if (instead == t.anim) instead = -1;  // and the game goes back to its own
    }
    return;
  }
  if (t.anim >= 0 && instead == t.anim) instead = -1;  // an order cut the last one short
  if (instead != -1 || std::abs(t.yaw-t.late) < .05f || !turns) return;  // 3 degrees
  const int walk = kWalkAnim(unit);
  if (Field<int>(model, 0x14) != walk && !kShowAnim(unit, walk, 0, nullptr)) return;
  *reinterpret_cast<float*>(unit + 0xB0) = 1.f;  // its pace: the game's own follows the unit's speed, now none
  instead = t.anim = walk;
  t.walk = true;
  static int told = 0;
  if (told < 12) {
    ++told;
    Log(L"%ls on unit %d at %d ms, walks until it has turned", key, id, now);
  }
}

void Placed(int id, float heading) { g_placed[id] = heading; }

void Rest(State& t) {
  t.last = -1;
  t.walk = false;
}

void TakeBack(State& t, const char* mgr) {
  if (t.anim < 0) return;
  if (auto* idle = IdleAction(mgr)) {
    if (Field<int>(idle, 0x78) == t.anim) *reinterpret_cast<int*>(idle + 0x78) = -1;
    t.anim = -1;
  }
}

// The number of the tactic name Limber, -1 if no tactics file has it. The names are read again in each game.
int LimberName() {
  static uhc::WorldRef previous;
  static int seen = -1, limber = -1;
  const auto* game = *reinterpret_cast<const char* const*>(kGame);
  const auto* world = game ? Field<const char*>(game, 0x13C) : nullptr;
  const auto* database = game ? Field<const char*>(game, 0x140) : nullptr;
  if (!world || !database) return -1;
  const int now = Field<int>(world, 0x108);
  if (world != previous || now < seen) {
    previous = world;
    limber = -1;
    const auto* names = Field<const wchar_t* const*>(database, 0x1FF0);
    for (int i = 0, count = Field<int>(database, 0x1FF4); names && i < count && limber < 0; ++i) {
      if (names[i] && _wcsicmp(names[i], L"Limber") == 0) limber = i;
    }
  }
  seen = now;
  return limber;
}

bool InTow(const char* unit, const char* mgr) {
  const auto* set = Field<const char*>(Field<const char*>(unit, 0x5C), 0x44);
  const auto* tactics = set ? Field<const char* const*>(set, 0x10) : nullptr;
  const int limber = LimberName(), now = Field<int>(mgr, 0xA8);
  bool any = false;
  for (int i = 0, count = tactics ? Field<int>(set, 0x14) : 0; i < count; ++i) {
    if (!tactics[i] || Field<int>(tactics[i], 8) != limber) continue;
    if (i == now) return true;
    any = true;
  }
  return !any;
}

}  // namespace uhc::towbend

namespace {

// Built once at startup, before the first tick.
std::vector<std::string> g_protos;
std::unordered_map<int, uhc::towbend::State> g_units;

bool Listed(const std::vector<std::string>& list, const char* name) {
  return std::any_of(list.begin(), list.end(), [name](const std::string& p) { return _stricmp(p.c_str(), name) == 0; });
}

bool Bends(const char* unit) {
  const auto* proto = unit ? Field<const char*>(unit, 0x5C) : nullptr;
  const auto* name = proto ? Field<const char*>(proto, 0x10) : nullptr;
  return name && Listed(g_protos, name);
}

void Tick(char* world, std::int32_t) {
  static uhc::WorldRef previous;
  static int scan = -1;
  const int now = Field<std::int32_t>(world, 0x108);
  const bool fresh = previous != world || now < scan;
  uhc::towbend::ClearStands(fresh);
  if (fresh) {
    g_units.clear();
    previous = world;
    scan = -1;
  }
  if (scan < 0 || now-scan >= 500) {
    scan = now;
    std::erase_if(g_units, [world](const auto& entry) { return !Bends(kUnitById(world, entry.first)); });
    const auto* units = Field<const char* const*>(world, 0x0C);
    const int count = std::min(Field<int>(world, 0x10), 0x40000);
    for (int i = 0; units && i < count; ++i) {
      if (Bends(units[i])) g_units[Field<int>(units[i], 0x10)].rolls = true;
    }
  }
  for (auto& [id, t] : g_units) {
    char* unit = kUnitById(world, id);
    const auto* mgr = Bends(unit) ? Field<const char*>(unit, 0x58) : nullptr;
    if (!mgr || Field<int>(unit, 0x6C) != -1) {
      uhc::towbend::Rest(t);
      continue;
    }
    if (Field<float>(unit, 0x64) <= 0) {  // it falls as bent as it was
      if (t.last >= 0) Bend(t, unit, std::atan2(Field<float>(unit, 0x20), Field<float>(unit, 0x28)), 0, 0);
      uhc::towbend::Hold(t.stand, unit, nullptr);
      continue;
    }
    static bool seen = false;
    if (!seen) {
      seen = true;
      uhc::Log(L"towBend: follows unit %d", id);
    }
    t.hitched = uhc::towbend::InTow(unit, mgr);
    uhc::towbend::Follow(t, id, unit, mgr, now, L"towBend:");
  }
}

}  // namespace

namespace uhc {

bool towbend::Listed(const char* unit) { return Bends(unit); }

Outcome ApplyTowBend(const Config& config) {
  const auto* entries = config.All("towBend");
  if (entries == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const auto& line : *entries) {
    if (line.empty() || std::any_of(line.begin(), line.end(), [](const std::string& name) { return name.empty(); })) {
      Log(L"towBend: expected <proto> [<proto> ...]");
      return Outcome::kFailed;
    }
    g_protos.insert(g_protos.end(), line.begin(), line.end());
  }
  if (!VerifyAll("towBend", {&sites::kUnitById, &sites::kMoveStartShowAnim, &sites::kMoveStartWalkAnim}) ||
      !towbend::PrepareStands() || !AddWorldTick(&Tick) || !AddEvenPace("towBend", &Bends)) {
    return Outcome::kFailed;
  }
  for (const auto& proto : g_protos) {
    Log(L"towBend: %hs", proto.c_str());
  }
  return Outcome::kApplied;
}

}  // namespace uhc
