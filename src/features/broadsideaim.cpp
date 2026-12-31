// broadsideAim [log]: the men who fire a broadside from a wagon or a deck turn to the enemy of their own side.
//
// The data: an action of type BroadsideAttack with <BroadsideAim>D</BroadsideAim>, the degrees a man turns each way from
// square (1 to 90), and a model with a bone per man named bone_aim_*, whose rest axes are the model's (+y up, +z the
// unit's forward, +x its right), with his body and his gun on it and the muzzle points (bone_muzzler.. or
// bone_muzzlel..) of his gun below it. The names of those say his side. Nothing else of the model is touched.
//
// What he does:
// - with a target on his side, he turns to it at 40 degrees a second and follows it, no farther than D; the shots
//   leave whatever his angle;
// - with none for 0.8 s of game time, he comes back to square in 0.5 s;
// - when his gun fires, his bone goes 4 cm back along the gun and returns, 0.25 s in all.
//
// - when the unit turns where it stands to bring its side to another target, which the game does at its whole TurnRate (8
//   degrees in 30 ms is a jerk on the screen), the model comes round in some 0.4 s instead. The unit turns as ever.
//
// Only what is drawn changes. A pose is built at each draw (grannyhooks.h) and the observer turns the bones there. The
// simulation never sees it: the muzzle a broadside shot starts from (0x4A98C2, through 0x4A986F and 0x4A9751) is read
// from the tracks that the clip's animation file holds (0x45F01C), which the game computed when it loaded the clip, not
// from the drawn pose. So this key writes no simulation state, and what it keeps (the angles) nothing else reads.
//
// The targets, read after each world update:
// - of the side the unit's target is on: the attack's own target, [ua+14h] of the unit's BroadsideAttack action;
// - of the other side (broadsideBothSides): the last unit that side fired at, as long as it is alive, on that side and
//   in range. broadsideshots.h tells each shot, its muzzle and its target. Before its first shot, and once that unit is
//   gone, the nearest unit on that side the same attack would take, looked for four times a second: the search 0x4A1C55
//   and the attack choice 0x489ECC keep nothing and draw no random number (docs/engine-symbols.md), so asking them for
//   the screen changes no fight. The next shot says whom the side really fires at.
// A target the player at this PC cannot see is no target (the fog), nor is one more than 6 m out of range.
//
// The effect of a shot (its flash and smoke) is placed by the game at the muzzle at rest; the shared hook lets this key
// move it to the end of the turned gun. The launch keeps the muzzle at rest.
//
// The body of a model with <linksection>s is drawn turned about the unit's position toward [visual+6Ch], the direction
// it trails behind the unit's in a turn: the angles and the effect take that direction for the unit's forward.
//
// The time is the world's, so a pause stops the men and the game's speed is theirs. Units are kept by ID (which holds a
// counter: an ID used again is another ID), and their model is looked up again after each update, so a model changed by
// damage or by an age goes on from the same angle.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <compare>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <initializer_list>
#include <map>
#include <string>
#include <unordered_map>

#include "../actiontags.h"
#include "../broadsideshots.h"
#include "../features.h"
#include "../floatingtext.h"
#include "../generated/sites.h"
#include "../grannyhooks.h"
#include "../log.h"
#include "../patch.h"
#include "../unittypes.h"
#include "../worldref.h"
#include "../worldtick.h"

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;       // game; +13Ch world, +140h database
constexpr std::uint32_t kModelNodeVtable = 0x00B964A0;  // a visual's model part
constexpr std::uint8_t kBroadsideAttack = 0x29;         // [ua+60h]
constexpr std::uint32_t kGrannyBoneSize = 156;          // +0 name, +4 parent, +8 rest transform, +4Ch inverse of its place
constexpr float kPi = 3.14159265358979f;

constexpr float kTurnRate = 40.0f;         // degrees a second
constexpr std::int32_t kHoldMs = 800;      // without a target, before he turns back
constexpr float kHomeMs = 500.0f;          // the way back, whatever the angle
constexpr float kDeadMs = 200.0f;          // and when he dies: from there on the bone is the death clip's
constexpr float kSwing = 15.0f;            // 1/s: how fast the drawn model follows the unit's turn (98 % of it in 0.4 s)
constexpr float kMostSwing = 12.0f;        // degrees it may stay behind, so in a long turn it goes at the unit's pace
constexpr float kStands = 0.3f;            // metres a second: a unit slower than this stands
constexpr float kRecoil = 0.04f;           // metres, back along the gun
constexpr float kRecoilOutMs = 40.0f;      // to there
constexpr float kRecoilMs = 250.0f;        // and back, in all
constexpr std::int32_t kLongestStep = 2000;  // game time between two updates: more is another game
constexpr float kRangeSlack = 6.0f;        // metres beyond the range in which a target still counts: the muzzles of a
                                           // broadside that began in range go on firing as it walks off
constexpr std::int32_t kSearchMs = 250;    // between two looks for the other side's next target
constexpr float kWidest = 12.0f;           // metres added to that search for the width of what it may find
constexpr int kMaxMen = 8;                 // aim bones of a model
constexpr int kScanSlice = 256;            // units looked at per world update to find the ones of a tagged type
constexpr unsigned kTableSize = 1024;      // the posed model instances (a power of two)
constexpr unsigned kMaxTagLines = 100;
constexpr unsigned kMaxLogLines = 3000;

using AliveFn = bool(__thiscall*)(const char* unit);
using InRangeFn = bool(__thiscall*)(const char* unit, const char* target, float range);
using SeeableFn = bool(__thiscall*)(const char* unit, std::int32_t player);

using DistanceFn = float(__thiscall*)(const char* unit, const char* target);  // between the edges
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

