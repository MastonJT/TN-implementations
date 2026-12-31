// towTurn: a team in tow turns as it goes, in a curve, instead of sliding sideways while it comes round.
//
// Stock: an order sends a unit at once at full speed along its new way, while its heading follows at the proto's
// TurnRate (3 radians a second for the Fahrpanzer). The team stands well ahead of the point the unit turns about, so in
// a turn of 90 degrees the horse goes 4 m sideways in half a second, and the piece slides sideways meanwhile.
//
// towTurn <proto> <degrees a second> <metres> [<left clip> <right clip>]: in tow, a member of a moving group steps along
// its own heading, which turns toward the way no faster than that and takes a moment to get going; it slows down a little for it, and as much
// as it must when it could not reach the end of the way in such a curve. It aims well ahead on the line its place in the
// group goes along, so it comes back to that line without weaving. Behind its place it runs to catch up, at up to one
// and a half times its pace as every unit of the game does, and nobody slows down for it: only when all of a group are
// behind, as after half a turn, do its places wait, which go on by themselves. The last metre is the game's own step.
// Standing, it turns no faster either. The walk is shown at the pace of the team, which goes round that many metres
// ahead. Hitched up again, the unit takes the heading its carriage kept while it was deployed, and turns from there.
// The two clips are of the pieces the unit carries (its team): one takes over from their walk, in the middle of a stride,
// while the shafts swing them sideways. They are only drawn.
// It changes the simulation: everything here comes from the unit's and its group's own state and the world's clock.
// Hooks: hooks/towturn_hooks.asm.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../memberstep.h"
#include "../patch.h"
#include "../worldref.h"
#include "../worldtick.h"
#include "hitchbehind.h"
#include "towbend.h"
#include "towturn.h"

extern "C" {
void UhcTowTurnHoldHook();
}

namespace {

constexpr float kTwoPi = 6.283185307f;
constexpr float kStarts = 180.f, kEnds = 150.f;  // ms until a turn has its full rate, and in which it ends
constexpr float kSlows = .25f, kWide = .785f;    // so much slower with this far to turn, or more (45 degrees)
constexpr float kBehind = 2.4f;                  // with this far to turn, or more, both sides are as good (137 degrees)
constexpr float kLeast = .15f;                   // of its pace, that a unit never goes under: it would lose its way
constexpr float kAhead = 4.5f, kNear = 1.f;       // metres: how far on along the line it aims, or as far as the line is; the game's own last step
constexpr float kLags = .5f, kStops = 3.5f;      // metres behind its place: the group begins to slow down, and stands
constexpr float kWaits = .15f;                   // of its pace, that a group always keeps
constexpr float kCatches = .5f, kLets = .3f;     // of its pace: so much faster at most behind its place, and slower ahead of it
constexpr float kPerMetre = .3f, kEases = .1f;  // and the change for each metre behind, and ahead
constexpr float kRuns = .35f;                    // with this far to turn, or more, it does not run (20 degrees)
constexpr float kLeastAhead = .4f;               // of its pace, when it is far ahead with little way left
constexpr std::uintptr_t kGame = 0x00C66234;     // game; +13Ch world, whose +104h is the update's time in s
constexpr std::uint8_t kChangesMode = 42;

struct Team {
  std::string proto;
  float rate;    // radians a ms
  float reach;   // metres from the point the unit turns about to its team
  std::wstring clips[2];             // what the team shows in a turn to the left and to the right, or none
  int anims[2] = {-1, -1};           // their numbers, in this game
};

struct State {
  int last = -1;
  float heading = 0;    // at the last tick
  float rate = 0;       // of the turn, now
  float side = 0;       // and which way it goes
  bool steered = false; // the step of this update chose where it looks
  float looks = 0;      // there
  bool rests = false;   // it is on its last metre, or stands at the end of its way
  float faces = 0;      // the way its group went there
  float x = 0, z = 0;
  float swing = 0, pace = 0;  // the team's own way, sideways and forward, metres a ms, evened
  int shown = 0;        // the clip of a turn: -1 to the left, 1 to the right
  bool tow = true;      // it was in tow then
  float stood = 0;      // the heading in which it was unhitched
  bool placed = false;  // and it was, in this game
};

using GroupWayFn = const float*(__thiscall*)(const char* group);
using WayLeftFn = float(__thiscall*)(const char* group);
using WalkAnimFn = std::int32_t(__thiscall*)(const char* unit);
using MemberPaceFn = float(__thiscall*)(const char* group, const char* unit);
using ResolveFn = std::int32_t(__thiscall*)(const void* unit, void* const* name);
using ShowPartFn = bool(__thiscall*)(char* visual, int animation, int variant, int repeats);
using StringFromFn = void*(__thiscall*)(void* str, const wchar_t* text);
using StringFreeFn = void(__thiscall*)(void* str);
const auto kResolve = reinterpret_cast<ResolveFn>(uhc::sites::kMoveStartResolveAnim.va);
const auto kShowPart = reinterpret_cast<ShowPartFn>(uhc::sites::kTowTurnShowPart.va);
const auto kStringFrom = reinterpret_cast<StringFromFn>(uhc::sites::kBStringFromWide.va);
const auto kStringFree = reinterpret_cast<StringFreeFn>(uhc::sites::kBStringFree.va);
const auto kGroupWay = reinterpret_cast<GroupWayFn>(uhc::sites::kTowTurnGroupWay.va);
const auto kMemberPace = reinterpret_cast<MemberPaceFn>(uhc::sites::kTowTurnMemberPace.va);
const auto kWalkAnim = reinterpret_cast<WalkAnimFn>(uhc::sites::kMoveStartWalkAnim.va);
const auto kWayLeft = reinterpret_cast<WayLeftFn>(uhc::sites::kTowTurnWayLeft.va);

std::vector<Team> g_teams;
const char* g_held = nullptr;  // the group whose members are stepping, and how far behind the first of them is
float g_lag = 0;
std::map<int, State> g_units;

template <class T>
T Field(const void* object, std::size_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(object) + offset);
}

