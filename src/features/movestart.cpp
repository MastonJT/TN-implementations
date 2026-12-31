#include "../features.h"

#include <Windows.h>
#include <DirectXMath.h>
#include <intrin.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "../generated/sites.h"
#include "../grannyhooks.h"
#include "../log.h"
#include "../patch.h"
#include "../worldref.h"
#include "../worldtick.h"
#include "towbend.h"

namespace {

constexpr std::uintptr_t kGame = 0x00C66234;
constexpr std::uintptr_t kMoveReturn = 0x00833670;
constexpr std::uintptr_t kUiMoveReturn = 0x008461BC;
constexpr std::uint8_t kIdle = 7;
constexpr std::uint8_t kMove = 8;
constexpr std::uint8_t kMoveByGroup = 9;
constexpr std::uint8_t kAttack = 15;
constexpr std::uint8_t kCinematic = 0x26;
constexpr std::int32_t kStartTimeoutMs = 1200;
constexpr std::int32_t kEndTimeoutMs = 8000;

using QueueFn = void(__fastcall*)(void* queue, void*, char* command, std::int32_t a, std::int32_t b);
using UnitByIdFn = char*(__thiscall*)(char* world, std::int32_t id);
using StringFromFn = void(__thiscall*)(void** string, const wchar_t* text);
using StringFreeFn = void(__thiscall*)(void** string);
using ResolveFn = std::int32_t(__thiscall*)(const char* unit, void* const* name);
using SendAnimFn = void(__thiscall*)(char* game, std::int32_t player, std::int32_t unit,
                                     std::int32_t animation, std::int32_t variant, std::int32_t loop,
                                     std::int32_t event, std::int32_t noIdlePop);
using DeleteCommandFn = void(__thiscall*)(char* command, int deleteMemory);

extern "C" void UhcMoveStartQueueStock();
extern "C" void UhcMoveStartQueueHook();

const auto kUnitById = reinterpret_cast<UnitByIdFn>(uhc::sites::kUnitById.va);
const auto kStringFrom = reinterpret_cast<StringFromFn>(uhc::sites::kBStringFromWide.va);
const auto kStringFree = reinterpret_cast<StringFreeFn>(uhc::sites::kBStringFree.va);
const auto kResolve = reinterpret_cast<ResolveFn>(uhc::sites::kMoveStartResolveAnim.va);
const auto kSendAnim = reinterpret_cast<SendAnimFn>(uhc::sites::kMoveStartSendAnim.va);

template <class T>
T Field(const void* object, std::size_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(object) + offset);
}

struct Motion {
  std::string proto;
  std::wstring tactic, start, stop, left, right;
  std::wstring combat;  // the start clip for an order given while the unit attacks
  bool steps = false;
  bool blend = false;
};

// Built once at startup, before the command and tick callbacks are registered.
std::vector<Motion> g_motions;

struct Actor {
  std::int32_t id;
  std::int32_t animation;
  const std::wstring* clip;
  bool started = false;
};

struct PendingMove {
  uhc::WorldRef world;
  void* queue;
  char* command;
  std::int32_t a;
  std::int32_t b;
  std::int32_t player;
  std::int32_t time;
  std::vector<Actor> actors;
  const Motion* motion = nullptr;
};

struct Arrival {
  uhc::WorldRef world;
  std::int32_t player;
  std::int32_t id;
  std::int32_t time;
  float x;
  float z;
  const Motion* motion;
  bool moved = false;
  std::int32_t idleSince = -1;
};

std::vector<PendingMove> g_pending;
std::vector<Arrival> g_arrivals;
std::atomic<DWORD> g_gameThread = 0;

void QueueStock(void* queue, char* command, std::int32_t a, std::int32_t b) {
  reinterpret_cast<QueueFn>(&UhcMoveStartQueueStock)(queue, nullptr, command, a, b);
}

void ReleaseCommand(char* command) {
  const void* table = Field<const void*>(command, 0);
  Field<DeleteCommandFn>(table, 8)(command, 1);
}

bool IsLiveOwned(const char* unit, std::int32_t player) {
  if (unit == nullptr || Field<float>(unit, 0x64) <= 0.0f || Field<std::int32_t>(unit, 0x6C) != -1) {
    return false;
  }
  const char* owner = Field<const char*>(unit, 0x44);
  return owner != nullptr && Field<std::int32_t>(owner, 0) == player;
}

std::uint8_t ActionType(const char* mgr) {
  const char* action = Field<const char*>(mgr, 0x24);
  return action == nullptr ? kIdle : Field<std::uint8_t>(action, 0x60);
}

bool IsAttack(std::uint8_t action) { return action == kAttack; }

bool ConfiguredTactic(const char* database, const char* set, const char* mgr, const Motion& motion) {
  const auto index = Field<std::int32_t>(mgr, 0xA8);
  const auto count = Field<std::int32_t>(set, 0x14);
  const auto* tactics = Field<const char* const*>(set, 0x10);
  if (tactics == nullptr || index < 0 || index >= count || tactics[index] == nullptr) {
    return false;
  }
  const auto nameId = Field<std::int32_t>(tactics[index], 8);
  const auto* names = Field<const wchar_t* const*>(database, 0x1FF0);
  const auto namesCount = Field<std::int32_t>(database, 0x1FF4);
  return names != nullptr && nameId >= 0 && nameId < namesCount && names[nameId] != nullptr &&
         _wcsicmp(names[nameId], motion.tactic.c_str()) == 0;
}