const auto kIsSeeable = reinterpret_cast<SeeableFn>(uhc::sites::kUnitIsSeeable.va);
const auto kUnitsNear = reinterpret_cast<UnitsNearFn>(uhc::sites::kUnitsNearPoint.va);
const auto kAttackFor = reinterpret_cast<AttackForFn>(uhc::sites::kAttackForTarget.va);

template <typename T>
T Field(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

template <typename Fn>
Fn Virtual(const char* object, std::uint32_t slot) {
  return reinterpret_cast<Fn>(Field<const void* const*>(object, 0)[slot / 4]);
}

const float* Vec(const char* unit, std::uint32_t offset) { return reinterpret_cast<const float*>(unit + offset); }

const char* UnitById(const char* world, std::int32_t id) {
  if (world == nullptr || id < 0 || (id & 0x3FFFF) >= Field<std::int32_t>(world, 0x10)) {
    return nullptr;
  }
  const char* unit = Field<const char* const*>(world, 0x0C)[id & 0x3FFFF];
  return unit != nullptr && Field<std::int32_t>(unit, 0x10) == id ? unit : nullptr;
}

bool Alive(const char* unit) { return Virtual<AliveFn>(unit, 0xA4)(unit); }

const char* CurrentAction(const char* unit) {
  const char* manager = Field<const char*>(unit, 0x58);
  return manager == nullptr ? nullptr : Field<const char*>(manager, 0x24);
}

bool Inside(const char* unit) {  // garrisoned
  const char* current = CurrentAction(unit);
  return current != nullptr && Field<std::uint8_t>(current, 0x60) == 0x2B;
}

// ----- The tag

struct ActionKey {
  std::int32_t proto;
  std::int32_t name;
  auto operator<=>(const ActionKey&) const = default;
};

std::map<ActionKey, float> g_arcs;                  // degrees each way; filled while the data loads
std::unordered_map<std::int32_t, int> g_protos;     // the protos of g_arcs, and how many of their actions have the tag
bool g_log = false;
unsigned g_tagLines = 0;
unsigned g_logLines = 0;

bool Logs() { return g_log && g_logLines < kMaxLogLines && ++g_logLines > 0; }

const wchar_t* ActionName(std::int32_t index) {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  const char* database = game == nullptr ? nullptr : Field<const char*>(game, 0x140);
  if (database == nullptr || index < 0 || index >= Field<std::int32_t>(database, 0x1FDC)) {
    return L"?";
  }
  const wchar_t* name = Field<const wchar_t* const*>(database, 0x1FD8)[index];
  return name != nullptr ? name : L"?";
}

const char* ProtoName(const char* proto) {
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name != nullptr ? name : "?";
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
  *out = static_cast<float>(value);
  return *end == L'\0';
}

void ActionTagRead(const uhc::ActionTag& tag) {
  if (_wcsicmp(tag.name, L"BroadsideAim") != 0) {
    return;
  }
  const wchar_t* source = tag.source == uhc::ActionSource::kTactics ? L"tactics" : L"protoy";
  const wchar_t* text = tag.text == nullptr ? L"" : tag.text;
  const ActionKey key{Field<std::int32_t>(tag.proto, 0x04), Field<std::int32_t>(tag.action, 0x04)};
  const bool tell = g_tagLines < kMaxTagLines;
  float value = 0.0f;
  if (key.name < 0) {
    if (tell) {
      ++g_tagLines;
      uhc::Log(L"broadsideAim: %hs (%ls): <BroadsideAim> before the action's <name>; ignored (put <name> first)",
               ProtoName(tag.proto), source);
    }
    return;
  }
  if (!ParseNumber(text, &value) || !(value >= 1.0f && value <= 90.0f)) {
    if (tell) {
      ++g_tagLines;
      uhc::Log(L"broadsideAim: %hs/%ls (%ls): <BroadsideAim>%ls</BroadsideAim> is not 1 to 90 degrees; ignored",
               ProtoName(tag.proto), ActionName(key.name), source, text);
    }
    return;
  }
  if (g_arcs.insert_or_assign(key, value).second) {
    ++g_protos[key.proto];
  }
  if (g_log && tell) {
    ++g_tagLines;
    uhc::Log(L"broadsideAim: %hs/%ls (%ls): %.1f degrees each way", ProtoName(tag.proto), ActionName(key.name), source,
             static_cast<double>(value));
  }
}

// The degrees of a unit action's tag, or 0.
float ArcOf(const char* unitAction, const char* unit) {
  const char* action = Field<const char*>(unitAction, 0x04);
  const char* proto = Field<const char*>(unit, 0x5C);
  if (action == nullptr || proto == nullptr) {
    return 0.0f;
  }
  const auto found = g_arcs.find(ActionKey{Field<std::int32_t>(proto, 0x04), Field<std::int32_t>(action, 0x04)});
  return found == g_arcs.end() ? 0.0f : found->second;
}

bool Tagged(const char* unit) {
  const char* proto = Field<const char*>(unit, 0x5C);
  return proto != nullptr && g_protos.find(Field<std::int32_t>(proto, 0x04)) != g_protos.end();
}

// ----- What is kept per unit

struct Man {
  char name[32] = {};
  int bone = -1;
  int side = 0;              // 0 right, 1 left
  float pivot[3] = {};       // his bone at rest, in the model
  float muzzle[3] = {};      // his gun's muzzle at rest, in the model
  float yaw = 0.0f;          // shown: degrees about the bone's y, + as +z goes to +x
  float homeFrom = 0.0f;     // the angle he comes back from
  std::int32_t homeAt = -1;  // since when, -1 not
  std::int32_t firedAt = -1;
  float recoil = 0.0f;       // metres now
  float logged = 0.0f;
};

struct Side {
  std::int32_t firedAt = -1;   // the unit its last shot went to
  std::int32_t seenMs = -1;    // when it last had a target
  std::int32_t found = -1;     // the unit it would fire at, as the last search says
  std::int32_t searchAt = -1;  // when to look again
  std::int32_t target = -1;    // for the log
};

struct Wagon {
  const void* skeleton = nullptr;  // of the model the men below were read from
  const void* bones = nullptr;
  const void* instance = nullptr;  // its Granny model instance now
  int men = 0;
  Man man[kMaxMen];
  Side side[2];
  bool placed = false;    // the four below are known
  float x = 0.0f, z = 0.0f;
  float heading = 0.0f;   // the unit's at the last update: degrees, 0 along +z, growing toward +x
  float shown = 0.0f;     // the model's
  float speed = 0.0f;     // and its pace, degrees a second
  float swing = 0.0f;     // shown - heading: what the root of the model is turned by
  std::int32_t turnAt = -1;  // for the log: when the turn under way began
  float turnBy = 0.0f;
};

std::unordered_map<std::int32_t, Wagon> g_wagons;  // unit ID -> its state (the nodes stay where they are)
uhc::WorldRef g_world;
std::int32_t g_last = -1;    // game time of the last update
std::int32_t g_scan = 0;     // the next unit to look at

// The posed instances: an open hash table, emptied by a new number.
struct Slot {
  const void* instance;
  const Wagon* wagon;
  std::uint32_t number;
};
Slot g_slots[kTableSize] = {};
std::uint32_t g_number = 1;
unsigned g_posed = 0;

unsigned HashOf(const void* p) {
  return (static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(p)) >> 4) * 2654435761u >> 22;
}
static_assert(kTableSize == 1u << (32 - 22));