Team* TeamOf(const char* unit) {
  const auto* proto = unit ? Field<const char*>(unit, 0x5C) : nullptr;
  const auto* name = proto ? Field<const char*>(proto, 0x10) : nullptr;
  for (Team& t : g_teams) {
    if (name && _stricmp(t.proto.c_str(), name) == 0) return &t;
  }
  return nullptr;
}

Team* TeamInTow(const char* unit) {
  Team* team = TeamOf(unit);
  const auto* mgr = team ? Field<const char*>(unit, 0x58) : nullptr;
  return mgr && uhc::towbend::InTow(unit, mgr) ? team : nullptr;
}

float Heading(const char* unit) { return std::atan2(Field<float>(unit, 0x20), Field<float>(unit, 0x28)); }

// The unit's forward and right about its up. What its mover wants to face stays: it goes on turning there.
void Turn(char* unit, float by) {
  const float c = std::cos(by), n = std::sin(by);
  for (const std::size_t at : {0x20u, 0x38u}) {
    auto* v = reinterpret_cast<float*>(unit + at);
    const float x = v[0], z = v[2];
    v[0] = x*c + z*n;
    v[2] = z*c - x*n;
  }
}

// The number of an animation of a piece's own file, -1 if it has none of that name. The game's function takes the unit
// and looks only at its visual (+60h).
int AnimOf(const char* piece, const std::wstring& clip) {
  char owner[0x64] = {};
  std::memcpy(owner+0x60, &piece, sizeof piece);
  void* name = nullptr;
  kStringFrom(&name, clip.c_str());
  const int animation = kResolve(owner, &name);
  kStringFree(&name);
  return animation;
}

// The pieces that walk with the unit take the clip of the turn, or go back to its walk, at the same moment of the stride:
// the three clips have the same beats and the game goes from one to the other in a quarter of a second.
void ShowTurn(const State& s, Team& team, char* unit) {
  auto* visual = Field<char*>(unit, 0x60);
  const auto* now = visual ? Field<const char*>(visual, 0) : nullptr;
  if (!now || team.clips[0].empty()) return;
  const int walk = Field<int>(now, 0x14), count = std::min(Field<int>(visual, 0x28), 16);
  char* const* pieces = Field<char* const*>(visual, 0x24);
  for (int i = 0; pieces && i < count; ++i) {
    const auto* shown = pieces[i] ? Field<const char*>(pieces[i], 0) : nullptr;
    if (!shown) continue;
    const int is = Field<int>(shown, 0x14);
    const bool turning = is >= 0 && (is == team.anims[0] || is == team.anims[1]);
    if (s.shown == 0 ? !turning : !turning && is != walk) continue;
    int want = walk;
    if (s.shown != 0) {
      int& known = team.anims[s.shown > 0];
      if (known < 0) known = AnimOf(pieces[i], team.clips[s.shown > 0]);
      want = known;
    }
    if (want < 0 || want == is) continue;
    const float clock = Field<float>(pieces[i], 8);
    const int repeats = Field<std::uint8_t>(pieces[i], 0x10);  // as its walk does: without it the clip stays at its end
    if (kShowPart(pieces[i], want, 0, repeats)) *reinterpret_cast<float*>(pieces[i] + 8) = clock;
  }
}

