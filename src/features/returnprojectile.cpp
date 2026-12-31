// returningProjectile [log]: an attack action with <ReturnProjectile>Proto</ReturnProjectile> throws a second
// projectile back to the thrower when its own stops flying (a boomerang). The second one is only seen: it flies in
// the launch's mode 2, the one of a miss that lands on nothing, which never reaches the attack applier.
//
//   <ReturnProjectile catch="0.5" curve="left" arc="0.15" hand="0.06 1.93 1.16">Proto</ReturnProjectile>
//
// in a .tactics <action> or a protoy <ProtoAction>, after its <Name>. How long the way back takes:
// - `catch` (seconds, optional) is the moment of the thrower's reload animation when the hand is ready. The way back
//   keeps the speed of the way out, and the thrower's animation is paced (kSlowest to kQuickest times its own rate) so
//   that the hand is ready when the weapon arrives; after the catch it is paced so that the reload ends when the next
//   attack is due, as the engine had it: the rate of fire stays the same. A target so near that the hand could not be
//   ready in time gets a slower way back;
// - `time` (seconds, optional, not with `catch`) is the time from the throw to the catch: the way back takes what is
//   left of it, at least 0.15 s, and the animation is left alone;
// - without either, the way back flies at the return proto's own speed.
// `curve` (optional, left or right, needs one of them) makes one narrow oval of both ways: the way out bends a little
// to the other side and ends at the stock aim, the way back bends to the side named, as the thrower sees it. `arc`
// (optional, 0 to 1, default 0.15) is the height of the way back as a part of its length (with `curve`, half of that).
// It ends at `hand`: metres to the thrower's right, up and forward (three numbers from -10 to 10); or at `height`
// alone (optional, 0 to 10, default 1.0), straight above the thrower's position.
//
// How: the launch FUN_004995C7 creates its projectile unit with one call of the unit creation (0x49969B). The hook
// there (hooks/returnprojectile_hooks.asm) makes that call itself and names the new unit when the action carries the
// tag. After each world update (worldtick.h) every flight is looked at, in the order they were thrown:
// - on the way out, until the projectile object [[unit+B4h]+CCh] loses its flying bit ([+30h] bit 1) or the unit is
//   gone: then the return proto is created where the projectile was, for the thrower's player, with the projectile
//   object the launch would give it (the unit's virtual 110h, 0x4999E5 for every stock unit), mode [+20h] = 2, no
//   target, and the flight setter FUN_004A5725 towards the thrower's hand;
// - with `curve`, on both ways: the flight setter again, towards a point of the planned curve a little ahead (the
//   launch's own call of it, 0x4999B9, is hooked to plan the way out). The aim is set far beyond that point, so a long
//   update never ends the flight on the way. A sure hit is turned to its target by the engine at every update, so the
//   way out has no target ([projectile+8] = -1) while it is steered; for its last 3 m it gets the target and the true
//   aim back, and the engine ends it as it ends any shot. The hit, the miss and the damage stay the stock ones;
// - on the way back, until it is within one step of where the hand was, or stops by itself: then the unit is removed
//   with the world's removal 0x4726B2, before the flight's own end, so no terrain impact effect plays;
// - with `catch`, the thrower's animation rate [unit+B0h] is set at every update until its next attack cycle begins.
// The thrower gone, dead or of another player by then: no way back.
//
// Both units are part of the simulation (creating one draws from the synchronized random stream), so every machine of
// a multiplayer game needs the key and the same data. A saved game does not keep the flights: one in the air at the
// save ends as a stock projectile after the load (the way out without a way back, the way back at the end of its
// flight).
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <map>
#include <string>
#include <vector>

#include "../actiontags.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../unittypes.h"
#include "../worldref.h"
#include "../worldtick.h"

extern "C" {
void UhcReturnProjectileCreateHook();  // hooks/returnprojectile_hooks.asm
void UhcReturnProjectileFlightHook();
int __stdcall UhcReturnProjectileLaunchFlight(char* projectile, const float* aim, float speed);
void __stdcall UhcReturnProjectileCreated(const char* unitAction, const char* shooter, const char* projectileUnit);
}

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +140h database
constexpr float kDefaultHeight = 1.0f;             // the way back aims this far above the thrower's position
constexpr float kDefaultArc = 0.15f;
constexpr float kMinReturnSeconds = 0.15f;
constexpr float kMinKnownSpeed = 1.0f;        // m/s; a way out that shows less was not seen flying
constexpr float kMinReturnDistance = 0.5f;  // nearer than this the catch is immediate: no way back
constexpr float kArrivalMargin = 0.3f;
constexpr float kOutBend = 0.07f;            // `curve`: how far the way out leaves the straight line, a part of it
constexpr float kOutArc = 0.05f;             // and its height, a part of its length
constexpr float kBackBend = 0.16f;           // ... and the same of the way back
constexpr float kQuickest = 2.0f;            // `catch`: the thrower's animation at most this many times its own pace,
constexpr float kSlowest = 0.4f;             // and at least this many, while it waits for the weapon
constexpr float kLookAhead = 1.2f;           // metres of the curve ahead a flight is steered to
constexpr float kSteerReach = 20.0f;         // metres: the aim of a steered flight, never reached
constexpr float kHomeIn = 3.0f;              // metres before the target where the engine takes the way out over
constexpr float kShortestBend = 5.0f;        // metres: a nearer target gets the stock way out
constexpr int kPathPoints = 33;
constexpr std::size_t kMaxFlights = 4096;   // a guard, far above any battle
constexpr unsigned kMaxInvalidLines = 50;
constexpr unsigned kMaxFlightLines = 60;    // "log"