void Forget() {
  g_wagons.clear();
  g_posed = 0;
  ++g_number;
  g_last = -1;
  g_scan = 0;
}

void ResetForDataLoad(char*) {
  g_arcs.clear();
  g_protos.clear();
  g_tagLines = 0;
  Forget();
}

// ----- Granny

struct GrannyTransform {
  std::uint32_t flags;  // 1 a position, 2 an orientation
  float position[3];
  float orientation[4];  // x, y, z, w
  float scaleShear[9];
};

using GetSourceModelFn = const char*(__stdcall*)(const void* instance);
using LocalTransformFn = GrannyTransform*(__stdcall*)(void* pose, int bone);

GetSourceModelFn g_getSourceModel = nullptr;
LocalTransformFn g_localTransform = nullptr;

void QuatMul(const float* a, const float* b, float* out) {  // a then b in a's frame
  const float x = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
  const float y = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
  const float z = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3];
  const float w = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
  out[0] = x;
  out[1] = y;
  out[2] = z;
  out[3] = w;
}

void Rotate(const float* q, const float* v, float* out) {
  const float t[3] = {2.0f * (q[1] * v[2] - q[2] * v[1]), 2.0f * (q[2] * v[0] - q[0] * v[2]),
                      2.0f * (q[0] * v[1] - q[1] * v[0])};
  out[0] = v[0] + q[3] * t[0] + (q[1] * t[2] - q[2] * t[1]);
  out[1] = v[1] + q[3] * t[1] + (q[2] * t[0] - q[0] * t[2]);
  out[2] = v[2] + q[3] * t[2] + (q[0] * t[1] - q[1] * t[0]);
}

// A bone's place in the model at rest: -t R^-1 of its inverse matrix (rows; the translation is the last one).
void RestPlace(const char* bone, float* out) {
  const float* m = reinterpret_cast<const float*>(bone + 0x4C);
  const float a = m[0], b = m[1], c = m[2], d = m[4], e = m[5], f = m[6], g = m[8], h = m[9], i = m[10];
  const float det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
  out[0] = out[1] = out[2] = 0.0f;
  if (std::fabs(det) < 1e-9f) {
    return;
  }
  const float x = -m[12] / det, y = -m[13] / det, z = -m[14] / det;
  out[0] = x * (e * i - f * h) + y * (f * g - d * i) + z * (d * h - e * g);
  out[1] = x * (c * h - b * i) + y * (a * i - c * g) + z * (b * g - a * h);
  out[2] = x * (b * f - c * e) + y * (c * d - a * f) + z * (a * e - b * d);
}

const char* BoneAt(const char* bones, int i) { return bones + static_cast<std::uint32_t>(i) * kGrannyBoneSize; }