// Which clip: the turn's while the team goes more than some 18 degrees to one side of where its shafts point.
void ChooseTurn(State& s, Team& team, char* unit, float side, float on, float ms) {
  const float share = 1.f - std::exp(-ms/60.f);
  s.swing += (side-s.swing)*share;
  s.pace += (on-s.pace)*share;
  const float size = std::abs(s.swing), most = (s.shown != 0 ? .21f : .32f)*s.pace;
  const int to = s.swing > 0 ? 1 : -1;
  s.shown = size > most && size > .0003f && (s.shown == 0 || s.shown == to) ? to : 0;
  const auto* visual = Field<const char*>(unit, 0x60);
  const auto* now = visual ? Field<const char*>(visual, 0) : nullptr;
  if (now && Field<int>(now, 0x14) != kWalkAnim(unit)) s.shown = 0;  // it runs: that has other beats
  ShowTurn(s, team, unit);
}

// How far it turns in this update, from h toward another heading: the turn takes a moment to begin and to end.
float Toward(State& s, const Team& team, float h, float to, float ms) {
  float turn = std::remainder(to-h, kTwoPi);
  // In the middle of such a turn it goes on to the side it began. A small turn of before says nothing about the side.
  if (std::abs(turn) > kBehind && std::abs(s.side) > kBehind && turn*s.side < 0) turn += std::copysign(kTwoPi, s.side);
  const float size = std::abs(turn);
  if (turn*s.side < 0) s.rate = 0;
  s.side = turn;
  s.rate = std::min({s.rate + team.rate*ms/kStarts, team.rate, size/kEnds});
  return std::copysign(std::min(s.rate*ms, size), turn);
}

void Follow(State& s, Team& team, char* unit, const char* mgr, int now) {
  if (now == s.last) return;
  const bool next = s.last >= 0 && now > s.last && now-s.last <= 250;
  const auto* action = Field<const char*>(mgr, 0x24);
  const bool tow = uhc::towbend::InTow(unit, mgr) && !(action && Field<std::uint8_t>(action, 0x60) == kChangesMode);
  float h = Heading(unit);
  const float x = Field<float>(unit, 0x14), z = Field<float>(unit, 0x1C);
  float swings = 0, goes = 0;
  if (!next) {
    s.rate = 0;
  } else if (!tow) {
    if (s.tow) {
      s.stood = s.heading;
      s.placed = true;
    }
  } else if (!s.tow) {
    if (s.placed && !uhc::hitchbehind::Listed(unit)) {  // that key has set its heading
      Turn(unit, std::remainder(s.stood-h, kTwoPi));
      h = s.stood;
    }
    s.placed = false;
    s.rate = 0;
    s.rests = false;
  } else {
    const float ms = float(now-s.last);
    if (!s.steered && std::hypot(x-s.x, z-s.z) > .02f) s.rests = false;  // it goes somewhere, by another step than a group's
    if (s.steered) {  // the game's own turn comes after the step, and would take back most of it
      Turn(unit, std::remainder(s.looks-h, kTwoPi));
      h = s.looks;
    } else if (s.rests) {  // left alone it would turn to where the last few centimetres of its way went
      const float to = s.heading + Toward(s, team, s.heading, s.faces, ms);
      Turn(unit, std::remainder(to-h, kTwoPi));
      h = std::remainder(to, kTwoPi);
    }
    const bool ours = s.steered || s.rests;
    const float turn = std::remainder(h-s.heading, kTwoPi);
    if (std::abs(turn) < 1e-5f*ms && !ours) {
      s.rate = std::max(0.f, s.rate - team.rate*ms/kStarts);
    } else {
      if (!ours) s.rate = std::min(team.rate, s.rate + team.rate*ms/kStarts);
      const float most = s.rate*ms;
      if (!ours && std::abs(turn) > most) {
        const float by = std::copysign(most, turn);
        Turn(unit, by-turn);
        h = std::remainder(s.heading+by, kTwoPi);
      }
      // The walk's pace: the way the team goes, forward with the unit and sideways round it. The step has set it for the
      // way forward and for the walk, jog or run it is shown in.
      const float side = team.reach*std::remainder(h-s.heading, kTwoPi)/ms, on = std::hypot(x-s.x, z-s.z)/ms;
      swings = side;
      goes = on;
      const float walk = Field<float>(Field<const char*>(unit, 0x5C), 0x80)/1000.f;
      auto& shown = *reinterpret_cast<float*>(unit + 0xB0);
      const float goesAt = shown > 0 && on > 0 ? on/shown : walk;  // of the clip that is shown
      if (goesAt > 0) shown = std::max(shown, std::min(1.4f, std::hypot(side, on)/std::max(goesAt, walk)));
    }
  }
  if (next && tow && s.tow) {
    if (goes == 0) goes = std::hypot(x-s.x, z-s.z)/float(now-s.last);
    ChooseTurn(s, team, unit, swings, goes, float(now-s.last));
  } else {
    s.shown = 0;
    s.swing = s.pace = 0;
  }
  s.steered = false;
  s.last = now;
  s.heading = h;
  s.x = x;
  s.z = z;
  s.tow = tow;
}