using UnitByIdFn = char*(__thiscall*)(const char* world, std::int32_t id);
using CreateFn = char*(__thiscall*)(char* world, std::int32_t proto, std::int32_t player, const float* position,
                                    const float* forward, std::int32_t a, std::int32_t b, std::int32_t c,
                                    std::int32_t d);
using RemoveFn = void(__thiscall*)(char* world, std::int32_t id, std::int32_t a, std::int32_t b);
using ProtoIdByNameFn = std::int32_t(__thiscall*)(const char* database, const char* name);
using ProjectileSetupFn = char*(__thiscall*)(char* unit, std::int32_t shooterId, std::int32_t actionId,
                                             const char* tacticsAction, std::int32_t targetId);
using FlightFn = void(__thiscall*)(char* projectile, const float* aim, float speed, float arcHeight,
                                   std::int32_t noTurn, std::int32_t highArc);
using UnitTestFn = bool(__thiscall*)(const char* unit);
using XmlAttributeFn = bool(__thiscall*)(const void* node, const char* name, const void** out);
using XmlTextFn = const char*(__thiscall*)(const void* text);
using AnimLengthFn = float(__thiscall*)(const char* unit);
const auto kUnitById = reinterpret_cast<UnitByIdFn>(0x0044CC6D);
const auto kCreate = reinterpret_cast<CreateFn>(0x00498ACC);
const auto kRemove = reinterpret_cast<RemoveFn>(0x004726B2);
const auto kProtoIdByName = reinterpret_cast<ProtoIdByNameFn>(0x005A2346);
const auto kFlight = reinterpret_cast<FlightFn>(0x004A5725);
const auto kXmlAttribute = reinterpret_cast<XmlAttributeFn>(0x00598F37);
const auto kXmlText = reinterpret_cast<XmlTextFn>(0x00402733);
const auto kAnimLength = reinterpret_cast<AnimLengthFn>(0x004939BD);  // the shown animation's length, seconds

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

const char* Game() { return *reinterpret_cast<const char* const*>(kGameGlobal); }
const char* Database() {
  const char* game = Game();
  return game == nullptr ? nullptr : Field<const char*>(game, 0x140);
}
const char* World() {
  const char* game = Game();
  return game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
}

bool IsAlive(const char* unit) { return (*reinterpret_cast<UnitTestFn const* const*>(unit))[0xA4 / 4](unit); }

const char* ProtoName(const char* proto) {
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name != nullptr ? name : "?";
}

std::int32_t PlayerOf(const char* unit) {
  const char* player = Field<const char*>(unit, 0x44);
  return player == nullptr ? -1 : Field<std::int32_t>(player, 0);
}

// The projectile object of a projectile unit, nullptr without one.
char* ProjectileOf(const char* unit) {
  const char* holder = Field<const char*>(unit, 0xB4);
  return holder == nullptr ? nullptr : Field<char*>(holder, 0xCC);
}

bool Flying(const char* projectile) { return (Field<std::uint32_t>(projectile, 0x30) & 2u) != 0; }

// Every player's copy of a proto and of its actions keeps the proto ID [proto+4] and the action's name index
// [action+4] (as spreadAnyAccuracy's key).
struct ActionKey {
  std::int32_t proto;
  std::int32_t name;
  bool operator<(const ActionKey& other) const {
    return proto != other.proto ? proto < other.proto : name < other.name;
  }
};

struct Return {
  std::string protoName;
  std::int32_t protoId = -2;  // -2: not looked up yet; -1: no such proto (reported once)
  float seconds = -1.0f;      // from the throw to the catch; below 0: the return proto's own speed
  float catchAt = -1.0f;      // seconds into the reload animation when the weapon is caught; below 0: not paced
  int curve = 0;              // 1 left, -1 right, as the thrower sees it: the side of the way back
  float arc = kDefaultArc;
  float height = kDefaultHeight;
  float hand[2] = {0.0f, 0.0f};  // where the way back ends beside `height`: metres to the thrower's right and forward
};
std::map<ActionKey, Return> g_returns;  // cleared at each database load

struct Flight {
  std::int32_t unit;     // the projectile unit flying now
  std::int32_t thrower;
  std::int32_t player;   // the thrower's at the throw
  const char* tacticsAction;
  Return* data;
  std::uint32_t thrownAt;  // game time [world+108h], ms
  float last[3];           // where the unit was after the last update
  float aim[3];            // way back only: where it flies to
  float speed;             // of the way back, or of a curved way out
  float nearest;           // curved way back, on its last straight metre: how near its end it has been
  float outSpeed;          // the speed of the way out, read while it flies
  // A curved way: its points on the ground, the length up to each, how far the flight is, and whether it is on the
  // last straight metre.
  float path[kPathPoints][2];
  float lengthAt[kPathPoints];
  float travelled, startHeight, endHeight, bump;
  std::int32_t target;     // way out: the target, taken from the projectile while it is steered; -1 without one
  float shift[2];          // way out of a sure hit: how far the target is from the aim of the throw, on the ground
  bool curved, atEnd;
  bool back;
  // `catch`: the thrower's attack cycle and where its animation is, in seconds of the clip it shows.
  const char* unitAction;
  std::uint32_t cycleStart;  // [ua+78h]
  float clipAt, ownPace;     // ownPace: the animation's rate at the throw
  bool paced, fresh, reloading, caught;
};
std::vector<Flight> g_flights;
uhc::WorldRef g_tickWorld;
std::uint32_t g_tickStep = 0;
std::uint32_t g_tickTime = 0;
bool g_log = false;
unsigned g_invalidLines = 0;
unsigned g_flightLines = 0;
unsigned g_thrown = 0;
unsigned g_returned = 0;