// The men of a model, read when it is not the one of the last update; those of the same name keep their angle.
void ReadMen(Wagon& wagon, const char* skeleton, const char* unit) {
  Man old[kMaxMen];
  const int oldMen = wagon.men;
  std::copy(wagon.man, wagon.man + kMaxMen, old);
  const std::int32_t count = Field<std::int32_t>(skeleton, 4);
  const char* bones = Field<const char*>(skeleton, 8);
  wagon.skeleton = skeleton;
  wagon.bones = bones;
  wagon.men = 0;
  for (int i = 0; bones != nullptr && i < count && i < 512 && wagon.men < kMaxMen; ++i) {
    const char* name = Field<const char*>(BoneAt(bones, i), 0);
    if (name == nullptr || _strnicmp(name, "bone_aim_", 9) != 0) {
      continue;
    }
    Man man;
    strncpy_s(man.name, name, _TRUNCATE);
    man.bone = i;
    bool armed = false;
    for (int j = i + 1; j < count && j < 512 && !armed; ++j) {  // a bone's parent comes before it
      const char* child = Field<const char*>(BoneAt(bones, j), 0);
      if (child == nullptr || _strnicmp(child, "bone_muzzle", 11) != 0) {
        continue;
      }
      int up = Field<std::int32_t>(BoneAt(bones, j), 4);
      for (int guard = 0; up > i && guard < 64; ++guard) {
        up = Field<std::int32_t>(BoneAt(bones, up), 4);
      }
      if (up == i) {
        man.side = child[11] == 'l' || child[11] == 'L' ? 1 : 0;
        RestPlace(BoneAt(bones, j), man.muzzle);
        armed = true;
      }
    }
    if (!armed) {
      continue;  // no muzzle below it: no side to look to
    }
    RestPlace(BoneAt(bones, i), man.pivot);
    for (int k = 0; k < oldMen; ++k) {
      if (_stricmp(old[k].name, man.name) == 0) {
        man.yaw = old[k].yaw;
        man.homeFrom = old[k].homeFrom;
        man.homeAt = old[k].homeAt;
        man.firedAt = old[k].firedAt;
        man.recoil = old[k].recoil;
        man.logged = old[k].logged;
      }
    }
    wagon.man[wagon.men++] = man;
    if (Logs()) {
      uhc::Log(L"broadsideAim: unit %d (%hs), model %hs: %hs, bone %d, fires to the %ls; turns at %.2f %.2f %.2f, his "
               L"muzzle at %.2f %.2f %.2f, now at %.1f degrees", Field<std::int32_t>(unit, 0x10),
               ProtoName(Field<const char*>(unit, 0x5C)), Field<const char*>(skeleton, 0), man.name, i,
               man.side == 0 ? L"right" : L"left", static_cast<double>(man.pivot[0]), static_cast<double>(man.pivot[1]),
               static_cast<double>(man.pivot[2]), static_cast<double>(man.muzzle[0]),
               static_cast<double>(man.muzzle[1]), static_cast<double>(man.muzzle[2]), static_cast<double>(man.yaw));
    }
  }
  if (wagon.men == 0 && oldMen > 0 && Logs()) {
    uhc::Log(L"broadsideAim: unit %d: its model now (%hs, %d bones) has no bone_aim_* with a muzzle below",
             Field<std::int32_t>(unit, 0x10), Field<const char*>(skeleton, 0), count);
  }
}

// The unit's own model as it is now (its attachments have no aim bones to look for).
void FindModel(Wagon& wagon, const char* unit) {
  wagon.instance = nullptr;
  const char* visual = Field<const char*>(unit, 0x60);
  const char* node = visual == nullptr ? nullptr : Field<const char*>(visual, 0x1C);
  if (node == nullptr || Field<std::uint32_t>(node, 0) != kModelNodeVtable) {
    return;
  }
  const void* instance = Field<const void*>(node, 0x24);  // [node+24h]
  const char* model = instance == nullptr ? nullptr : g_getSourceModel(instance);
  const char* skeleton = model == nullptr ? nullptr : Field<const char*>(model, 4);
  if (skeleton == nullptr) {
    return;
  }
  bool same = wagon.skeleton == skeleton && wagon.bones == Field<const void*>(skeleton, 8);
  for (int i = 0; same && i < wagon.men; ++i) {  // another model may be loaded where the last one was
    const char* name = wagon.man[i].bone < Field<std::int32_t>(skeleton, 4)
                           ? Field<const char*>(BoneAt(static_cast<const char*>(wagon.bones), wagon.man[i].bone), 0)
                           : nullptr;
    same = name != nullptr && _strnicmp(name, wagon.man[i].name, sizeof wagon.man[i].name - 1) == 0;
  }
  if (!same) {
    ReadMen(wagon, skeleton, unit);
  }
  wagon.instance = instance;
}

void Pose(const Wagon& wagon) {
  if (g_posed >= kTableSize / 2) {
    return;  // more than 512 wagons aim at once: the rest hold their guns straight
  }
  for (unsigned i = HashOf(wagon.instance);; i = (i + 1) % kTableSize) {
    if (g_slots[i].number != g_number) {
      g_slots[i] = Slot{wagon.instance, &wagon, g_number};
      ++g_posed;
      return;
    }
  }
}

// At each pose the game builds for a model (grannyhooks.h).
void AfterSample(void* instance, int first, int count, void* pose) {
  if (g_posed == 0) {
    return;
  }
  const Wagon* wagon = nullptr;
  for (unsigned i = HashOf(instance); g_slots[i].number == g_number; i = (i + 1) % kTableSize) {
    if (g_slots[i].instance == instance) {
      wagon = g_slots[i].wagon;
      break;
    }
  }
  if (wagon == nullptr) {
    return;
  }
  if (GrannyTransform* root = wagon->swing != 0.0f && first == 0 && count > 0 ? g_localTransform(pose, 0) : nullptr) {
    const float h = wagon->swing * kPi / 360.0f;
    const float turn[4] = {0.0f, std::sin(h), 0.0f, std::cos(h)};
    float moved[3];
    if ((root->flags & 2) != 0) {
      float turned[4];
      QuatMul(turn, root->orientation, turned);
      std::memcpy(root->orientation, turned, sizeof turned);
    } else {
      std::memcpy(root->orientation, turn, sizeof turn);
    }
    if ((root->flags & 1) != 0) {
      Rotate(turn, root->position, moved);
      std::memcpy(root->position, moved, sizeof moved);
    }
    root->flags |= 2;
  }
  for (int i = 0; i < wagon->men; ++i) {
    const Man& man = wagon->man[i];
    if ((man.yaw == 0.0f && man.recoil == 0.0f) || man.bone < first || man.bone >= first + count) {
      continue;
    }
    GrannyTransform* t = g_localTransform(pose, man.bone);
    if (t == nullptr) {
      continue;
    }
    if ((t->flags & 2) == 0) {
      t->orientation[0] = t->orientation[1] = t->orientation[2] = 0.0f;
      t->orientation[3] = 1.0f;
    }
    if ((t->flags & 1) == 0) {
      t->position[0] = t->position[1] = t->position[2] = 0.0f;
    }
    const float h = man.yaw * kPi / 360.0f;
    const float turn[4] = {0.0f, std::sin(h), 0.0f, std::cos(h)};
    float turned[4];
    QuatMul(t->orientation, turn, turned);
    std::memcpy(t->orientation, turned, sizeof turned);
    if (man.recoil != 0.0f) {  // away from where the gun points: +x of the turned bone for the left, -x for the right
      const float back[3] = {man.side == 0 ? -man.recoil : man.recoil, 0.0f, 0.0f};
      float moved[3];
      Rotate(turned, back, moved);
      for (int k = 0; k < 3; ++k) {
        t->position[k] += moved[k];
      }
    }
    t->flags |= 3;
  }
}