// Optional visual layer for a flat pm_ rig. A tick schedules a turn only from a
// heading change at a fixed location. Sampling never queues an action or writes unit data.
namespace steps {
using namespace DirectX;
struct Transform {
  std::uint32_t flags;
  XMFLOAT3 pos;
  XMFLOAT4 rot;
  float scale[9];
};
using Source = const char*(__stdcall*)(const void*);
using Local = Transform*(__stdcall*)(void*, int);
Source source = nullptr;
Local local = nullptr;

struct Turn {
  int id = -1;
  int last = -1, start = 0, duration = 0, ms = 0, strides = 0;
  float x = 0, z = 0, heading = 0, angle = 0;
  float correction = 0, phase = 0;
  bool rear = false;
  // Snapshot only the shared character, never copy component-specific tracks.
  using Body = std::array<Transform,24>;
  Body shown{}, from{};
  XMFLOAT3 rawHip{};
  int sampled = -1, blendStart = 0, blendMs = 0;
  bool moving = false, wasMoving = false;
  float arc = 0;
  bool atRest = false;
  // The `blend` option: the whole figure and the gun as last drawn, and as they were at the last cut.
  bool blend = false;
  std::array<Transform,31> drawn{}, cut{};
  XMFLOAT3 rawPalm[2]{};
  double seen = -1, carryStart = 0, carry = 0;
  float reach = 0;              // how far his hips have to go
  float ahead = 0, speed = 0;   // the unit's way forward so far, and per ms
  float left = 0;               // `ahead` at the cut
  bool behind = false;          // he stands (or is on his way) behind the trail, not beside the wheel
  bool up = false;              // the trail goes up in this blend
  bool afoot = false;           // a clip of his own takes him over: a start, a stop, a change of tactic
  float markZ = 0;              // his hips a moment ago, for their speed
  double markAt = -1;
  // The gun turned on the spot: what his feet, his body and the wheels are off the clip.
  bool standing = false;        // at rest or in a fight, not on the march nor in a clip that moves him
  float yaw = 0, rate = 0;      // the unit's turn so far, and per ms
  float yawLate = 0;            // `yaw` some 40 ms ago: what lies between is a turn, not a correction of a degree
  float yawSeen = 0, pace = 0;  // the turn as last drawn, and its speed evened out
  XMFLOAT3 off[2]{}, offFrom[2]{};
  float toe[2]{}, toeFrom[2]{};
  int air = -1;                 // the foot that is stepping
  double airStart = 0;
  float airTime = 0, face = 0, wheel = 0;
  // In tow (any tactic with no line): the unit's turn, and the walk shown for the end of it.
  uhc::towbend::State tow;
};
std::unordered_map<int, Turn> tracked;
std::unordered_map<void*, Turn*> active;
bool enabled = false;
int logged = 0;

// During a change to transport only the common character prefix is blended.
// Never sample the extra horse or prop tracks through this layer.
bool Matches(void* instance) {
  const auto* model = source(instance);
  const char* skeleton = model ? Field<const char*>(model, 4) : nullptr;
  if (!skeleton) return false;
  const int n = Field<int>(skeleton, 4);
  const char* bones = Field<const char*>(skeleton, 8);
  if (!bones || (n != 31 && n != 32 && n != 40 && n != 60)) return false;
  for (int i = 0; i < 24; ++i) {
    const char* bone = bones + 156 * (7 + i);
    const char* name = Field<const char*>(bone, 0);
    if (Field<int>(bone, 4) != 0 || !name || std::strncmp(name, "pm_", 3) != 0 ||
        name[3] != '0' + i / 10 || name[4] != '0' + i % 10 || name[5] != 0) return false;
  }
  return true;
}

void Rotate(Transform* t, XMVECTOR q) {
  auto old = t->flags & 2 ? XMLoadFloat4(&t->rot) : XMQuaternionIdentity();
  XMStoreFloat4(&t->rot, XMQuaternionNormalize(XMQuaternionMultiply(old, q)));
  t->flags |= 2;
}

float Length(XMVECTOR a) { return XMVectorGetX(XMVector3Length(a)); }
float Dot(XMVECTOR a, XMVECTOR b) { return XMVectorGetX(XMVector3Dot(a, b)); }

XMVECTOR Align(XMVECTOR a, XMVECTOR b) {
  a = XMVector3Normalize(a);
  b = XMVector3Normalize(b);
  return XMQuaternionNormalize(XMVectorSetW(XMVector3Cross(a, b), 1.0f + Dot(a, b)));
}

// Idle has time for anticipation, a planted turn and release. Other actions use a
// shorter overlay so the original clip continues on its own clock.
constexpr int kReach = 285;
constexpr int kRaise = 160;
constexpr int kSet = 150;
constexpr int kRelease = 265;
constexpr int kPreparation = kReach + kRaise;
constexpr int kBookends = kPreparation + kSet + kRelease;

float Ease(float u) {
  u = std::clamp(u, 0.f, 1.f);
  return u*u*(3.f - 2.f*u);
}

float Travel(int ms, int duration) {
  // Short ramps give the middle of the arc a constant walking speed.
  const float u = std::clamp(float(ms-kPreparation) / float(duration-kBookends), 0.f, 1.f);
  const float x = std::min(u, 1.f-u);
  const float s = (x < .15f ? x*x/.30f : x-.075f) / .85f;
  return u < .5f ? s : 1.f-s;
}

XMVECTOR AxisX(float a) { return XMQuaternionRotationNormal(XMVectorSet(1,0,0,0), a); }
XMVECTOR AxisY(float a) { return XMQuaternionRotationNormal(XMVectorSet(0,1,0,0), a); }

void Place(Transform* bone, XMVECTOR position, XMVECTOR rotation) {
  Rotate(bone, rotation);
  XMStoreFloat3(&bone->pos, position);
  bone->flags |= 1;
}

// The pm_ character is a flat rig. Fit the two limb segments to a target
// in model space and blend from the clip's existing bend toward the chosen pole.
void Reach(Transform* first, Transform* second, Transform* end, XMVECTOR start,
           XMVECTOR target, XMVECTOR pole, float influence) {
  const auto a = XMLoadFloat3(&first->pos), b = XMLoadFloat3(&second->pos), c = XMLoadFloat3(&end->pos);
  const float upper = Length(b-a), lower = Length(c-b);
  if (upper < .01f || lower < .01f || Length(target-start) < .001f) return;
  const auto axis = XMVector3Normalize(target-start);
  const float d = std::clamp(Length(target-start), std::abs(upper-lower)+.0001f, upper+lower-.0001f);
  const float h = (d*d + upper*upper - lower*lower) / (2*d);
  const auto oldAxis = XMVector3Normalize(c-a);
  auto bend = b-a - oldAxis * Dot(b-a, oldAxis);
  if (Length(bend) < .001f) bend = XMVectorSet(0, 0, 1, 0);
  bend = XMVectorLerp(XMVector3Normalize(bend), pole, influence);
  bend = XMVector3Normalize(bend - axis * Dot(bend, axis));
  const auto mid = start + h * axis + std::sqrt(std::max(0.f, upper*upper-h*h)) * bend;
  const auto dest = start + d * axis;
  Place(first, start, Align(b-a, mid-start));
  Place(second, mid, Align(c-b, dest-mid));
  XMStoreFloat3(&end->pos, dest);
  end->flags |= 1;
}

// The pose at the end of pm_start supplies the palm offsets and the two
// contact points. The hands follow the moving prop, independently of torso sway.
void IdleTurn(Transform** p, const Turn& t) {
  const int left = t.duration - t.ms;
  const float grip = t.atRest ? Ease(float(t.ms)/kReach) * Ease(float(left)/kRelease)
                              : Ease(t.ms/125.f) * Ease(left/112.f);
  const float raised = t.atRest ? Ease(float(t.ms-kReach)/kRaise) * Ease(float(left-kRelease)/kSet)
                                : Ease((t.ms-125)/65.f) * Ease((left-112)/66.f);
  const float arc = t.atRest ? Travel(t.ms, t.duration) : t.arc;
  const float direction = std::copysign(1.f, t.angle);
  const int steps = t.strides;
  const float step = arc * steps;
  const float beat = std::sin(XM_PI * step);
  const float tilt = .38f * raised;
  const auto axle = XMVectorSet(0, .5555f, 0, 0);
  const auto pitch = AxisX(tilt);
  const auto onCart = [&](XMVECTOR pt) { return axle + XMVector3Rotate(pt-axle, pitch); };
  Place(p[1], onCart(XMLoadFloat3(&p[1]->pos)), pitch);
  // Counter the parent pitch. Opposite rolling directions finish at equivalent
  // spokes of the twelve-sided rims so there is no reset of the silhouette.
  const float roll = std::round(.785f * t.angle / (XM_PI/6)) * (XM_PI/6) * arc;
  Rotate(p[2], AxisX(-tilt-roll));
  Rotate(p[3], AxisX(-tilt+roll));

  const auto hip = XMLoadFloat3(&p[15]->pos);
  const auto center = XMVectorLerp(hip, XMVectorSet(-.015f + .044f*direction*beat,
      .595f + .26f*raised - .026f*beat*beat, -2.10f, 0), grip);
  const float lean = 1.175f*grip - .58f*raised;
  const auto face = AxisY(-.39f*grip);
  const auto body = XMQuaternionMultiply(face, AxisX(lean));
  const auto hips = XMQuaternionMultiply(face, AxisX(.32f*grip));
  const float glance = direction * .24f * raised * (1.f-Ease(arc));
  const auto look = XMQuaternionMultiply(XMQuaternionMultiply(body, AxisX(-.54f*lean)), AxisY(glance));
  const auto upper = [&](int i) {
    return center + XMVector3Rotate(XMLoadFloat3(&p[i]->pos)-hip, body);
  };
  for (int i : {7,9,14,17,22,23,24}) Place(p[i], upper(i), i == 7 || i == 24 ? look : body);
  Place(p[15], center, hips);

  for (int side : {0,1}) {
    const float sign = side ? -1.f : 1.f;
    const int arm = 13 + side*8, elbow = arm-2, hand = 26 + side*3;
    const auto palm = side ? XMVectorSet(.0141f,-.0520f,-.1086f,0) : XMVectorSet(.0315f,-.0692f,-.0944f,0);
    const auto grasp = Align(palm, XMVectorSet(0,-.88f,.48f,0));
    const auto wrist = onCart(XMVectorSet(sign*.17f,.12f,-1.642f,0)) - XMVector3Rotate(palm, grasp);
    const auto goal = XMVectorLerp(XMLoadFloat3(&p[hand]->pos), wrist, grip) +
                      XMVectorSet(0,.08f*std::sin(XM_PI*grip),0,0);
    Reach(p[arm], p[elbow], p[hand], upper(arm), goal, XMVectorSet(sign*.85f,0,-.64f,0), grip);
    Rotate(p[hand], XMQuaternionSlerp(XMQuaternionIdentity(), grasp, grip));
    *p[hand-1] = *p[elbow];
    *p[hand+1] = *p[arm];

    // Shift toward the prop one foot at a time. During the turn, interpolate
    // between planted world angles only while this foot is in the air.
    const int leg = 12 + side*8, foot = leg-2;
    const bool leading = sign == -direction;
    const float arrive = Ease((float(t.ms)/kReach - .4f*side)/.6f);
    const float leave = Ease((float(left)/kRelease - .4f*side)/.6f);
    const float stance = arrive*leave;
    const float delay = leading ? 0.f : 1.f;
    const float k = 2.f*std::floor((step-delay)*.5f) + delay;
    const float swing = Ease(step-k);
    // The lead foot opens the stance and the trailing foot closes it. Bound
    // the reach on wide turns to keep the knees apart and under the hips.
    const auto plant = [steps, leading](float index) {
      if (index <= 1) return 0.f;
      if (index >= steps) return float(steps);
      return index - (leading ? .08f : .92f);
    };
    const float from = plant(k), to = plant(k+2);
    const float offset = std::clamp(t.angle*((from+(to-from)*swing)/steps-arc), -.082f, .082f);
    const float lift = .085f*(std::sin(XM_PI*swing) + std::sin(XM_PI*stance));
    auto dest = XMVectorLerp(XMLoadFloat3(&p[foot]->pos), XMVectorSet(sign*.165f,.116f,-2.1f+.047f*sign,0), stance);
    dest = XMVector3Rotate(dest, AxisY(offset)) + XMVectorSet(0,lift,0,0);
    const auto start = center + XMVector3Rotate(XMLoadFloat3(&p[leg]->pos)-hip, hips);
    Reach(p[leg], p[leg-4], p[foot], start, dest, XMVectorSet(sign*.43f,0,1,0), grip);
    Rotate(p[foot], AxisY(-.39f*stance + offset));
  }
}

// Turn during an active clip. The displayed heading follows the simulation with
// a bounded lag. Keep the gait running across small consecutive heading updates.
void ActiveTurn(Transform** p, const Turn& t) {
  const float strength = Ease(float(t.ms)/108) * Ease(float(t.duration-t.ms)/176) *
                         std::min(1.f, std::abs(t.angle)*4.f);
  const float beat = std::sin(t.phase * XM_PI);
  const float sign = std::copysign(1.f, t.angle);
  const float roll = std::round(.785f*t.angle/(XM_PI/6)) * (XM_PI/6) * t.arc;
  Rotate(p[2], AxisX(-roll));
  Rotate(p[3], AxisX(roll));
  const auto hip = XMLoadFloat3(&p[15]->pos);
  const auto tangent = XMVector3Normalize(XMVectorSet(p[15]->pos.z,0,-p[15]->pos.x,0));
  const auto weight = sign * strength * (.061f + .033f*beat) * tangent +
                      XMVectorSet(0,-strength*(.034f+.032f*beat*beat),0,0);
  const auto lean = XMQuaternionMultiply(AxisX(.19f*strength),AxisY(.22f*sign*strength));
  for (int i = 7; i <= 30; ++i) {
    if (i==8 || i==10 || i==12 || i==16 || i==18 || i==20) continue;
    const auto q = i==7 || i==24 ? XMQuaternionMultiply(lean,AxisY(.16f*sign*strength)) : lean;
    Place(p[i], hip+weight+XMVector3Rotate(XMLoadFloat3(&p[i]->pos)-hip,lean), q);
  }
  for (int side : {0,1}) {
    const int leg=12+8*side, foot=leg-2;
    const float step = t.phase+side;
    const float wave = std::max(0.f,std::sin(XM_PI*step));
    const float stride = -.15f*std::cos(XM_PI*step)*sign*strength;
    const auto to = XMLoadFloat3(&p[foot]->pos) + stride*tangent + XMVectorSet(0,.145f*wave*strength,0,0);
    const auto start = hip+weight+XMVector3Rotate(XMLoadFloat3(&p[leg]->pos)-hip,lean);
    Reach(p[leg],p[leg-4],p[foot],start,to,XMVectorSet(side?-.4f:.4f,0,1,0),strength);
    Rotate(p[foot],AxisY(stride*.72f));
  }
}

void Bridge(Transform** p, Turn& t, const XMFLOAT3& raw) {
  const int now = t.last;
  const bool fresh = t.sampled >= 0 && now >= t.sampled && now-t.sampled <= 180;
  if (!fresh) t.blendMs = 0;
  // Catch clip cuts even when the action manager keeps the same action id.
  // Continuous authored start/stop clips already contain their own footsteps.
  const auto jump = XMLoadFloat3(&raw)-XMLoadFloat3(&t.rawHip);
  const bool interrupt = t.moving && !t.wasMoving && t.shown[8].pos.z > -1.72f;
  if (fresh && (interrupt || Length(jump) > .30f)) {
    t.from = t.shown;
    t.blendStart = now;
    t.blendMs = t.moving || raw.z < -2.f ? 550 : 450;
    static int cuts = 0;
    if (cuts < 12) {
      ++cuts;
      uhc::Log(L"moveStartAnimation: pmSteps bridge unit %d at %d ms, %d ms, hip z %.2f to %.2f",
               t.id, now, t.blendMs, double(t.from[8].pos.z), double(raw.z));
    }
  }
  if (now-t.blendStart >= t.blendMs) t.blendMs = 0;
  if (t.blendMs) {
    const float u = float(now-t.blendStart)/t.blendMs;
    const float a = Ease(u);
    const auto delta = XMLoadFloat3(&p[15]->pos)-XMLoadFloat3(&t.from[8].pos);
    const float amount = std::min(1.f, Length(delta)*1.6f);
    const auto offset = amount*XMVectorSet(-.23f*std::sin(XM_PI*a),
        -.042f*std::abs(std::sin(2.f*XM_PI*u)),0,0);
    for (int i=7; i<=30; ++i) {
      const auto& old = t.from[i-7];
      auto& dst = *p[i];
      const auto q0 = old.flags&2 ? XMLoadFloat4(&old.rot) : XMQuaternionIdentity();
      const auto q1 = dst.flags&2 ? XMLoadFloat4(&dst.rot) : XMQuaternionIdentity();
      XMStoreFloat4(&dst.rot, XMQuaternionSlerp(q0,q1,a));
      XMStoreFloat3(&dst.pos, XMVectorLerp(XMLoadFloat3(&old.pos),XMLoadFloat3(&dst.pos),a)+offset);
      dst.flags |= 3;
    }
    for (int side : {0,1}) {
      const int leg=12+8*side, foot=leg-2;
      const float step = Ease((u-.33f*(side ^ (raw.z < t.from[8].pos.z)))/.67f);
      const auto target = XMLoadFloat3(&p[foot]->pos) - offset +
          amount*XMVectorSet(0,.133f*std::sin(XM_PI*step),0,0) + (step-a)*delta*.44f;
      Reach(p[leg],p[leg-4],p[foot],XMLoadFloat3(&p[leg]->pos),target,
            XMVectorSet(side?-.4f:.4f,0,1,0),std::sin(XM_PI*u)*amount);
    }
  }
  t.rawHip = raw;
  t.wasMoving = t.moving;
  t.sampled = now;
  for (int i=7; i<=30; ++i) t.shown[i-7] = *p[i];
}

// The game's clock between two world updates, for what is drawn: updates are fewer than frames.
double tickGame = -1, tickWall = 0, tickStep = 0, tickRate = 1;

double Wall() {
  static const double scale = [] {
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    return 1000.0 / double(f.QuadPart);
  }();
  LARGE_INTEGER c;
  QueryPerformanceCounter(&c);
  return double(c.QuadPart) * scale;
}

double Clock() { return tickGame + std::clamp((Wall()-tickWall)*tickRate, 0.0, tickStep); }

XMVECTOR Spin(const Transform& t) { return t.flags & 2 ? XMLoadFloat4(&t.rot) : XMQuaternionIdentity(); }
float AngleX(XMVECTOR q) { return std::remainder(2.f*std::atan2(XMVectorGetX(q), XMVectorGetW(q)), XM_2PI); }

void Set(Transform* bone, XMVECTOR position, XMVECTOR rotation) {
  XMStoreFloat3(&bone->pos, position);
  XMStoreFloat4(&bone->rot, XMQuaternionNormalize(rotation));
  bone->flags |= 3;
}

// His joints from the pelvis out, child and parent, as indices of the rig.
constexpr int kJoints[][2] = {{22,15},{23,22},{14,23},{7,14},{24,7},{9,14},{13,9},{11,13},{26,11},{27,9},{25,13},
                              {17,14},{21,17},{19,21},{29,19},{30,17},{28,21},{12,15},{8,12},{10,8},{20,15},{16,20},{18,16}};

// His hips along the gun: beside the wheel at rest, behind the trail in the march, and between the two.
constexpr float kWheel = -1.20f, kTrail = -2.36f, kBehind = -1.60f;
constexpr float kStep = .68f;     // the ground that goes by under him in one step round the gun
constexpr float kSlide = .0012f;  // per ms: faster than his hips go in any clip but the start and the stop

// `blend`, the gun turned where it stands (it aims at something else): the game turns gun and gunner as
// one piece, so he would glide round it. Each foot stays on its place on the ground and steps after the
// gun, his body faces the way he goes, and the wheels roll against each other. Drawn only.
void Round(Transform** p, Turn& t, double now, double gap, bool fresh) {
  const float yaw = t.yaw + t.rate*float(now-tickGame);
  const float turned = fresh ? yaw-t.yawSeen : 0.f;
  t.yawSeen = yaw;
  if (!fresh) {
    t.pace = t.face = t.wheel = 0;
    t.air = -1;
    for (int i : {0,1}) {
      t.off[i] = {};
      t.toe[i] = 0;
    }
    return;
  }
  const auto near0 = [&](float ms) { return 1.f - std::exp(-float(gap)/ms); };
  t.pace += ((t.standing ? t.rate : 0.f) - t.pace) * near0(45.f);
  const float strength = Ease((std::abs(t.pace)-.0002f)/.0010f);
  // The way the ground under him goes: a point at (x, z) of a unit that turns by a moves by a*(z, -x).
  const auto way = XMVectorSet(p[15]->pos.z, 0, -p[15]->pos.x, 0) * t.pace;  // per ms
  const float fast = Length(way);
  const auto ahead = fast > 1e-6f ? XMVectorScale(way, 1.f/fast) : XMVectorZero();
  const float course = fast > 1e-6f ? std::atan2(XMVectorGetX(ahead), XMVectorGetZ(ahead)) : 0.f;
  t.face += (std::clamp(course, -1.0f, 1.15f)*strength - t.face) * near0(80.f);

  // The wheels: one forward, one back, and on to the nearest spoke when the gun stands again.
  if (t.standing) t.wheel += .785f*turned;
  const float spoke = std::round(t.wheel/(XM_PI/6)) * (XM_PI/6);
  t.wheel = std::remainder(t.wheel + (spoke-t.wheel)*near0(120.f)*(1.f-strength), XM_PI);

  for (int i : {0,1}) {
    const auto& foot = p[10+8*i]->pos;
    if (!t.standing) {                       // a clip with steps of its own has him: what is left fades
      const float keep = 1.f-near0(60.f);
      XMStoreFloat3(&t.off[i], XMLoadFloat3(&t.off[i])*keep);
      t.toe[i] *= keep;
    } else if (i != t.air) {                 // planted: the unit turns away over it
      const auto at = XMVectorSet(foot.x+t.off[i].x, 0, foot.z+t.off[i].z, 0);
      XMStoreFloat3(&t.off[i], XMLoadFloat3(&t.off[i]) + XMVector3Rotate(at, AxisY(-turned)) - at);
      t.toe[i] -= turned;
    }
  }
  if (!t.standing) t.air = -1;
  const bool going = strength > .02f;
  if (t.standing && t.air < 0) {
    int next = -1;
    if (going) {                             // the foot that is farther behind
      const float back[2] = {Dot(XMLoadFloat3(&t.off[0]),ahead), Dot(XMLoadFloat3(&t.off[1]),ahead)};
      const bool level = std::abs(back[0]-back[1]) < .03f;
      next = level ? (XMVectorGetX(ahead) > 0 ? 0 : 1) : back[0] < back[1] ? 0 : 1;
      if (back[next] > -.05f) next = -1;
    } else {                                 // the gun stands: he closes his feet
      const auto far0 = [&](int i) { return Length(XMLoadFloat3(&t.off[i])) + .2f*std::abs(t.toe[i]); };
      next = far0(0) > far0(1) ? 0 : 1;
      if (far0(next) < .012f) {
        next = -1;
        for (int i : {0,1}) {
          XMStoreFloat3(&t.off[i], XMLoadFloat3(&t.off[i])*(1.f-near0(60.f)));
          t.toe[i] *= 1.f-near0(60.f);
        }
      }
    }
    if (next >= 0) {
      t.air = next;
      t.airStart = now;
      // Behind the trail he is farther from the axle than beside the wheel: quicker steps, not longer ones.
      t.airTime = going ? std::clamp(kStep/std::max(fast, 1e-6f), 95.f, 175.f) : 210.f;
      t.offFrom[next] = t.off[next];
      t.toeFrom[next] = t.toe[next];
      static int rounds = 0;
      if (going && rounds < 12) {
        ++rounds;
        uhc::Log(L"moveStartAnimation: blend (round) on unit %d at %.0f ms, %.0f degrees a second", t.id, now,
                 double(XMConvertToDegrees(t.pace)*1000.f));
      }
    }
  }
  float lift[2] = {0,0};
  if (t.air >= 0) {
    const int i = t.air;
    const float w = std::clamp(float(now-t.airStart)/t.airTime, 0.f, 1.f);
    const auto to = ahead * std::min(.30f, .5f*fast*t.airTime);
    const auto from = XMLoadFloat3(&t.offFrom[i]);
    XMStoreFloat3(&t.off[i], XMVectorLerp(from, to, Ease(w)));
    t.toe[i] = t.toeFrom[i] + (t.face-t.toeFrom[i])*Ease(w);
    lift[i] = .11f*std::min(1.f, Length(to-from)/.25f)*std::sin(XM_PI*w);
    if (w >= 1.f) t.air = -1;
  }

  const float wide = std::max(Length(XMLoadFloat3(&t.off[0])), Length(XMLoadFloat3(&t.off[1])));
  if (std::abs(t.wheel) > .001f) {
    Rotate(p[2], AxisX(-t.wheel));
    Rotate(p[3], AxisX(t.wheel));
  }
  if (wide < .001f && std::abs(t.face) < .002f && std::abs(t.toe[0])+std::abs(t.toe[1]) < .004f) return;

  // His body: the hips to where he goes, the chest less, the head hardly; a lean into it; arms against legs.
  const auto across = fast > 1e-6f ? XMVector3Cross(XMVectorSet(0,1,0,0), ahead) : XMVectorSet(1,0,0,0);
  const auto tip = [&](float a) { return XMQuaternionRotationNormal(across, a); };
  const float beat = std::clamp(Dot(XMLoadFloat3(&t.off[0])-XMLoadFloat3(&t.off[1]), ahead)/.5f, -1.f, 1.f);
  std::array<XMVECTOR,31> more, was, spin, stood;
  for (int i = 7; i <= 30; ++i) {
    was[i] = XMLoadFloat3(&p[i]->pos);
    spin[i] = Spin(*p[i]);
    const bool head = i == 7 || i == 24, legs = i == 8 || i == 10 || i == 12 || i == 16 || i == 18 || i == 20;
    const float share = i == 15 || legs ? 1.f : i == 22 ? .85f : i == 14 ? .55f : head ? .3f : .72f;
    const float lean = i == 15 || legs ? .05f : head ? .06f : .17f;
    more[i] = XMQuaternionMultiply(AxisY(t.face*share), tip(lean*strength));
    const int arm = i == 13 || i == 27 || i == 11 || i == 25 || i == 26 ? 1 : i == 21 || i == 30 || i == 19 || i == 28 || i == 29 ? -1 : 0;
    // Positive tips the top forward, so a hanging arm goes back: his right arm back as his right leg goes ahead.
    if (arm) more[i] = XMQuaternionMultiply(more[i], tip(.42f*strength*beat*arm));
  }
  stood[15] = was[15];
  for (const auto& [child, parent] : kJoints)
    stood[child] = stood[parent] + XMVector3Rotate(was[child]-was[parent], more[parent]);
  // A foot left farther behind than a stride (or, the slower he goes, than the clip has it) is drawn along.
  for (int i : {0,1}) {
    const int leg = 12+8*i, foot = leg-2;
    const auto flat = [](XMVECTOR v) { return XMVectorSetY(v, 0); };
    const float whole = Length(was[leg-4]-was[leg]) + Length(was[foot]-was[leg-4]);
    const auto away = flat(was[foot] + XMLoadFloat3(&t.off[i]) - stood[leg]);
    const float most = std::max(.40f*whole, Length(flat(was[foot]-was[leg]))*(1.f-strength));
    const float far0 = Length(away);
    if (far0 > most) XMStoreFloat3(&t.off[i], away*(most/far0) + flat(stood[leg]-was[foot]));
  }
  // As low as the leg that reaches farthest needs him.
  XMVECTOR dest[2];
  float drop = 0;
  for (int i : {0,1}) {
    const int leg = 12+8*i, foot = leg-2;
    dest[i] = was[foot] + XMLoadFloat3(&t.off[i]) + XMVectorSet(0,lift[i],0,0);
    const float whole = .998f*(Length(was[leg-4]-was[leg]) + Length(was[foot]-was[leg-4]));
    const auto d = dest[i]-stood[leg];
    const float flat = XMVectorGetX(d)*XMVectorGetX(d) + XMVectorGetZ(d)*XMVectorGetZ(d);
    drop = std::min(drop, XMVectorGetY(d) + std::sqrt(std::max(whole*whole-flat, .25f*whole*whole)));
  }
  for (int i = 7; i <= 30; ++i)
    Set(p[i], stood[i] + XMVectorSet(0,drop,0,0), XMQuaternionMultiply(spin[i], more[i]));
  for (int i : {0,1}) {
    const int leg = 12+8*i, foot = leg-2;
    const float knee = .5f*(t.face+t.toe[i]);
    Reach(p[leg], p[leg-4], p[foot], XMLoadFloat3(&p[leg]->pos), dest[i], XMVectorSet(std::sin(knee),0,std::cos(knee),0),
          std::min(1.f, wide/.05f));
    XMStoreFloat4(&p[foot]->rot, XMQuaternionNormalize(XMQuaternionMultiply(spin[foot], AxisY(t.toe[i]))));
  }
}

// `blend`: where one clip gives way to another that stands him elsewhere (the shot to the march, the
// march to the shot), he walks from the one place to the other while the clips go on, and the trail
// rises or falls with him. Only what is drawn changes.
void Carry(Transform** p, int count, void* pose, Turn& t) {
  // The estimate between updates can run a few ms past the next one: time stands still then.
  double now = Clock();
  if (t.seen >= 0 && now < t.seen && t.seen-now <= 250) now = t.seen;
  const double gap = now - t.seen;
  const bool fresh = t.seen >= 0 && gap >= 0 && gap <= 250;
  const auto hip = XMLoadFloat3(&p[15]->pos);
  const XMVECTOR palm[2] = {XMLoadFloat3(&p[26]->pos), XMLoadFloat3(&p[29]->pos)};
  const float z = p[15]->pos.z;
  const auto start = [&](float reach, bool up, const wchar_t* why) {
    t.cut = t.drawn;
    t.reach = reach;
    t.up = up;
    t.carryStart = now;
    t.carry = 160 + 340*std::min(1.f, reach/.8f);
    t.left = t.ahead + t.speed*float(now-tickGame);
    // The pose left behind has his steps round the gun in it already.
    t.face = t.wheel = 0;
    t.air = -1;
    for (int i : {0,1}) {
      t.off[i] = {};
      t.toe[i] = 0;
    }
    static int cuts = 0;
    if (cuts < 24) {
      ++cuts;
      uhc::Log(L"moveStartAnimation: blend (%ls) on unit %d at %.0f ms, %.0f ms", why, t.id, now, t.carry);
    }
  };
  if (!fresh) {
    t.carry = 0;
    t.markAt = -1;
    t.behind = z < kBehind;
  } else {
    const float moved = Length(hip-XMLoadFloat3(&t.rawHip));
    const float hand = std::max(Length(palm[0]-XMLoadFloat3(&t.rawPalm[0])), Length(palm[1]-XMLoadFloat3(&t.rawPalm[1])));
    const auto was = XMLoadFloat3(&t.drawn[15].pos);
    if (t.markAt < 0 || now-t.markAt > 120) {
      t.markAt = now;
      t.markZ = z;
    }
    const float v = now-t.markAt >= 8 ? (z-t.markZ)/float(now-t.markAt) : 0.f;
    if (moved > .10f + .0025f*float(gap) || hand > .18f + .007f*float(gap)) {
      // From one model to another (the reload has its own) the new clip is there at once.
      start(std::max(Length(hip-was), .32f*hand), AngleX(Spin(*p[1])) > AngleX(Spin(t.drawn[1])) + .02f, L"cut");
      t.behind = z < kBehind;
      t.markAt = -1;
    } else if (!t.afoot && ((!t.behind && z < kWheel-.05f && v < -kSlide) || (t.behind && z > kTrail+.05f && v > kSlide))) {
      // Within one model the game slides him over in a quarter of a second.
      t.behind = !t.behind;
      const auto to = t.behind ? XMVectorSet(-.04f, XMVectorGetY(was), kTrail, 0) : XMVectorSet(-.82f, XMVectorGetY(was), kWheel, 0);
      start(Length(to-was), t.behind, L"slide");
      t.markAt = -1;
    } else if (t.carry <= 0) {
      t.behind = z < kBehind;
    }
    if (t.markAt >= 0 && now-t.markAt >= 24) {
      t.markAt = now;
      t.markZ = z;
    }
  }
  XMStoreFloat3(&t.rawHip, hip);
  for (int i : {0,1}) XMStoreFloat3(&t.rawPalm[i], palm[i]);
  t.seen = now;
  const float u = t.carry > 0 ? float((now-t.carryStart)/t.carry) : 1.f;
  if (u >= 1.f) {
    t.carry = 0;
  } else {
    const float a = Ease(u);
    const float whole = std::min(1.f, t.reach/.8f);
    const auto& from = t.cut;

    // The gun: the trail waits for his hands on the way up and goes down before he leaves it.
    const auto body = Spin(*p[1]), bodyWas = Spin(from[1]);
    const bool up = t.up;
    const float g = up ? Ease((u-.35f)/.65f) : Ease(u/.55f);
    const auto held = XMQuaternionSlerp(bodyWas, body, g);
    for (int i : {2,3}) {
      const auto roll = XMQuaternionMultiply(Spin(*p[i]), body);
      const auto rollWas = XMQuaternionMultiply(Spin(from[i]), bodyWas);
      // Twelve spokes: the wheel goes on from the nearest one that looks the same.
      const float turn = std::remainder(AngleX(rollWas)-AngleX(roll), XM_PI/6) * (1.f-g);
      XMStoreFloat4(&p[i]->rot, XMQuaternionNormalize(XMQuaternionMultiply(
          XMQuaternionMultiply(roll, AxisX(turn)), XMQuaternionConjugate(held))));
      p[i]->flags |= 2;
    }
    Set(p[1], XMVectorLerp(XMLoadFloat3(&from[1].pos), XMLoadFloat3(&p[1]->pos), g), held);
    Set(p[6], XMVectorLerp(XMLoadFloat3(&from[6].pos), XMLoadFloat3(&p[6]->pos), a),
        XMQuaternionSlerp(Spin(from[6]), Spin(*p[6]), a));

    // His body: each bone's turn on its parent from the one pose to the other, the joints at their lengths.
    std::array<XMVECTOR,31> spin, place, offset;
    for (int i = 7; i <= 30; ++i) {
      spin[i] = Spin(*p[i]);
      place[i] = XMLoadFloat3(&p[i]->pos);
    }
    const XMVECTOR foot[2] = {place[10], place[18]}, sole[2] = {spin[10], spin[18]};
    std::array<XMVECTOR,31> turned = spin, stood = place;
    turned[15] = XMQuaternionSlerp(Spin(from[15]), spin[15], a);
    stood[15] = XMVectorLerp(XMLoadFloat3(&from[15].pos), hip, a) +
                whole*XMVectorSet(-.12f*std::sin(XM_PI*a), -.035f*std::abs(std::sin(XM_2PI*u)), 0, 0);
    for (const auto& [child, parent] : kJoints) {
      offset[child] = XMVector3InverseRotate(place[child]-place[parent], spin[parent]);
      const auto was = XMQuaternionMultiply(Spin(from[child]), XMQuaternionConjugate(Spin(from[parent])));
      const auto is = XMQuaternionMultiply(spin[child], XMQuaternionConjugate(spin[parent]));
      turned[child] = XMQuaternionNormalize(XMQuaternionMultiply(XMQuaternionSlerp(was, is, a), turned[parent]));
      stood[child] = stood[parent] + XMVector3Rotate(offset[child], turned[parent]);
    }
    for (int i = 7; i <= 30; ++i) Set(p[i], stood[i], turned[i]);

    // His feet: each stays where it stood on the ground until its step.
    const float gone = t.ahead + t.speed*float(now-tickGame) - t.left;
    for (int side : {0,1}) {
      const int leg = 12+8*side, end = leg-2;
      const bool first = (side == 0) == up;
      const float w = std::clamp(first ? u/.52f : (u-.42f)/.58f, 0.f, 1.f);
      const auto mark = XMLoadFloat3(&from[end].pos) - XMVectorSet(0,0,gone,0);
      const auto to = XMVectorLerp(mark, foot[side], Ease(w)) + XMVectorSet(0, .11f*whole*std::sin(XM_PI*w), 0, 0);
      Reach(p[leg], p[leg-4], p[end], XMLoadFloat3(&p[leg]->pos), to, XMVectorSet(side?-.25f:.25f,0,1,0), .5f);
      XMStoreFloat4(&p[end]->rot, XMQuaternionNormalize(XMQuaternionSlerp(Spin(from[end]), sole[side], Ease(w))));
    }
  }
  Round(p, t, now, gap, fresh);

  // What hangs from his right hand (the lanyard's rings) goes with it, less the nearer the gun it is.
  if (count >= 40) {
    const auto shift = XMLoadFloat3(&p[26]->pos) - palm[0];
    XMFLOAT3 at[9];
    Transform* ring[9];
    for (int i = 0; i < 9; ++i) {
      ring[i] = local(pose, 31+i);
      if (ring[i]) at[i] = ring[i]->pos;
    }
    if (ring[0] && ring[8]) {
      const float length = Length(XMLoadFloat3(&at[0])-XMLoadFloat3(&at[8]));
      for (int i = 0; i < 9; ++i) {
        if (!ring[i]) continue;
        const float w = length < .02f ? 1.f : 1.f - Length(XMLoadFloat3(&at[i])-XMLoadFloat3(&at[8]))/length;
        XMStoreFloat3(&ring[i]->pos, XMLoadFloat3(&at[i]) + std::clamp(w,0.f,1.f)*shift);
      }
    }
  }
  for (int i = 0; i < 31; ++i) t.drawn[i] = *p[i];
}

void Sample(void* instance, int first, int count, void* pose) {
  if (active.empty() || first != 0 || count < 31 || !pose) return;
  const auto it = active.find(instance);
  if (it == active.end() || !Matches(instance)) return;
  Turn& t = *it->second;
  Transform* parts[31];
  for (int i = 0; i < 31; ++i) {
    parts[i] = local(pose, i);
    if (!parts[i]) return;
  }
  if (t.blend) {
    Carry(parts, count, pose, t);
    return;
  }
  const XMFLOAT3 rawHip = parts[15]->pos;
  if (t.correction != 0) {
    const auto q = XMQuaternionRotationNormal(XMVectorSet(0,1,0,0), t.correction);
    Rotate(parts[0], q);
    if (parts[0]->flags & 1)
      XMStoreFloat3(&parts[0]->pos, XMVector3Rotate(XMLoadFloat3(&parts[0]->pos), q));
  }
  if (t.duration) {
    if (t.atRest || t.rear) IdleTurn(parts,t);
    else ActiveTurn(parts,t);
  }
  Bridge(parts,t,rawHip);
  static bool seen = false;
  if (!seen) {
    seen = true;
    uhc::Log(L"moveStartAnimation: pmSteps sampled on unit %d (%d bones)", t.id, count);
  }
}

// The unit's line for the tactic it is in when `db` is given (a gun can have several firing tactics, each with its
// line), else its first line.
const Motion* Rule(const char* unit, const char* db = nullptr) {
  if (!unit) return nullptr;
  const auto* proto = Field<const char*>(unit, 0x5C);
  const auto* name = proto ? Field<const char*>(proto, 0x10) : nullptr;
  if (!name) return nullptr;
  const auto* mgr = db ? Field<const char*>(unit, 0x58) : nullptr;
  const auto* set = mgr ? Field<const char*>(proto, 0x44) : nullptr;
  const Motion* first = nullptr;
  for (const auto& m : g_motions) {
    if ((!m.steps && !m.blend) || _stricmp(name, m.proto.c_str()) != 0) continue;
    if (!first) first = &m;
    if (!set || ConfiguredTactic(db, set, mgr, m)) return &m;
  }
  return first;
}

void Update(Turn& t, char* unit, int now, const char* db) {
  const auto* rule = Rule(unit, db);
  const auto* mgr = rule ? Field<const char*>(unit, 0x58) : nullptr;
  const auto* set = mgr ? Field<const char*>(Field<const char*>(unit, 0x5C), 0x44) : nullptr;
  if (!set || !db || Field<float>(unit, 0x64) <= 0 || Field<int>(unit, 0x6C) != -1 ||
      !ConfiguredTactic(db, set, mgr, *rule)) {
    if (set && db && rule->blend && Field<float>(unit, 0x64) > 0 && Field<int>(unit, 0x6C) == -1 &&
        !uhc::towbend::Listed(unit)) {  // that key bends it
      uhc::towbend::Follow(t.tow, t.id, unit, mgr, now, L"moveStartAnimation: blend (tow)");
    } else {
      uhc::towbend::Rest(t.tow);
    }
    t.last = t.sampled = -1;
    t.seen = -1;
    t.correction = 0;
    t.duration = 0;
    return;
  }
  uhc::towbend::Rest(t.tow);
  uhc::towbend::TakeBack(t.tow, mgr);  // unhitched in the turn
  const float x = Field<float>(unit, 0x14), z = Field<float>(unit, 0x1C);
  const float h = std::atan2(Field<float>(unit, 0x20), Field<float>(unit, 0x28));
  const auto action = ActionType(mgr);
  const auto* visual = Field<const char*>(unit, 0x60);
  const auto* node = visual ? Field<const char*>(visual, 0x1C) : nullptr;
  if (node && Field<std::uint32_t>(node, 0) == 0x00B964A0) {  // model node, as in turretArc
    auto* instance = Field<void*>(node, 0x24);
    if (instance) active[instance] = &t;
  }
  t.blend = rule->blend;
  t.afoot = action != kIdle && action != kMove && action != kMoveByGroup && !IsAttack(action);
  if (t.blend) {
    const float turned = std::remainder(h-t.heading, XM_2PI);
    // A metre and a half or a right angle in one update: it was set elsewhere (hitchBehind, a teleport), it has not walked there.
    const bool next = t.last >= 0 && now > t.last && now-t.last <= 250 && std::abs(turned) < XM_PIDIV2 && std::hypot(x-t.x, z-t.z) < 1.5f;
    const float step = next ? (x-t.x)*std::sin(h) + (z-t.z)*std::cos(h) : 0.f;
    t.ahead += step;
    t.speed = next ? step/float(now-t.last) : now == t.last ? t.speed : 0.f;
    const float turn = next ? turned : 0.f;
    t.yaw += turn;
    t.yawLate = next ? t.yaw - (t.yaw-t.yawLate)*std::exp(-float(now-t.last)/40.f) : now == t.last ? t.yawLate : t.yaw;
    t.rate = next ? turn/float(now-t.last) : now == t.last ? t.rate : 0.f;
    t.heading = h;
    t.standing = action == kIdle || IsAttack(action);
    t.x = x;
    t.z = z;
    t.last = now;
    return;
  }
  t.moving = action == kMove || action == kMoveByGroup;
  const bool stationary = t.last >= 0 && now >= t.last && now-t.last <= 250 &&
      std::abs(x-t.x) < .0001f && std::abs(z-t.z) < .0001f &&
      action != kMove && action != kMoveByGroup && action != kCinematic;
  const float change = std::remainder(h-t.heading, XM_2PI);
  t.x = x;
  t.z = z;
  t.last = now;
  if (!stationary) {
    t.duration = 0;
    t.heading = h;
    t.correction = 0;
    return;
  }
  if (t.duration && (now >= t.start + t.duration || t.atRest != (action == kIdle))) {
    t.duration = 0;
    t.correction = 0;
  }
  t.atRest = action == kIdle;
  // At rest, a correction under 3 degrees (the one the game makes on arrival) is followed without the gesture.
  if (t.atRest && !t.duration && std::abs(change) >= XMConvertToRadians(.75f) &&
      std::abs(change) < XMConvertToRadians(3.f)) {
    t.heading = h;
    return;
  }
  if (std::abs(change) >= XMConvertToRadians(.75f)) {
    t.heading = h;
    // Follow a series of small updates without restarting the stride each tick.
    if (t.atRest && t.duration && t.ms >= kPreparation &&
        (std::abs(change) > XMConvertToRadians(6.f) || change*t.angle < 0)) {
      // A second order during the pivot starts from the displayed heading.
      // Keep contact if the prop is still raised, or reverse the release.
      t.angle = std::remainder(change - t.correction, XM_2PI);
      t.start = now - std::min(kPreparation, t.duration-t.ms);
    } else if (!t.duration || (!t.atRest && change*t.angle < 0)) {
      if (!t.duration) t.correction = 0;
      t.angle = change;
      t.start = now;
      t.phase = 0;
    } else {
      t.angle += change;
    }
    const float degrees = std::abs(XMConvertToDegrees(t.angle));
    if (t.atRest) {
      t.strides = degrees <= 25.01f ? 2 : degrees <= 95.01f ? 4 : 6;
      t.duration = kBookends + (degrees <= 25.01f ? 380 : degrees <= 55.01f ? 660 : degrees <= 95.01f ? 850 : 1080);
    } else {
      if (t.start == now) t.rear = t.sampled >= 0 && t.rawHip.z < -1.78f;
      t.strides = 4;
      t.duration = std::max(700,now-t.start+235);
    }
    if (logged < 12 && now == t.start) {
      ++logged;
      uhc::Log(L"moveStartAnimation: pmSteps unit %d at %d ms, %.1f degrees, %d ms, action %d",
               t.id, now, static_cast<double>(XMConvertToDegrees(t.angle)), t.duration, action);
    }
  }
  if (!t.duration) return;
  t.ms = now-t.start;
  if (t.atRest) t.correction = t.angle * (Travel(t.ms, t.duration) - 1.f);
  if (!t.atRest) {
    // World headings can be stepped over many ticks. Ramp out the initial
    // anticipation on the game clock and follow subsequent deltas directly.
    t.arc = Ease((t.ms-158)/355.f);
    t.correction = (t.arc-1.f)*t.angle;
    t.phase = t.ms/175.f;
  }
}

void Tick(char* world, int now) {
  static uhc::WorldRef previous;
  static int scan = -1;
  const double wall = Wall();
  if (tickGame >= 0 && now > tickGame && now-tickGame <= 250 && wall > tickWall) {
    tickStep = now-tickGame;
    tickRate += .2*(std::clamp(tickStep/(wall-tickWall), .1, 20.0) - tickRate);
  }
  if (now != tickGame) {
    tickGame = now;
    tickWall = wall;
  }
  active.clear();
  if (previous != world || now < scan) {
    tracked.clear();
    previous = world;
    scan = -1;
  }
  if (scan < 0 || now-scan >= 500) {
    scan = now;
    std::erase_if(tracked, [world](const auto& entry) { return !Rule(kUnitById(world, entry.first)); });
    const auto* units = Field<const char* const*>(world, 0x0C);
    const int count = std::min(Field<int>(world, 0x10), 0x40000);
    for (int i = 0; units && i < count; ++i) {
      if (!Rule(units[i])) continue;
      const auto id = Field<int>(units[i], 0x10);
      tracked.try_emplace(id, Turn{id});
    }
  }
  const auto* game = *reinterpret_cast<char**>(kGame);
  const auto* db = game ? Field<const char*>(game, 0x140) : nullptr;
  for (auto& [id, t] : tracked) Update(t, kUnitById(world, id), now, db);
}

// Whether the gun is in the middle of a turn, and `blend` draws him with it. A unit that arrives is set right by
// a degree within one tick, which is none.
bool Swinging(int id) {
  const auto it = tracked.find(id);
  return it != tracked.end() && it->second.blend && std::abs(it->second.yaw-it->second.yawLate) > .05f;  // 3 degrees
}

bool Install() {
  const auto* key = "moveStartAnimation";
  source = reinterpret_cast<Source>(uhc::GrannyExport("_GrannyGetSourceModel@4", key));
  local = reinterpret_cast<Local>(uhc::GrannyExport("_GrannyGetLocalPoseTransform@8", key));
  return source && local && uhc::AddGrannySampleObserver(&Sample, key);
}
}  // namespace steps