void LogFlight(const wchar_t* format, ...) {
  if (!g_log || g_flightLines >= kMaxFlightLines) {
    return;
  }
  ++g_flightLines;
  wchar_t line[400];
  va_list args;
  va_start(args, format);
  vswprintf_s(line, format, args);
  va_end(args);
  uhc::Log(L"returningProjectile: %ls%ls", line,
           g_flightLines == kMaxFlightLines ? L" (last flight line of this data load)" : L"");
}

bool ParseNumber(const char* text, float low, float high, float* out) {
  if (text == nullptr || *text == '\0') {
    return false;
  }
  char* end = nullptr;
  const double value = std::strtod(text, &end);
  while (*end == ' ' || *end == '\t') {
    ++end;
  }
  if (*end != '\0' || !(value >= low) || value > high) {
    return false;
  }
  *out = static_cast<float>(value);
  return true;
}

// Three numbers with spaces or commas between them, each from -10 to 10.
bool ParseHand(const char* text, float* out) {
  if (text == nullptr) {
    return false;
  }
  for (int i = 0; i < 3; ++i) {
    char* end = nullptr;
    const double value = std::strtod(text, &end);
    if (end == text || !(value >= -10.0) || value > 10.0) {
      return false;
    }
    out[i] = static_cast<float>(value);
    text = end;
    while (*text == ' ' || *text == ',' || *text == '\t') {
      ++text;
    }
  }
  return *text == '\0';
}

void Invalid(const uhc::ActionTag& tag, const wchar_t* what) {
  if (g_invalidLines < kMaxInvalidLines) {
    ++g_invalidLines;
    uhc::Log(L"returningProjectile: %hs (%ls): <ReturnProjectile> %ls; ignored", ProtoName(tag.proto),
             tag.source == uhc::ActionSource::kTactics ? L"tactics" : L"protoy", what);
  }
}

void OnActionTag(const uhc::ActionTag& tag) {
  if (_wcsicmp(tag.name, L"ReturnProjectile") != 0) {
    return;
  }
  const ActionKey key{Field<std::int32_t>(tag.proto, 0x04), Field<std::int32_t>(tag.action, 0x04)};
  if (key.name < 0) {
    Invalid(tag, L"before the action's <name> (put <name> first)");
    return;
  }
  std::string name;
  for (const wchar_t* c = tag.text == nullptr ? L"" : tag.text; *c != L'\0'; ++c) {
    if (*c > 0x7E) {
      name.clear();
      break;
    }
    if (*c > L' ') {
      name.push_back(static_cast<char>(*c));
    }
  }
  if (name.empty()) {
    Invalid(tag, L"needs the name of a proto");
    return;
  }
  Return data;
  data.protoName = name;
  const void* attribute = nullptr;
  if (kXmlAttribute(tag.node, "time", &attribute) && attribute != nullptr &&
      !ParseNumber(kXmlText(attribute), 0.1f, 30.0f, &data.seconds)) {
    Invalid(tag, L"time needs seconds from 0.1 to 30");
    return;
  }
  attribute = nullptr;
  if (kXmlAttribute(tag.node, "catch", &attribute) && attribute != nullptr &&
      (data.seconds > 0.0f || !ParseNumber(kXmlText(attribute), 0.0f, 30.0f, &data.catchAt))) {
    Invalid(tag, L"catch needs seconds from 0 to 30, and no time");
    return;
  }
  attribute = nullptr;
  if (kXmlAttribute(tag.node, "curve", &attribute) && attribute != nullptr) {
    const char* side = kXmlText(attribute);
    data.curve = side == nullptr ? 0 : _stricmp(side, "left") == 0 ? 1 : _stricmp(side, "right") == 0 ? -1 : 0;
    if (data.curve == 0 || (!(data.seconds > 0.0f) && data.catchAt < 0.0f)) {
      Invalid(tag, L"curve needs left or right, and time or catch");
      return;
    }
  }
  attribute = nullptr;
  if (kXmlAttribute(tag.node, "arc", &attribute) && attribute != nullptr &&
      !ParseNumber(kXmlText(attribute), 0.0f, 1.0f, &data.arc)) {
    Invalid(tag, L"arc needs a number from 0 to 1");
    return;
  }
  attribute = nullptr;
  if (kXmlAttribute(tag.node, "height", &attribute) && attribute != nullptr &&
      !ParseNumber(kXmlText(attribute), 0.0f, 10.0f, &data.height)) {
    Invalid(tag, L"height needs a number from 0 to 10");
    return;
  }
  attribute = nullptr;
  if (kXmlAttribute(tag.node, "hand", &attribute) && attribute != nullptr) {
    float hand[3];
    if (!ParseHand(kXmlText(attribute), hand)) {
      Invalid(tag, L"hand needs three numbers from -10 to 10: right, up and forward of the thrower");
      return;
    }
    data.hand[0] = hand[0];
    data.height = hand[1];
    data.hand[1] = hand[2];
  }
  g_returns[key] = data;
  if (g_log) {
    uhc::Log(L"returningProjectile: %hs, action name %d: %hs comes back (time %.2f, catch %.2f, curve %ls, arc %.2f, "
             L"hand %.2f right, %.2f up, %.2f forward)",
             ProtoName(tag.proto), key.name, name.c_str(), static_cast<double>(data.seconds),
             static_cast<double>(data.catchAt),
             data.curve > 0 ? L"left" : data.curve < 0 ? L"right" : L"none", static_cast<double>(data.arc),
             static_cast<double>(data.hand[0]), static_cast<double>(data.height), static_cast<double>(data.hand[1]));
  }
}