// ----- The unit's frame

struct Frame {
  float right[3], up[3], forward[3];
  const float* place;
};

// The unit's axes: what the game places a muzzle with (0x4A9925).
Frame UnitFrame(const char* unit) {
  Frame f;
  std::memcpy(f.forward, unit + 0x20, sizeof f.forward);
  std::memcpy(f.up, unit + 0x2C, sizeof f.up);
  std::memcpy(f.right, unit + 0x38, sizeof f.right);
  f.place = Vec(unit, 0x14);
  return f;
}

// A frame turned about its up: forward goes to right.
Frame Turned(const Frame& f, float s, float c) {
  Frame g = f;
  for (int i = 0; i < 3; ++i) {
    g.forward[i] = c * f.forward[i] + s * f.right[i];
    g.right[i] = c * f.right[i] - s * f.forward[i];
  }
  return g;
}

// The axes the body is drawn with: turned about the unit's up to the direction its linked sections trail in, and by the
// swing of the model.
Frame BodyFrame(const char* unit, float swing) {
  const float a0 = swing * kPi / 180.0f;
  const Frame f = Turned(UnitFrame(unit), std::sin(a0), std::cos(a0));
  const char* visual = Field<const char*>(unit, 0x60);
  const float* late = visual == nullptr ? nullptr : Vec(visual, 0x6C);
  if (late == nullptr || !(late[0] * late[0] + late[2] * late[2] > 0.25f)) {
    return f;  // no section trails
  }
  const Frame u = UnitFrame(unit);
  const float a = late[0] * u.right[0] + late[1] * u.right[1] + late[2] * u.right[2];
  const float b = late[0] * u.forward[0] + late[1] * u.forward[1] + late[2] * u.forward[2];
  const float len = std::sqrt(a * a + b * b);
  if (!(b > 0.0f) || len < 1e-3f) {
    return f;
  }
  return Turned(f, a / len, b / len);
}

void ToFrame(const Frame& f, const float* v, float* out) {
  out[0] = v[0] * f.right[0] + v[1] * f.right[1] + v[2] * f.right[2];
  out[1] = v[0] * f.up[0] + v[1] * f.up[1] + v[2] * f.up[2];
  out[2] = v[0] * f.forward[0] + v[1] * f.forward[1] + v[2] * f.forward[2];
}

void FromFrame(const Frame& f, const float* v, float* out) {
  for (int i = 0; i < 3; ++i) {
    out[i] = v[0] * f.right[i] + v[1] * f.up[i] + v[2] * f.forward[i];
  }
}

// v turned about y by an angle: +z goes to +x.
void TurnAboutUp(float degrees, float* v) {
  const float a = degrees * kPi / 180.0f, x = v[0], z = v[2];
  v[0] = x * std::cos(a) + z * std::sin(a);
  v[2] = z * std::cos(a) - x * std::sin(a);
}

// The side of the unit a point is on, as the fire step takes it (0x4C12EE..0x4C1351): 0 right, 1 left.
int SideOf(const char* unit, const float* point) {
  const float dx = point[0] - Field<float>(unit, 0x14);
  const float dz = point[2] - Field<float>(unit, 0x1C);
  return dx * Field<float>(unit, 0x28) - dz * Field<float>(unit, 0x20) >= 0.0f ? 0 : 1;
}

// ----- The targets

// The unit's attacks with the tag: the manager's list [[unit+58h]+14h] {count +0, data +8} and their children
// [action+40h]. The list and not the current action: a unit fires as it walks.
const char* FindBroadside(const char* list, const char* unit, int depth, float* arc) {
  const std::int32_t count = Field<std::int32_t>(list, 0);
  const char* const* actions = Field<const char* const*>(list, 8);
  for (std::int32_t i = 0; actions != nullptr && i < count && i < 64; ++i) {
    const char* action = actions[i];
    if (action == nullptr) {
      continue;
    }
    if (Field<std::uint8_t>(action, 0x60) == kBroadsideAttack && (*arc = ArcOf(action, unit)) > 0.0f) {
      return action;
    }
    if (depth < 4) {
      if (const char* inner = FindBroadside(action + 0x40, unit, depth + 1, arc)) {
        return inner;
      }
    }
  }
  return nullptr;
}

const char* TargetFor(const char* world, const char* unit, const char* unitAction, std::int32_t id, int side,
                      float slack) {
  const char* target = UnitById(world, id);
  if (target == nullptr || target == unit || SideOf(unit, Vec(target, 0x14)) != side || !Alive(target) ||
      Inside(target)) {
    return nullptr;
  }
  const std::int32_t player = uhc::LocalPlayer();
  return Virtual<InRangeFn>(unit, 0xCC)(unit, target, Field<float>(unitAction, 0x24) + slack) &&
                 (player < 0 || kIsSeeable(target, player))
             ? target
             : nullptr;
}