bool SharesActors(const PendingMove& pending, const std::int32_t* ids, std::int32_t count) {
  return std::any_of(pending.actors.begin(), pending.actors.end(), [=](const Actor& actor) {
    return std::find(ids, ids + count, actor.id) != ids + count;
  });
}

void TickArrivals(char* world, std::int32_t now) {
  for (auto it = g_arrivals.begin(); it != g_arrivals.end();) {
    auto& arrival = *it;
    const char* unit = arrival.world == world && now >= arrival.time ? kUnitById(world, arrival.id) : nullptr;
    const char* mgr = IsLiveOwned(unit, arrival.player) ? Field<const char*>(unit, 0x58) : nullptr;
    if (mgr == nullptr) {
      it = g_arrivals.erase(it);
      continue;
    }
    const auto type = ActionType(mgr);
    if (type == kMove || type == kMoveByGroup) {
      const float dx = Field<float>(unit, 0x14) - arrival.x;
      const float dz = Field<float>(unit, 0x1C) - arrival.z;
      it->idleSince = -1;
      it->moved |= dx * dx + dz * dz > 0.01f;
      ++it;
      continue;
    }
    if (type == kIdle && !arrival.moved && now - arrival.time < kStartTimeoutMs) {
      ++it;
      continue;
    }
    if (type == kIdle && arrival.moved && steps::Swinging(arrival.id)) {
      // An order to a place close behind: the unit is there after a step and the game goes on turning it. The
      // stop clip's feet would glide round with it, so he goes back to his place on his own steps instead.
      uhc::Log(L"moveStartAnimation: unit %d still turns on arrival at %d ms, no stop clip", arrival.id, now);
    } else if (type == kIdle && arrival.moved) {
      // A brief idle gap between adjacent destinations is still the same walk.
      if (!arrival.motion->left.empty()) {
        if (arrival.idleSince < 0) {
          arrival.idleSince = now;
        }
        if (now - arrival.idleSince < 100) {
          ++it;
          continue;
        }
      }
      char* game = *reinterpret_cast<char**>(kGame);
      const char* db = game == nullptr ? nullptr : Field<const char*>(game, 0x140);
      const char* proto = Field<const char*>(unit, 0x5C);
      const char* set = proto == nullptr ? nullptr : Field<const char*>(proto, 0x44);
      if (db != nullptr && set != nullptr && ConfiguredTactic(db, set, mgr, *arrival.motion)) {
        void* name = nullptr;
        kStringFrom(&name, arrival.motion->stop.c_str());
        const auto animation = kResolve(unit, &name);
        kStringFree(&name);
        if (animation >= 0) {
          uhc::Log(L"moveStartAnimation: unit %d playing %ls on arrival at %d ms",
                   arrival.id, arrival.motion->stop.c_str(), now);
          kSendAnim(game, arrival.player, arrival.id, animation, 0, 0, -1, 0);
        }
      }
    }
    it = g_arrivals.erase(it);
  }
}