// From the database load hook (unittypes.h), before the protos' contents are read.
void ResetForDataLoad(char*) {
  g_returns.clear();
  g_flights.clear();
  g_invalidLines = 0;
  g_flightLines = 0;
}

// The return proto's ID, looked up at the first throw (every proto is loaded by then). -1 without one.
std::int32_t ProtoIdOf(Return* data) {
  if (data->protoId == -2) {
    const char* database = Database();
    data->protoId = database == nullptr ? -1 : kProtoIdByName(database, data->protoName.c_str());
    if (data->protoId < 0) {
      data->protoId = -1;
      uhc::Log(L"returningProjectile: <ReturnProjectile>%hs</ReturnProjectile>: no such proto; nothing comes back",
               data->protoName.c_str());
    }
  }
  return data->protoId;
}

void CopyPosition(const char* unit, float* out) {
  out[0] = Field<float>(unit, 0x14);
  out[1] = Field<float>(unit, 0x18);
  out[2] = Field<float>(unit, 0x1C);
}

// Where the way back to a thrower ends: `hand` in its own frame, its right [unit+38h] and its forward [unit+20h].
void HandPoint(const char* thrower, const Return& data, float* out) {
  CopyPosition(thrower, out);
  out[0] += Field<float>(thrower, 0x38) * data.hand[0] + Field<float>(thrower, 0x20) * data.hand[1];
  out[1] += data.height;
  out[2] += Field<float>(thrower, 0x40) * data.hand[0] + Field<float>(thrower, 0x28) * data.hand[1];
}

// The lengths along flight->path, from its first point; the flight starts there. Returns the whole length.
float MeasurePath(Flight* flight) {
  flight->lengthAt[0] = 0.0f;
  for (int i = 1; i < kPathPoints; ++i) {
    const float dx = flight->path[i][0] - flight->path[i - 1][0];
    const float dz = flight->path[i][1] - flight->path[i - 1][1];
    flight->lengthAt[i] = flight->lengthAt[i - 1] + std::sqrt(dx * dx + dz * dz);
  }
  flight->travelled = 0.0f;
  flight->curved = true;
  flight->atEnd = false;
  return flight->lengthAt[kPathPoints - 1];
}

// The point of a curved way `length` metres from its start.
void PathPoint(const Flight& flight, float length, float* out) {
  int i = 1;
  while (i < kPathPoints - 1 && flight.lengthAt[i] < length) {
    ++i;
  }
  const float span = flight.lengthAt[i] - flight.lengthAt[i - 1];
  const float part = span > 1e-6f ? (length - flight.lengthAt[i - 1]) / span : 1.0f;
  const float whole = length / flight.lengthAt[kPathPoints - 1];
  out[0] = flight.path[i - 1][0] + (flight.path[i][0] - flight.path[i - 1][0]) * part;
  out[1] = flight.startHeight + (flight.endHeight - flight.startHeight) * whole +
           flight.bump * 4.0f * whole * (1.0f - whole);
  out[2] = flight.path[i - 1][1] + (flight.path[i][1] - flight.path[i - 1][1]) * part;
}

// Points a curved flight at its curve: a straight flight towards the point kLookAhead metres ahead, with its aim far
// beyond. At its end the way out (its last kHomeIn metres) gets the plain flight to its aim and its target again, and
// the way back (its last kLookAhead) a straight line through its aim, so that Step ends it there and not the engine.
// The curve of a sure hit's way out leans to where the target is now, more the nearer its end: the engine aims there
// too when it takes over.
void Steer(char* projectile, Flight* flight) {
  const float whole = flight->lengthAt[kPathPoints - 1];
  const float ahead = flight->travelled + kLookAhead;
  if (flight->travelled + (flight->back ? kLookAhead : kHomeIn) >= whole) {
    if (!flight->atEnd) {
      flight->atEnd = true;
      if (!flight->back) {
        *reinterpret_cast<std::int32_t*>(projectile + 0x08) = flight->target;
        flight->aim[0] += flight->shift[0];
        flight->aim[2] += flight->shift[1];
        kFlight(projectile, flight->aim, flight->speed, 0.0f, 0, 0);
        return;
      }
      float beyond[3];
      const float dx = flight->aim[0] - flight->last[0];
      const float dz = flight->aim[2] - flight->last[2];
      flight->nearest = std::sqrt(dx * dx + dz * dz);
      const float reach = kSteerReach / (flight->nearest > 0.05f ? flight->nearest : 0.05f);
      for (int i = 0; i < 3; ++i) {
        beyond[i] = flight->last[i] + (flight->aim[i] - flight->last[i]) * reach;
      }
      kFlight(projectile, beyond, flight->speed, 0.0f, 0, 0);
    }
    return;
  }
  float point[3];
  PathPoint(*flight, ahead, point);
  point[0] += flight->shift[0] * ahead / whole;
  point[2] += flight->shift[1] * ahead / whole;
  const float dx = point[0] - flight->last[0];
  const float dz = point[2] - flight->last[2];
  const float level = std::sqrt(dx * dx + dz * dz);
  if (level < 0.05f) {
    return;  // keeps its line until the next update
  }
  const float reach = kSteerReach / level;
  const float aim[3] = {flight->last[0] + dx * reach, flight->last[1] + (point[1] - flight->last[1]) * reach,
                        flight->last[2] + dz * reach};
  kFlight(projectile, aim, flight->speed, 0.0f, 0, 0);
}