void Tick(char* world, std::int32_t) {
  static uhc::WorldRef previous;
  static int scan = -1;
  const int now = Field<int>(world, 0x108);
  if (previous != world || now < scan) {
    g_units.clear();
    for (Team& t : g_teams) t.anims[0] = t.anims[1] = -1;
    previous = world;
    scan = -1;
  }
  const auto* units = Field<char* const*>(world, 0x0C);
  const int count = std::min(Field<int>(world, 0x10), 0x40000);
  if (!units) return;
  if (scan < 0 || now-scan >= 500) {
    scan = now;
    for (int i = 0; i < count; ++i) {
      if (TeamOf(units[i])) g_units.try_emplace(Field<int>(units[i], 0x10));
    }
  }
  for (auto it = g_units.begin(); it != g_units.end();) {
    const int slot = it->first & 0x3FFFF;
    char* unit = slot < count ? units[slot] : nullptr;
    Team* team = unit && Field<int>(unit, 0x10) == it->first ? TeamOf(unit) : nullptr;
    if (!team) {
      it = g_units.erase(it);
      continue;
    }
    const auto* mgr = Field<const char*>(unit, 0x58);
    if (!mgr || Field<int>(unit, 0x6C) != -1 || Field<float>(unit, 0x64) <= 0) {  // garrisoned, or dead
      it->second.last = -1;
    } else {
      Follow(it->second, *team, unit, mgr, now);
    }
    ++it;
  }
}

}  // namespace

// The step of a member of a moving group: the unit vector it goes along, its pace, and its entry in the group.
void TowTurnStep(const char* group, char* unit, float* way, float* pace, const char* place) {
  const Team* team = *pace > 0 ? TeamInTow(unit) : nullptr;  // deployed, it goes as the game has it
  if (!team) return;
  const auto* world = Field<const char*>(*reinterpret_cast<const char* const*>(kGame), 0x13C);
  const float ms = Field<float>(world, 0x104)*1000.f, left = kWayLeft(group);
  const float* on = kGroupWay(group);
  // its place seen along the group's way and across it, and what is left of that way to where its place will be
  const float toX = Field<float>(place, 0x18)-Field<float>(unit, 0x14), toZ = Field<float>(place, 0x20)-Field<float>(unit, 0x1C);
  const float away = std::hypot(toX, toZ), along = toX*on[0] + toZ*on[2], rest = std::max(0.f, along + left);
  const float sideX = toX - on[0]*along, sideZ = toZ - on[2]*along;
  const float ahead = std::min(std::max(kAhead, std::hypot(sideX, sideZ)), rest), x = sideX + on[0]*ahead, z = sideZ + on[2]*ahead;
  if (ms <= 0) return;
  g_lag = g_held == group ? std::min(g_lag, along) : along;
  g_held = group;
  State& s = g_units[Field<int>(unit, 0x10)];
  const float h = Heading(unit);
  s.steered = true;
  s.rests = std::hypot(x, z) < .05f || (left < kNear && away < kNear);
  if (s.rests) {  // the last metre is the game's step, to its very place; it only looks where the others look
    s.faces = std::atan2(on[0], on[2]);
    s.looks = std::remainder(h + Toward(s, *team, h, s.faces, ms), kTwoPi);
    return;
  }
  const float by = Toward(s, *team, h, std::atan2(x, z), ms), more = std::abs(s.side)-std::abs(by);
  s.looks = std::remainder(h+by, kTwoPi);
  way[0] = std::sin(h+by);
  way[1] = 0;
  way[2] = std::cos(h+by);
  const float wide = std::min(1.f, more/kWide), across = more < kTwoPi/4 ? std::sin(more) : 1.f;
  // Ahead of its place it slows down so as to come to the end of the way with it, and not to stand there and wait.
  const float hurry = 1.f + std::min(along*kPerMetre, kCatches)*std::max(0.f, 1.f - more/kRuns);
  const float early = std::min(left > 0 ? std::max(rest/left, kLeastAhead) : 1.f, 1.f + std::max(along*kEases, -kLets));
  const float own = kMemberPace(group, unit)*(along > 0 ? hurry : early);
  if (own <= 0) return;
  float share = 1.f - kSlows*wide*wide*(3.f-2.f*wide);
  if (across > .05f) share = std::min(share, team->rate*1000.f*.45f*std::hypot(sideX, sideZ, rest)/across / own);
  *pace = own*std::max(share, kLeast);
}