// The nearest unit on a side that this attack would take (0x489ECC answers with the attack's own index) and that the
// unit's player sees.
const char* Search(const char* world, const char* unit, const char* unitAction, int side) {
  static IdList hits = {nullptr, 0, 0};
  const char* player = Field<const char*>(unit, 0x44);
  const char* proto = Field<const char*>(unit, 0x5C);
  const char* set = Field<const char*>(proto, 0x44);
  const char* manager = Field<const char*>(unit, 0x58);
  const std::int32_t mode = Field<std::int32_t>(manager, 0xA8);
  const char* tactic = set != nullptr && mode >= 0 && mode < Field<std::int32_t>(set, 0x14)
                           ? Field<const char* const*>(set, 0x10)[mode]
                           : nullptr;
  if (player == nullptr || tactic == nullptr) {
    return nullptr;
  }
  const std::int32_t owner = Field<std::int32_t>(player, 0);
  const std::int32_t attack = Field<std::int32_t>(Field<const char*>(unitAction, 4), 0);
  const float range = Field<float>(unitAction, 0x24);
  hits.count = 0;
  kUnitsNear(world, Vec(unit, 0x14), range + kWidest, 1, &hits);
  const char* best = nullptr;
  float least = 0.0f;
  for (std::int32_t i = 0; hits.data != nullptr && i < hits.count; ++i) {
    const char* other = UnitById(world, hits.data[i]);
    if (other == nullptr || Field<const char*>(other, 0x44) == player || Field<const char*>(other, 0x5C) == nullptr ||
        TargetFor(world, unit, unitAction, hits.data[i], side, 0.0f) == nullptr || !kIsSeeable(other, owner) ||
        kAttackFor(tactic, unit, other, 1, 1, 0, 0, range) != attack) {
      continue;
    }
    const float way = Virtual<DistanceFn>(unit, 0xBC)(unit, other);
    if (best == nullptr || way < least) {
      best = other;
      least = way;
    }
  }
  return best;
}

float Smooth(float x) { return x <= 0.0f ? 0.0f : x >= 1.0f ? 1.0f : x * x * (3.0f - 2.0f * x); }

float RecoilAt(std::int32_t ms) {
  const float t = static_cast<float>(ms);
  if (ms < 0 || t >= kRecoilMs) {
    return 0.0f;
  }
  return t < kRecoilOutMs ? kRecoil * t / kRecoilOutMs
                          : kRecoil * (1.0f - Smooth((t - kRecoilOutMs) / (kRecoilMs - kRecoilOutMs)));
}

float Wrap(float degrees) { return std::remainder(degrees, 360.0f); }

// The sections of the model that trail behind the unit (<linksection> of constraint 1) turn with it for once: their
// direction [visual+6Ch] and their matrices [visual+7Ch] (30h bytes each: rows the world's x, y, z, columns the axes and
// the place), as the update 0x48129A left them. Only the drawing reads both (towBend and moveStartAnimation write the
// first too).
void CarrySections(char* visual, float by) {
  float* late = reinterpret_cast<float*>(visual + 0x6C);
  const char* sections = Field<const char*>(visual, 0x94);
  float* matrices = Field<float*>(visual, 0x7C);
  if ((late[0] == 0.0f && late[2] == 0.0f) || sections == nullptr || matrices == nullptr) {
    return;
  }
  TurnAboutUp(by, late);
  const char* const* list = Field<const char* const*>(sections, 0);
  for (std::int32_t i = 0; list != nullptr && i < Field<std::int32_t>(sections, 4) && i < 16; ++i) {
    if (list[i] == nullptr || Field<std::int32_t>(list[i], 4) != 1) {
      continue;
    }
    float* m = matrices + i * 12;
    for (int c = 0; c < 3; ++c) {
      float v[3] = {m[c], m[4 + c], m[8 + c]};
      TurnAboutUp(by, v);
      m[c] = v[0];
      m[8 + c] = v[2];
    }
  }
}

// How far the drawn model is behind the unit's own turn. It is behind only in a turn on the spot with a target (`attacks`):
// a unit that walks is drawn as the game turns it.
void Swing(Wagon& wagon, const char* unit, bool attacks, std::int32_t now, std::int32_t ms) {
  const float x = Field<float>(unit, 0x14), z = Field<float>(unit, 0x1C);
  const float heading = std::atan2(Field<float>(unit, 0x20), Field<float>(unit, 0x28)) * 180.0f / kPi;
  const float by = Wrap(heading - wagon.heading), way = std::hypot(x - wagon.x, z - wagon.z);
  const bool known = wagon.placed;
  wagon.placed = true;
  wagon.x = x;
  wagon.z = z;
  wagon.heading = heading;
  if (!known || (by == 0.0f && wagon.swing == 0.0f)) {
    wagon.shown = heading;
    wagon.speed = 0.0f;
    return;
  }
  const bool stands = way * 1000.0f <= kStands * static_cast<float>(ms) + 0.01f;
  if (by != 0.0f && attacks && stands) {
    if (char* visual = Field<char*>(unit, 0x60)) {
      CarrySections(visual, by);
    }
    if (wagon.turnAt < 0) {
      wagon.turnAt = now - ms;
      wagon.turnBy = 0.0f;
    }
    wagon.turnBy += by;
  } else {
    wagon.shown += by;
    if (wagon.turnAt >= 0) {
      if (std::fabs(wagon.turnBy) >= 1.0f && Logs()) {
        uhc::Log(L"broadsideAim: %d ms, unit %d turned %.1f degrees on the spot in %d ms; the model is %.1f behind", now - ms,
                 Field<std::int32_t>(unit, 0x10), static_cast<double>(wagon.turnBy), now - ms - wagon.turnAt,
                 static_cast<double>(wagon.swing));
      }
      wagon.turnAt = -1;
    }
  }
  // critically damped: it neither starts nor stops with a jerk, and does not swing past
  const float t = static_cast<float>(ms) / 1000.0f, e = std::exp(-kSwing * t);
  const float off = Wrap(wagon.shown - heading), pull = wagon.speed + kSwing * off;
  float left = (off + pull * t) * e;
  wagon.speed = (wagon.speed - kSwing * pull * t) * e;
  if (std::fabs(left) > kMostSwing) {
    left = std::copysign(kMostSwing, left);
    wagon.speed = t > 0.0f ? by / t : 0.0f;
  } else if (std::fabs(left) < 0.02f && std::fabs(wagon.speed) < 1.0f) {
    left = wagon.speed = 0.0f;
  }
  wagon.swing = left;
  wagon.shown = heading + left;
}