void Tick(char* world, std::int32_t) {
  g_gameThread.store(GetCurrentThreadId(), std::memory_order_relaxed);
  const auto now = Field<std::int32_t>(world, 0x108);
  if (steps::enabled) steps::Tick(world, now);
  if (!g_arrivals.empty()) {
    TickArrivals(world, now);
  }
  for (auto it = g_pending.begin(); it != g_pending.end();) {
    auto& move = *it;
    bool valid = move.world == world && move.queue == Field<void*>(world, 8) && now >= move.time;
    bool busy = false;
    if (valid) {
      bool anyLive = false;
      for (Actor& actor : move.actors) {
        const char* unit = kUnitById(world, actor.id);
        if (!IsLiveOwned(unit, move.player) || Field<const char*>(unit, 0x58) == nullptr) {
          continue;
        }
        anyLive = true;
        const auto type = ActionType(Field<const char*>(unit, 0x58));
        actor.started |= type == kCinematic;
        busy |= type == kCinematic || (!actor.started && now - move.time < kStartTimeoutMs);
      }
      valid = anyLive;
    }
    if (valid && busy && now - move.time < kEndTimeoutMs) {
      ++it;
      continue;
    }
    if (valid) {
      uhc::Log(L"moveStartAnimation: %u unit(s), submitting original move at %d ms", move.actors.size(), now);
      if (!move.motion->stop.empty()) {
        for (const auto& actor : move.actors) {
          const char* unit = kUnitById(world, actor.id);
          if (IsLiveOwned(unit, move.player)) {
            g_arrivals.push_back({world, move.player, actor.id, now,
                                  Field<float>(unit, 0x14), Field<float>(unit, 0x1C), move.motion});
          }
        }
      }
      QueueStock(move.queue, move.command, move.a, move.b);
    } else {
      ReleaseCommand(move.command);
    }
    it = g_pending.erase(it);
  }
}