// A way from flight->last to flight->aim: a parabola that leaves the straight line by `bend` of it, to the right of
// its direction when positive, `bump` metres high in its middle. Returns its length.
float PlanBow(Flight* flight, float distance, float bend, float bump) {
  const float dx = (flight->aim[0] - flight->last[0]) / distance;
  const float dz = (flight->aim[2] - flight->last[2]) / distance;
  for (int i = 0; i < kPathPoints; ++i) {
    const float t = static_cast<float>(i) / static_cast<float>(kPathPoints - 1);
    const float along = distance * t;
    const float across = -4.0f * bend * distance * t * (1.0f - t);
    flight->path[i][0] = flight->last[0] + dx * along - dz * across;
    flight->path[i][1] = flight->last[2] + dz * along + dx * across;
  }
  flight->startHeight = flight->last[1];
  flight->endHeight = flight->aim[1];
  flight->bump = bump;
  return MeasurePath(flight);
}

// The way out: on the side the way back does not take. `side` 1 is the thrower's left.
void PlanWayOut(Flight* flight, float distance, int side) {
  PlanBow(flight, distance, static_cast<float>(side) * kOutBend, distance * kOutArc);
}

// `catch`: the seconds of animation left until the thrower's hand is ready, at rate 1; below 0 when its cycle is not
// the throw's any more (it walks, died, attacks anew) or shows something else. `deltaMs` moves the clock of the clip.
//
// An attack with a reload animation shows its attack animation [ua+7Ch], then the reload one [ua+84h], which the engine
// starts by itself when the first ends (0x4976CB); the next cycle begins when the second ends. Their rate is
// [unit+B0h], and a write to it takes effect at once.
float HandReadyIn(Flight* flight, const char* thrower, std::int32_t deltaMs) {
  if (!flight->paced) {
    return -1.0f;
  }
  flight->paced = false;
  const char* actions = Field<const char*>(thrower, 0x58);
  const char* unitAction = actions == nullptr ? nullptr : Field<const char*>(actions, 0x24);
  const char* visual = Field<const char*>(thrower, 0x60);
  const char* shown = visual == nullptr ? nullptr : Field<const char*>(visual, 0x00);
  if (shown == nullptr || unitAction == nullptr || unitAction != flight->unitAction ||
      Field<std::uint32_t>(unitAction, 0x78) != flight->cycleStart) {
    return -1.0f;
  }
  const std::int32_t animation = Field<std::int32_t>(shown, 0x14);
  const std::int32_t reload = Field<std::int32_t>(unitAction, 0x84);
  if (reload < 0) {
    return -1.0f;
  }
  if (animation == reload && !flight->reloading) {
    flight->reloading = true;  // it has just begun
    flight->clipAt = 0.0f;
  } else if (animation != (flight->reloading ? reload : Field<std::int32_t>(unitAction, 0x7C))) {
    return -1.0f;
  } else if (!flight->fresh) {
    flight->clipAt += Field<float>(thrower, 0xB0) * static_cast<float>(deltaMs) / 1000.0f;
  }
  flight->fresh = false;
  flight->paced = true;
  const float left = flight->data->catchAt - flight->clipAt;
  return flight->reloading ? (left > 0.0f ? left : 0.0f) : kAnimLength(thrower) - flight->clipAt + flight->data->catchAt;
}

// Seconds until the thrower's next attack is due: the wait the last shot began.
float WaitLeft(const char* thrower, std::uint32_t now) {
  const char* actions = Field<const char*>(thrower, 0x58);
  return static_cast<float>(static_cast<std::int32_t>(Field<std::uint32_t>(actions, 0xB8) +
                                                      Field<std::uint32_t>(actions, 0xBC) - now)) / 1000.0f;
}

// Paces the thrower's animation so that the hand is ready when the weapon arrives, `arrives` seconds from now, and
// after the catch so that the reload ends with the wait, as the engine paced it: the rate of fire stays the same.
// Returns true once the hand has caught.
bool PaceHand(Flight* flight, char* thrower, float arrives, std::uint32_t now, std::int32_t deltaMs) {
  const float ready = HandReadyIn(flight, thrower, deltaMs);
  if (!flight->paced) {
    return true;
  }
  float pace;
  if (ready > 0.0f) {
    pace = ready / (arrives > 0.01f ? arrives : 0.01f);
    const float low = flight->ownPace * kSlowest;
    const float high = flight->ownPace * kQuickest;
    pace = pace < low ? low : pace > high ? high : pace;
  } else {
    const float wait = WaitLeft(thrower, now);
    pace = (kAnimLength(thrower) - flight->clipAt) / (wait > 0.01f ? wait : 0.01f);
    if (!(pace > 0.01f)) {
      pace = 0.01f;
    }
  }
  *reinterpret_cast<float*>(thrower + 0xB0) = pace;
  return !(ready > 0.0f);
}