// One update of a unit's men, `ms` of game time after the last.
void Move(Wagon& wagon, const char* world, const char* unit, std::int32_t now, std::int32_t ms) {
  FindModel(wagon, unit);
  float arc = 0.0f;
  const char* manager = Field<const char*>(unit, 0x58);
  const bool dead = !Alive(unit) || Field<float>(unit, 0x64) <= 0.0f;
  const char* attack = manager == nullptr || dead ? nullptr : FindBroadside(manager + 0x14, unit, 0, &arc);
  const char* targets[2] = {};
  for (int s = 0; s < 2; ++s) {
    Side& side = wagon.side[s];
    if (attack != nullptr) {
      for (const std::int32_t id : {Field<std::int32_t>(attack, 0x14), side.firedAt, side.found}) {
        targets[s] = targets[s] != nullptr ? targets[s] : TargetFor(world, unit, attack, id, s, kRangeSlack);
      }
      if (targets[s] == nullptr && now >= side.searchAt) {
        side.searchAt = now + kSearchMs;
        targets[s] = Search(world, unit, attack, s);
        side.found = targets[s] == nullptr ? -1 : Field<std::int32_t>(targets[s], 0x10);
      }
    }
    if (targets[s] != nullptr) {
      side.seenMs = now;
    }
    const std::int32_t id = targets[s] == nullptr ? -1 : Field<std::int32_t>(targets[s], 0x10);
    if (id != side.target) {
      side.target = id;
      if (Logs()) {
        uhc::Log(L"broadsideAim: %d ms, unit %d, %ls side: target %d (%hs)", now, Field<std::int32_t>(unit, 0x10),
                 s == 0 ? L"right" : L"left", id,
                 targets[s] == nullptr ? "none" : ProtoName(Field<const char*>(targets[s], 0x5C)));
      }
    }
  }
  if (wagon.instance == nullptr || wagon.men == 0) {
    return;
  }
  Swing(wagon, unit, attack != nullptr, now, ms);
  const Frame body = BodyFrame(unit, wagon.swing);
  bool turned = wagon.swing != 0.0f;
  for (int i = 0; i < wagon.men; ++i) {
    Man& man = wagon.man[i];
    const Side& side = wagon.side[man.side];
    float want = 0.0f, full = 0.0f;
    if (const char* target = targets[man.side]) {
      const float* at = Vec(target, 0x14);
      const float d[3] = {at[0] - body.place[0], at[1] - body.place[1], at[2] - body.place[2]};
      float v[3];
      ToFrame(body, d, v);
      const float x = v[0] - man.pivot[0], z = v[2] - man.pivot[2];
      full = (man.side == 0 ? std::atan2(-z, x) : std::atan2(z, -x)) * 180.0f / kPi;
      want = std::clamp(full, -arc, arc);
      const float step = kTurnRate * static_cast<float>(ms) / 1000.0f;
      man.yaw += std::clamp(want - man.yaw, -step, step);
      man.homeAt = -1;
    } else if (man.yaw != 0.0f && (side.seenMs < 0 || now - side.seenMs >= kHoldMs || dead)) {
      if (man.homeAt < 0) {
        man.homeAt = now;
        man.homeFrom = man.yaw;
      }
      const float left = 1.0f - Smooth(static_cast<float>(now - man.homeAt) / (dead ? kDeadMs : kHomeMs));
      man.yaw = left > 0.0f ? man.homeFrom * left : 0.0f;
    }
    man.recoil = man.firedAt < 0 ? 0.0f : RecoilAt(now - man.firedAt);
    turned = turned || man.yaw != 0.0f || man.recoil != 0.0f;
    if (g_log && std::fabs(man.yaw - man.logged) >= 1.0f && Logs()) {
      man.logged = man.yaw;
      uhc::Log(L"broadsideAim: %d ms, unit %d %hs at %.1f degrees (target %d at %.1f, wants %.1f)", now,
               Field<std::int32_t>(unit, 0x10), man.name, static_cast<double>(man.yaw), side.target,
               static_cast<double>(full), static_cast<double>(want));
    }
  }
  if (turned) {
    Pose(wagon);
  }
}