bool DeferMove(char* game, char* world, void* queue, char* command, std::int32_t a, std::int32_t b,
               std::int32_t player, const std::int32_t* ids, std::int32_t count) {
  const auto* points = Field<const float*>(command, 0x4C);
  const char* db = Field<const char*>(game, 0x140);
  if (points == nullptr || Field<std::int32_t>(command, 0x50) <= 0 || db == nullptr || queue != Field<void*>(world, 8)) {
    return false;
  }

  PendingMove pending{world, queue, command, a, b, player, Field<std::int32_t>(world, 0x108), {}};

  for (std::int32_t i = 0; i < count; ++i) {
    const char* unit = kUnitById(world, ids[i]);
    const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
    const char* mgr = unit == nullptr ? nullptr : Field<const char*>(unit, 0x58);
    const char* protoName = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
    const char* set = proto == nullptr ? nullptr : Field<const char*>(proto, 0x44);
    if (!IsLiveOwned(unit, player) || protoName == nullptr || mgr == nullptr || set == nullptr) {
      return false;
    }
    const auto action = ActionType(mgr);
    if (pending.motion == nullptr) {
      for (const auto& motion : g_motions) {
        if (_stricmp(protoName, motion.proto.c_str()) == 0 && ConfiguredTactic(db, set, mgr, motion)) {
          pending.motion = &motion;
          break;
        }
      }
    }
    if (pending.motion == nullptr || _stricmp(protoName, pending.motion->proto.c_str()) != 0 ||
        !ConfiguredTactic(db, set, mgr, *pending.motion)) {
      return false;
    }
    const auto& motion = *pending.motion;
    if (action != kIdle) {
      static std::uint64_t told = 0;
      if (!motion.combat.empty() && action < 64 && (told >> action & 1) == 0) {
        told |= 1ull << action;
        uhc::Log(L"moveStartAnimation: unit %d has a move order during action %d", ids[i], action);
      }
      if (motion.combat.empty() || !IsAttack(action)) return false;
    }
    if (!motion.left.empty() && std::any_of(g_arrivals.begin(), g_arrivals.end(), [&](const Arrival& entry) {
          return entry.world == world && entry.id == ids[i] && entry.player == player &&
                 entry.motion == &motion && entry.moved && pending.time >= entry.time;
        })) {
      return false;
    }
    const float dx = points[0] - Field<float>(unit, 0x14);
    const float dz = points[2] - Field<float>(unit, 0x1C);
    if (dx * dx + dz * dz < 0.01f) {
      return false;
    }
    const std::wstring* clip = action == kIdle ? &motion.start : &motion.combat;
    if (action == kIdle && !motion.left.empty()) {
      // Unit forward vector as in turretarc.cpp. Keep a forward cone of +/- 30 degrees.
      const float fx = Field<float>(unit, 0x20);
      const float fz = Field<float>(unit, 0x28);
      const float side = fz * dx - fx * dz;
      const float front = fx * dx + fz * dz;
      if (front < 0 || 3 * side * side > front * front) {
        clip = side < 0 ? &motion.left : &motion.right;
      }
    }
    void* name = nullptr;
    kStringFrom(&name, clip->c_str());
    const auto animation = kResolve(unit, &name);
    kStringFree(&name);
    if (animation < 0) {
      return false;
    }
    pending.actors.push_back({ids[i], animation, clip});
  }
  if (pending.actors.size() != static_cast<std::size_t>(count)) {
    return false;
  }

  uhc::Log(L"moveStartAnimation: %d unit(s), playing %ls at %d ms", count, pending.actors.front().clip->c_str(), pending.time);
  for (const auto& actor : pending.actors) {
    // This queue is on the issuing machine. Stock sends both the clip and the preserved move through the network.
    kSendAnim(game, player, actor.id, actor.animation, 0, 0, -1, 0);
  }
  g_pending.push_back(std::move(pending));
  return true;
}