// How long the way back of `length` metres takes: at the speed of the way out, but not before the hand can be ready
// nor so late that no time is left for the rest of the reload.
float CatchTime(Flight* flight, const char* thrower, float length, std::uint32_t now) {
  float left = length / (flight->outSpeed > 1.0f ? flight->outSpeed : 1.0f);
  const float ready = HandReadyIn(flight, thrower, 0);
  if (flight->paced) {
    const float latest = WaitLeft(thrower, now) - 0.2f;
    const float soonest = ready / (flight->ownPace * kQuickest);
    left = left > latest ? latest : left;
    left = left < soonest ? soonest : left;
  }
  return left > kMinReturnSeconds ? left : kMinReturnSeconds;
}

// Throws the way back of `flight` from its last position. False when nothing was created: the flight ends.
bool ThrowBack(char* world, Flight* flight, std::uint32_t now) {
  const char* thrower = kUnitById(world, flight->thrower);
  if (thrower == nullptr || !IsAlive(thrower) || PlayerOf(thrower) != flight->player) {
    LogFlight(L"the projectile of unit %d landed, the thrower is gone: no way back", flight->thrower);
    return false;
  }
  const std::int32_t proto = ProtoIdOf(flight->data);
  if (proto < 0) {
    return false;
  }
  float aim[3];
  HandPoint(thrower, *flight->data, aim);
  const float dx = aim[0] - flight->last[0];
  const float dz = aim[2] - flight->last[2];
  const float distance = std::sqrt(dx * dx + dz * dz);
  if (!(distance >= kMinReturnDistance)) {
    return false;
  }
  const float forward[3] = {dx / distance, 0.0f, dz / distance};
  char* unit = kCreate(world, proto, flight->player, flight->last, forward, 0, -1, 0, -1);
  if (unit == nullptr) {
    return false;
  }
  const std::int32_t id = Field<std::int32_t>(unit, 0x10);
  const auto setup = (*reinterpret_cast<ProjectileSetupFn const* const*>(unit))[0x110 / 4];
  char* projectile = setup(unit, flight->thrower, -1, flight->tacticsAction, -1);
  if (projectile == nullptr || Field<const char*>(projectile, 0) != unit) {
    kRemove(world, id, 0, 1);
    uhc::Log(L"returningProjectile: proto %hs got no projectile object; nothing comes back",
             flight->data->protoName.c_str());
    flight->data->protoId = -1;
    return false;
  }
  *reinterpret_cast<std::int32_t*>(projectile + 0x20) = 2;  // lands on nothing: no attack is applied
  if (!(flight->outSpeed > kMinKnownSpeed)) {
    // A target so near that the way out began and ended within one world update was never seen flying.
    kFlight(projectile, aim, -1.0f, 0.0f, 0, 0);
    flight->outSpeed = Field<float>(projectile, 0x9C);
  }
  float speed = -1.0f;  // the proto's own
  std::memcpy(flight->aim, aim, sizeof(aim));
  flight->curved = false;
  float length = distance;
  if (flight->data->curve != 0) {
    // On its way back the thrower's left is the weapon's right.
    length = PlanBow(flight, distance, static_cast<float>(flight->data->curve) * kBackBend,
                     distance * flight->data->arc / 2.0f);
  }
  if (flight->data->catchAt >= 0.0f) {
    speed = length / CatchTime(flight, thrower, length, now);
  } else if (flight->data->seconds > 0.0f) {
    const float left = flight->data->seconds - static_cast<float>(now - flight->thrownAt) / 1000.0f;
    speed = length / (left > kMinReturnSeconds ? left : kMinReturnSeconds);
  }
  if (flight->curved) {
    flight->speed = speed;
    flight->back = true;
    flight->shift[0] = flight->shift[1] = 0.0f;
    Steer(projectile, flight);
  } else {
    kFlight(projectile, aim, speed, distance * flight->data->arc, 0, 0);
  }
  if (!Flying(projectile)) {
    kRemove(world, id, 0, 1);
    return false;
  }
  flight->unit = id;
  flight->back = true;
  flight->speed = Field<float>(projectile, 0x9C);
  ++g_returned;
  LogFlight(L"way back to unit %d: unit %d (%hs) from (%.1f, %.1f), %.1f m at %.1f m/s, %u ms after the throw, "
            L"%.1f m of curve",
            flight->thrower, id, flight->data->protoName.c_str(), static_cast<double>(flight->last[0]),
            static_cast<double>(flight->last[2]), static_cast<double>(distance), static_cast<double>(flight->speed),
            now - flight->thrownAt,
            static_cast<double>(flight->curved ? flight->lengthAt[kPathPoints - 1] : 0.0f));
  return true;
}