// The pace the group is about to ease toward, [group+80h], once its members have stepped.
extern "C" void __stdcall UhcTowTurnHold(char* group) {
  if (g_held == group) {
    const auto* world = Field<const char*>(*reinterpret_cast<const char* const*>(kGame), 0x13C);
    const auto* units = Field<const char* const*>(world, 0x0C);
    const auto* members = Field<const int*>(group, 0x98);
    bool all = true;  // with other units in it, those are in their places
    for (int i = 0; i < Field<int>(group, 0x9C) && all; ++i) {
      const int slot = members[i] & 0x3FFFF;
      all = slot >= Field<int>(world, 0x10) || !units[slot] || TeamInTow(units[slot]);
    }
    if (all) *reinterpret_cast<float*>(group + 0x80) *= std::clamp((kStops-g_lag)/(kStops-kLags), kWaits, 1.f);
  }
  g_held = nullptr;
}

namespace uhc {

float towturn::Reach(const char* unit) {
  const Team* team = TeamOf(unit);
  return team ? team->reach : 0.f;
}

Outcome ApplyTowTurn(const Config& config) {
  const auto* entries = config.All("towTurn");
  if (entries == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const auto& line : *entries) {
    const bool whole = line.size() == 3 || line.size() == 5;
    const float rate = whole ? std::strtof(line[1].c_str(), nullptr) : 0.f;
    const float reach = whole ? std::strtof(line[2].c_str(), nullptr) : 0.f;
    if (!(rate >= 5.f && rate <= 1000.f) || !(reach >= 0.f && reach <= 20.f) || line[0].empty()) {
      Log(L"towTurn: expected <proto> <degrees a second, 5 to 1000> <metres to the team, 0 to 20> [<left clip> <right clip>]");
      return Outcome::kFailed;
    }
    Team team{line[0], rate*kTwoPi/360.f/1000.f, reach};
    for (std::size_t i = 3; i < line.size(); ++i) team.clips[i-3].assign(line[i].begin(), line[i].end());
    g_teams.push_back(std::move(team));
  }
  if (!VerifyAll("towTurn", {&sites::kTowTurnGroupWay,
                             &sites::kTowTurnWayLeft, &sites::kTowTurnHold, &sites::kTowTurnMemberPace, &sites::kTowTurnShowPart,
                             &sites::kMoveStartResolveAnim, &sites::kMoveStartWalkAnim, &sites::kBStringFromWide,
                             &sites::kBStringFree}) || !AddWorldTick(&Tick) ||
      !AddMemberStep("towTurn", &TowTurnStep) ||
      !WriteJmp(sites::kTowTurnHold.va, reinterpret_cast<const void*>(&UhcTowTurnHoldHook), 7)) {
    return Outcome::kFailed;
  }
  for (const Team& t : g_teams) {
    Log(L"towTurn: %hs turns at %.0f degrees a second in tow, its team %.2f m ahead", t.proto.c_str(),
        double(t.rate*1000.f*360.f/kTwoPi), double(t.reach));
  }
  return Outcome::kApplied;
}

}  // namespace uhc