void __fastcall Queue(void* queue, void*, char* command, std::int32_t a, std::int32_t b) {
  char* game = *reinterpret_cast<char**>(kGame);
  char* world = game == nullptr ? nullptr : Field<char*>(game, 0x13C);
  if (command != nullptr && world != nullptr && GetCurrentThreadId() == g_gameThread.load(std::memory_order_relaxed)) {
    const auto type = Field<std::uint8_t>(command, 0x81);
    const auto player = Field<std::int32_t>(command, 0x20);
    const auto* ids = Field<const std::int32_t*>(command, 0x40);
    const auto count = Field<std::int32_t>(command, 0x44);
    if ((type == 0 || type == 9 || type == 0x19) && player == Field<std::int32_t>(game, 0x3C0) &&
        ids != nullptr && count > 0 && count <= 256) {
      const auto caller = reinterpret_cast<std::uintptr_t>(_ReturnAddress());
      const auto* flags = Field<const std::uint8_t*>(command, 0x58);
      const bool groundMove = type == 0 && (caller == kMoveReturn || caller == kUiMoveReturn) &&
                              Field<std::int32_t>(command, 0x8C) == -1 && flags != nullptr && (flags[2] & 4) == 0;
      for (auto it = g_pending.begin(); it != g_pending.end();) {
        if (it->world != world) {
          ReleaseCommand(it->command);
          it = g_pending.erase(it);
        } else if (!SharesActors(*it, ids, count)) {
          ++it;
        } else if (groundMove && it->actors.size() == static_cast<std::size_t>(count) &&
                   std::all_of(it->actors.begin(), it->actors.end(), [=](const Actor& actor) {
                     return std::find(ids, ids + count, actor.id) != ids + count;
                   })) {
          ReleaseCommand(it->command);
          it->command = command;
          it->a = a;
          it->b = b;
          return;
        } else {
          std::erase_if(it->actors, [=](const Actor& actor) {
            return std::find(ids, ids + count, actor.id) != ids + count;
          });
          if (it->actors.empty()) {
            ReleaseCommand(it->command);
            it = g_pending.erase(it);
          } else {
            auto* remaining = Field<std::int32_t*>(it->command, 0x40);
            for (const Actor& actor : it->actors) {
              *remaining++ = actor.id;
            }
            *reinterpret_cast<std::int32_t*>(it->command + 0x44) = static_cast<std::int32_t>(it->actors.size());
            ++it;
          }
        }
      }
      if (groundMove && DeferMove(game, world, queue, command, a, b, player, ids, count)) {
        return;
      }
    }
  }
  QueueStock(queue, command, a, b);
}

}  // namespace