// One flight after a world update. False when it is over.
bool Step(char* world, Flight* flight, std::uint32_t now, std::int32_t deltaMs) {
  if (flight->caught) {  // only the thrower's animation is left
    char* thrower = kUnitById(world, flight->thrower);
    return thrower != nullptr && IsAlive(thrower) && !PaceHand(flight, thrower, 0.0f, now, deltaMs);
  }
  char* unit = kUnitById(world, flight->unit);
  char* projectile = unit == nullptr ? nullptr : ProjectileOf(unit);
  const bool flying = projectile != nullptr && Field<const char*>(projectile, 0) == unit && Flying(projectile);
  if (unit != nullptr) {
    const float x = flight->last[0];
    const float z = flight->last[2];
    CopyPosition(unit, flight->last);
    if (flight->curved && flying) {
      flight->travelled += std::sqrt((flight->last[0] - x) * (flight->last[0] - x) +
                                     (flight->last[2] - z) * (flight->last[2] - z));
      const char* target = flight->back || Field<std::int32_t>(projectile, 0x20) != 1
                               ? nullptr
                               : kUnitById(world, flight->target);
      if (target != nullptr && !flight->atEnd) {
        flight->shift[0] = Field<float>(target, 0x14) - flight->aim[0];
        flight->shift[1] = Field<float>(target, 0x1C) - flight->aim[2];
      }
      if (deltaMs > 0) {
        Steer(projectile, flight);
      }
    }
  }
  if (flying && !flight->back) {
    flight->outSpeed = Field<float>(projectile, 0x9C);
  }
  if (flight->paced) {
    char* thrower = kUnitById(world, flight->thrower);
    if (thrower == nullptr || !IsAlive(thrower)) {
      flight->paced = false;
    } else {
      const float dx = flight->aim[0] - flight->last[0];
      const float dz = flight->aim[2] - flight->last[2];
      const float left = flight->curved ? flight->lengthAt[kPathPoints - 1] - flight->travelled
                                        : std::sqrt(dx * dx + dz * dz);
      float arrives = left / (flight->back ? flight->speed : flight->outSpeed > 1.0f ? flight->outSpeed : 1.0f);
      if (!flight->back) {  // the way back is still to come, about as long as the way out
        float hand[3];
        HandPoint(thrower, *flight->data, hand);
        const float hx = hand[0] - flight->aim[0];
        const float hz = hand[2] - flight->aim[2];
        arrives += 1.07f * std::sqrt(hx * hx + hz * hz) / (flight->outSpeed > 1.0f ? flight->outSpeed : 1.0f);
      }
      PaceHand(flight, thrower, arrives, now, deltaMs);
    }
  }
  if (!flight->back) {
    return flying || ThrowBack(world, flight, now);
  }
  if (!flying) {
    LogFlight(L"the way back to unit %d stopped by itself at (%.1f, %.1f), %u ms after the throw", flight->thrower,
              static_cast<double>(flight->last[0]), static_cast<double>(flight->last[2]), now - flight->thrownAt);
    return false;
  }
  if (flight->curved && !flight->atEnd) {
    return true;
  }
  const float step = flight->speed * static_cast<float>(deltaMs > 0 ? deltaMs : 0) / 1000.0f;
  const float dx = flight->aim[0] - flight->last[0];
  const float dz = flight->aim[2] - flight->last[2];
  const float left = std::sqrt(dx * dx + dz * dz);
  // A curved way is taken in the update before the one that would reach its end (or pass it, when that one is longer
  // than this), so the last sight of it is less than a step from the hand.
  const bool passed = flight->curved && left > flight->nearest;
  flight->nearest = left;
  if (passed || left <= step + (flight->curved ? 0.0f : kArrivalMargin)) {
    kRemove(world, flight->unit, 0, 1);
    LogFlight(L"unit %d caught its projectile %u ms after the throw, %.2f m from the hand (%.2f m in this update of "
              L"%d ms); its animation is %.2f s into the %ls (catch %.2f)",
              flight->thrower, now - flight->thrownAt, static_cast<double>(left), static_cast<double>(step), deltaMs,
              static_cast<double>(flight->clipAt),
              !flight->paced ? L"clip, not paced" : flight->reloading ? L"reload" : L"attack",
              static_cast<double>(flight->data->catchAt));
    flight->caught = true;
    return flight->paced;
  }
  return true;
}

// After each world update. Another game (a new or loaded one can reuse the world's address: the step count
// [world+F8h] goes up by more than 1, or the game time goes back, as spreadAnyAccuracy's test) forgets the flights.
void Tick(char* world, std::int32_t deltaMs) {
  if (world != World()) {
    return;
  }
  const std::uint32_t step = Field<std::uint32_t>(world, 0xF8);
  const std::uint32_t now = Field<std::uint32_t>(world, 0x108);
  if (world != g_tickWorld || step - g_tickStep > 1 || now < g_tickTime) {
    g_flights.clear();
  }
  g_tickWorld = world;
  g_tickStep = step;
  g_tickTime = now;
  std::size_t kept = 0;
  for (std::size_t i = 0; i < g_flights.size(); ++i) {
    Flight flight = g_flights[i];
    if (Step(world, &flight, now, deltaMs)) {
      g_flights[kept++] = flight;
    }
  }
  g_flights.resize(kept);
}

}  // namespace