void Tick(char* world, std::int32_t) {
  if (g_protos.empty() || world == nullptr) {
    return;
  }
  const std::int32_t now = Field<std::int32_t>(world, 0x108);
  if (world != g_world || now < g_last || now - g_last > kLongestStep) {  // a new game, or a saved one
    Forget();
    g_world = world;
  }
  const std::int32_t ms = g_last < 0 ? 0 : now - g_last;
  g_last = now;
  g_posed = 0;
  ++g_number;

  // the units of the tagged types, a slice of the world at a time
  const std::int32_t count = Field<std::int32_t>(world, 0x10);
  const char* const* units = Field<const char* const*>(world, 0x0C);
  if (g_scan >= count) {
    g_scan = 0;
  }
  for (const std::int32_t end = std::min(count, g_scan + kScanSlice); units != nullptr && g_scan < end; ++g_scan) {
    if (const char* unit = units[g_scan]; unit != nullptr && Tagged(unit)) {
      g_wagons.try_emplace(Field<std::int32_t>(unit, 0x10));
    }
  }
  for (auto it = g_wagons.begin(); it != g_wagons.end();) {
    const char* unit = UnitById(world, it->first);
    if (unit == nullptr || !Tagged(unit)) {
      it = g_wagons.erase(it);
      continue;
    }
    Move(it->second, world, unit, now, ms);
    ++it;
  }
}

// At each broadside shot (broadsideshots.h): whose gun it is, who it goes to, and its effect at the end of that gun.
void Shot(const uhc::BroadsideShot& shot) {
  const char* unit = Field<const char*>(shot.unitAction, 0x10);
  if (g_protos.empty() || unit == nullptr || !Tagged(unit) || ArcOf(shot.unitAction, unit) <= 0.0f) {
    return;
  }
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  const char* world = game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
  const auto found = g_wagons.find(Field<std::int32_t>(unit, 0x10));
  if (world == nullptr || world != g_world || found == g_wagons.end() || found->second.men == 0) {
    return;
  }
  Wagon& wagon = found->second;
  // the man whose muzzle is nearest to the shot's, in the model
  const Frame frame = UnitFrame(unit);
  const float d[3] = {shot.muzzle[0] - frame.place[0], shot.muzzle[1] - frame.place[1], shot.muzzle[2] - frame.place[2]};
  float at[3];
  ToFrame(frame, d, at);
  Man* man = nullptr;
  float nearest = 0.0f;
  for (int i = 0; i < wagon.men; ++i) {
    const float* m = wagon.man[i].muzzle;
    const float way = std::hypot(m[0] - at[0], m[1] - at[1], m[2] - at[2]);
    if (man == nullptr || way < nearest) {
      man = &wagon.man[i];
      nearest = way;
    }
  }
  const std::int32_t now = Field<std::int32_t>(world, 0x108);
  man->firedAt = now;
  if (shot.target != nullptr) {
    wagon.side[man->side].firedAt = Field<std::int32_t>(shot.target, 0x10);
  }
  // the effect's place and axes: into the model, turned about his bone, and back with the body as it is drawn
  const Frame body = BodyFrame(unit, wagon.swing);
  float place[3] = {};
  for (int c = 0; c < 4; ++c) {
    float v[3], m[3];
    for (int r = 0; r < 3; ++r) {
      v[r] = shot.effect[r * 4 + c] - (c == 3 ? frame.place[r] : 0.0f);
    }
    ToFrame(frame, v, m);
    for (int k = 0; c == 3 && k < 3; ++k) {
      m[k] -= man->pivot[k];
    }
    TurnAboutUp(man->yaw, m);
    for (int k = 0; c == 3 && k < 3; ++k) {
      m[k] += man->pivot[k];
      place[k] = m[k];
    }
    FromFrame(body, m, v);
    for (int r = 0; r < 3; ++r) {
      shot.effect[r * 4 + c] = v[r] + (c == 3 ? body.place[r] : 0.0f);
    }
  }
  if (Logs()) {
    uhc::Log(L"broadsideAim: %d ms, unit %d fires at %d: %hs at %.1f degrees; the shot leaves %.3f %.3f %.3f (%.2f from "
             L"his muzzle at rest), its effect %.3f %.3f %.3f", now, Field<std::int32_t>(unit, 0x10),
             shot.target == nullptr ? -1 : Field<std::int32_t>(shot.target, 0x10), man->name,
             static_cast<double>(man->yaw), static_cast<double>(at[0]), static_cast<double>(at[1]),
             static_cast<double>(at[2]), static_cast<double>(nearest), static_cast<double>(place[0]),
             static_cast<double>(place[1]), static_cast<double>(place[2]));
  }
}

}  // namespace

namespace uhc {

Outcome ApplyBroadsideAim(const Config& config) {
  const Config::Args* args = config.First("broadsideAim");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else {
      Log(L"broadsideAim: unexpected argument %hs (expected: [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  const char* who = "broadsideAim";
  g_getSourceModel = reinterpret_cast<GetSourceModelFn>(GrannyExport("_GrannyGetSourceModel@4", who));
  g_localTransform = reinterpret_cast<LocalTransformFn>(GrannyExport("_GrannyGetLocalPoseTransform@8", who));
  if (g_getSourceModel == nullptr || g_localTransform == nullptr ||
      !VerifyAll(who, {&sites::kUnitIsSeeable, &sites::kUnitsNearPoint, &sites::kAttackForTarget}) ||
      !OnDatabaseLoad(&ResetForDataLoad) || !AddActionTagHandler(&ActionTagRead) ||
      !AddBroadsideShotObserver(&Shot, who) || !AddWorldTick(&Tick) || !AddGrannySampleObserver(&AfterSample, who)) {
    return Outcome::kFailed;
  }
  Log(L"broadsideAim: the men of a BroadsideAttack action with <BroadsideAim> (the model's bones bone_aim_*) turn to the "
      L"enemy of their side (display only)%ls", g_log ? L"; angles and shots logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