extern "C" {
void* g_uhcMoveStartQueue = reinterpret_cast<void*>(&Queue);
}

namespace uhc {

Outcome ApplyMoveStart(const Config& config) {
  const auto* entries = config.All("moveStartAnimation");
  if (entries == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const auto& line : *entries) {
    // The named options go last, in any order: combat <anim>, blend. Then what is left goes by place.
    std::vector<std::string> args = line;
    std::string combat;
    bool blend = false, good = true;
    for (size_t i = 3; i < args.size();) {
      if (_stricmp(args[i].c_str(), "blend") == 0) {
        blend = true;
        args.erase(args.begin() + i);
      } else if (_stricmp(args[i].c_str(), "combat") == 0) {
        good = i + 1 < args.size();
        if (!good) break;
        combat = args[i + 1];
        args.erase(args.begin() + i, args.begin() + i + 2);
      } else {
        ++i;
      }
    }
    const bool stepsOn = args.size() == 7 && _stricmp(args[6].c_str(), "pmSteps") == 0;
    if (!good || (blend && stepsOn) || (args.size() != 3 && args.size() != 4 && args.size() != 6 && !stepsOn) ||
        std::any_of(args.begin(), args.end(), [](const std::string& name) { return name.empty(); })) {
      Log(L"moveStartAnimation: expected <proto> <tactic> <start> [stop [left right [pmSteps]]] [combat <anim>] [blend]");
      return Outcome::kFailed;
    }
    auto wide = [&](size_t i) {
      return i < args.size() ? std::wstring(args[i].begin(), args[i].end()) : std::wstring{};
    };
    steps::enabled |= stepsOn || blend;
    g_motions.push_back({args[0], wide(1), wide(2), wide(3), wide(4), wide(5),
                         std::wstring(combat.begin(), combat.end()), stepsOn, blend});
  }
  if (!VerifyAll("moveStartAnimation", {&sites::kNetCommandQueue, &sites::kUnitById, &sites::kBStringFromWide,
                                      &sites::kBStringFree, &sites::kMoveStartResolveAnim,
                                      &sites::kMoveStartSendAnim, &sites::kMoveStartQueueCall,
                                      &sites::kMoveStartUiQueueCall, &sites::kMoveStartShowAnim,
                                      &sites::kMoveStartWalkAnim}) ||
      (steps::enabled && !steps::Install()) || !AddWorldTick(&Tick) || !WriteJmp(sites::kNetCommandQueue.va,
                                      reinterpret_cast<const void*>(&UhcMoveStartQueueHook), 8)) {
    return Outcome::kFailed;
  }
  for (const auto& motion : g_motions) {
    Log(L"moveStartAnimation: %hs in %ls uses %ls before beginning a move (every player needs the same line)",
        motion.proto.c_str(), motion.tactic.c_str(), motion.start.c_str());
  }
  return Outcome::kApplied;
}

}  // namespace uhc