// From the hook at the launch's unit creation: the projectile unit of a shot by `shooter` with `unitAction`.
extern "C" void __stdcall UhcReturnProjectileCreated(const char* unitAction, const char* shooter,
                                                     const char* projectileUnit) {
  if (unitAction == nullptr || shooter == nullptr || projectileUnit == nullptr || g_returns.empty()) {
    return;
  }
  const char* action = Field<const char*>(unitAction, 0x04);
  const char* proto = Field<const char*>(shooter, 0x5C);
  if (action == nullptr || proto == nullptr) {
    return;
  }
  const auto found = g_returns.find(ActionKey{Field<std::int32_t>(proto, 0x04), Field<std::int32_t>(action, 0x04)});
  const char* world = World();
  if (found == g_returns.end() || world == nullptr || g_flights.size() >= kMaxFlights) {
    return;
  }
  Flight flight = {};
  flight.unit = Field<std::int32_t>(projectileUnit, 0x10);
  flight.thrower = Field<std::int32_t>(shooter, 0x10);
  flight.player = PlayerOf(shooter);
  flight.tacticsAction = action;
  flight.data = &found->second;
  flight.thrownAt = Field<std::uint32_t>(world, 0x108);
  CopyPosition(projectileUnit, flight.last);
  std::memcpy(flight.aim, flight.last, sizeof(flight.aim));
  if (found->second.catchAt >= 0.0f) {
    flight.unitAction = unitAction;
    flight.cycleStart = Field<std::uint32_t>(unitAction, 0x78);
    flight.ownPace = Field<float>(shooter, 0xB0);
    flight.clipAt = static_cast<float>(flight.thrownAt - flight.cycleStart) / 1000.0f * flight.ownPace;
    flight.paced = flight.fresh = flight.ownPace > 0.0f;
    LogFlight(L"unit %d: cycle began %u ms before the throw, animation %.2f s of %.2f s at rate %.3f", flight.thrower,
              flight.thrownAt - flight.cycleStart, static_cast<double>(flight.clipAt),
              static_cast<double>(kAnimLength(shooter)), static_cast<double>(flight.ownPace));
  }
  g_flights.push_back(flight);
  ++g_thrown;
  LogFlight(L"unit %d (%hs) threw unit %d; %hs comes back", flight.thrower, ProtoName(proto), flight.unit,
            found->second.protoName.c_str());
}

// From the hook at the launch's flight call: `projectile` is about to fly to `aim` at `speed` (-1: its proto's own).
// For the projectile the creation hook has just noted, with `curve`: starts the curved way out and returns 1; the
// hook then leaves the stock call out. 0: the stock flight.
extern "C" int __stdcall UhcReturnProjectileLaunchFlight(char* projectile, const float* aim, float speed) {
  if (projectile == nullptr || aim == nullptr || g_flights.empty()) {
    return 0;
  }
  const char* unit = Field<const char*>(projectile, 0);
  Flight& flight = g_flights.back();
  if (unit == nullptr || flight.back || flight.unit != Field<std::int32_t>(unit, 0x10) || flight.data->curve == 0) {
    return 0;
  }
  CopyPosition(unit, flight.last);
  std::memcpy(flight.aim, aim, sizeof(flight.aim));
  const float dx = aim[0] - flight.last[0];
  const float dz = aim[2] - flight.last[2];
  const float distance = std::sqrt(dx * dx + dz * dz);
  if (!(distance >= kShortestBend)) {
    return 0;
  }
  kFlight(projectile, aim, speed, 0.0f, 0, 0);
  if (!Flying(projectile)) {
    return 1;
  }
  flight.speed = Field<float>(projectile, 0x9C);
  flight.outSpeed = flight.speed;
  // With a target the engine turns a sure hit towards it at every update, which undoes the bend.
  flight.target = Field<std::int32_t>(projectile, 0x08);
  *reinterpret_cast<std::int32_t*>(projectile + 0x08) = -1;
  PlanWayOut(&flight, distance, flight.data->curve);
  Steer(projectile, &flight);
  return 1;
}

namespace uhc {

Outcome ApplyReturningProjectile(const Config& config) {
  const Config::Args* args = config.First("returningProjectile");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else {
      Log(L"returningProjectile: unexpected argument %hs (expected: [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll("returningProjectile",
                 {&sites::kReturnProjectileCreate, &sites::kReturnProjectileLaunchFlight, &sites::kUnitCreate,
                  &sites::kUnitRemoveHead, &sites::kUnitById, &sites::kProtoByName, &sites::kProjectileSetup,
                  &sites::kProjectileFlight, &sites::kXmlAttribute, &sites::kXmlText}) ||
      !OnDatabaseLoad(&ResetForDataLoad) || !AddActionTagHandler(&OnActionTag) || !AddWorldTick(&Tick)) {
    return Outcome::kFailed;
  }
  if (!WriteJmp(sites::kReturnProjectileCreate.va, reinterpret_cast<const void*>(&UhcReturnProjectileCreateHook),
                5) ||
      !WriteJmp(sites::kReturnProjectileLaunchFlight.va,
                reinterpret_cast<const void*>(&UhcReturnProjectileFlightHook), 5)) {
    return Outcome::kFailed;
  }
  Log(L"returningProjectile: an action with <ReturnProjectile>Proto</ReturnProjectile> gets that proto thrown back "
      L"to the thrower when its projectile lands, with no damage%ls (every player needs the same line)",
      g_log ? L"; flights logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
