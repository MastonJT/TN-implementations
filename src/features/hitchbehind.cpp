// hitchBehind: a gun is hitched up where it stands: as the change to Limber ends, its unit is turned round and set back.
//
// Stock: a gun looks forward in the line and backward in tow, and a unit keeps its heading and its place through a change
// of mode (unit action 2Ah). So the clip of that change has to swing the gun half a turn round, team and all.
//
// hitchBehind: when the change ends (the call of 0x4F7389 at 0x4F7513, which sets the new tactic) and the unit is now in
// its tactic Limber, it is turned half round and set back by the metres of the line: the place of the hitch, which is
// the unit's own place in tow. The game's setter does it (0x48CE2D, a walking unit's own), so it is one step of the unit: the
// next update of the world puts it there, and the frame drawn before that still has the old place and the old clip.
// The clip can then leave the gun alone and bring the team to its trail.
//
// The next clip comes in with a crossfade of a quarter of a second, between a pose made for the old heading and one made
// for the new. So the clip turns its root bone round before it ends, with everything else held still against it: at the
// end only the root differs from the clip in tow. From the moment the unit is turned, its root bone and those of the
// models hung on it are held at rest (after the sampling, grannyhooks.h) until the crossfade is over.
// The turn is simulation state only: the unit, its tactic, its place. The bones are display.
//
// With the name of a clip at the end of the line, the way back can leave the gun alone too. As a change out of Limber
// starts (modechange.h), the unit's target is looked at ([action+14h], the one the change is made for). With one ahead the
// tactic's own clip plays, which swings the gun round to it. With none, or with one behind, where the gun already points, the
// named clip plays instead, and as it ends the unit is turned round and set on the gun's place, in the very same way.
#include "hitchbehind.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <unordered_set>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../grannyhooks.h"
#include "../log.h"
#include "../modechange.h"
#include "../patch.h"
#include "../worldtick.h"
#include "../worldref.h"
#include "towbend.h"

namespace {

constexpr std::uintptr_t kGameGlobal = 0x00C66234;
constexpr std::uint32_t kModelNode = 0x00B964A0;
constexpr std::int32_t kHoldMs = 600;  // game time: the crossfade takes 250 ms of its clip

struct Gun {
  std::string proto;
  float back = 0;    // metres
  std::string lay;   // the clip that leaves the gun where it stands, "" for none
};
struct Transform {
  std::uint32_t flags;
  float position[3], rotation[4], scale[9];
};

std::vector<Gun> g_guns;
struct Turned {
  uhc::WorldRef world;
  std::int32_t at;       // game time
  float ahead[3];        // the way it will look
  bool there = false;    // and it does
};
std::map<std::int32_t, Turned> g_held;             // by unit
std::map<std::int32_t, const char*> g_laid;        // by unit, the world: its change out of Limber leaves the gun where it stands
std::unordered_set<const void*> g_instances;       // of the models whose root is held, built again at every tick

using SetTacticFn = void(__thiscall*)(char* actions, std::int32_t tactic);
using SetPlaceFn = void(__thiscall*)(char* unit, const float* place);
using UnitByIdFn = char*(__thiscall*)(char* world, std::int32_t id);
using LocalFn = Transform*(__stdcall*)(void* pose, int bone);
const auto kSetTactic = reinterpret_cast<SetTacticFn>(0x004F7389);
const auto kSetPlace = reinterpret_cast<SetPlaceFn>(uhc::sites::kUnitSetPlace.va);
const auto kUnitById = reinterpret_cast<UnitByIdFn>(uhc::sites::kUnitById.va);
using StringFromFn = void(__thiscall*)(void** string, const wchar_t* text);
using StringFreeFn = void(__thiscall*)(void** string);
using ResolveFn = std::int32_t(__thiscall*)(const char* unit, void* const* name);
const auto kStringFrom = reinterpret_cast<StringFromFn>(uhc::sites::kBStringFromWide.va);
const auto kStringFree = reinterpret_cast<StringFreeFn>(uhc::sites::kBStringFree.va);
const auto kResolve = reinterpret_cast<ResolveFn>(uhc::sites::kMoveStartResolveAnim.va);
LocalFn g_local = nullptr;

template <typename T>
T Field(const void* base, std::size_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

const Gun* GunOf(const char* unit) {
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  for (const Gun& g : g_guns) {
    if (name != nullptr && _stricmp(g.proto.c_str(), name) == 0) {
      return &g;
    }
  }
  return nullptr;
}

char* World() {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  return game == nullptr ? nullptr : Field<char*>(game, 0x13C);
}

void HoldModel(const char* visual) {
  const char* node = visual == nullptr ? nullptr : Field<const char*>(visual, 0x1C);
  const void* instance = node != nullptr && Field<std::uint32_t>(node, 0) == kModelNode ? Field<const void*>(node, 0x24) : nullptr;
  if (instance != nullptr) {
    g_instances.insert(instance);
  }
}

// The unit's own model and those hung on it.
void HoldModels(const char* unit) {
  const char* visual = Field<const char*>(unit, 0x60);
  HoldModel(visual);
  if (visual == nullptr) {
    return;
  }
  const char* const* hung = Field<const char* const*>(visual, 0x24);
  for (std::int32_t i = 0; hung != nullptr && i < Field<std::int32_t>(visual, 0x28) && i < 16; ++i) {
    HoldModel(hung[i]);
  }
}

void TurnRound(char* unit, float back, bool laid) {
  const float* on = reinterpret_cast<const float*>(unit + 0x20);
  const float level = std::hypot(on[0], on[2]);
  if (!(level > 0)) {
    return;
  }
  const float place[3] = {Field<float>(unit, 0x14) - back * on[0] / level, Field<float>(unit, 0x18),
                          Field<float>(unit, 0x1C) - back * on[2] / level};
  float ahead[3], right[3];
  for (int i = 0; i < 3; ++i) {  // half a turn about its own up
    ahead[i] = -on[i];
    right[i] = -Field<float>(unit, 0x38 + 4 * i);
  }
  kSetPlace(unit, place);
  char* next = Field<char*>(unit, 0x48);  // where the unit is after this update: place, forward, up, right
  if (next == nullptr) {
    return;
  }
  std::memcpy(next + 0x0C, ahead, sizeof ahead);
  std::memcpy(next + 0x24, right, sizeof right);
  if (char* mover = Field<char*>(unit, 0x4C)) {  // and the way it wants to look
    std::memcpy(mover + 0x18, ahead, sizeof ahead);
  }
  const std::int32_t id = Field<std::int32_t>(unit, 0x10), now = Field<std::int32_t>(World(), 0x108);
  uhc::towbend::Placed(id, std::atan2(ahead[0], ahead[2]));
  g_held[id] = {World(), now, {ahead[0], ahead[1], ahead[2]}};
  static int told = 0;
  if (told < 20) {
    ++told;
    uhc::Log(L"hitchBehind: unit %d %ls at %d ms, turned round and set back %.2f m", id, laid ? L"laid down" : L"hitched up", now,
             static_cast<double>(back));
  }
}

// The number of an animation of the unit's model, -1 without it.
std::int32_t Animation(const char* unit, const std::string& name) {
  void* text = nullptr;
  kStringFrom(&text, std::wstring(name.begin(), name.end()).c_str());
  const std::int32_t animation = kResolve(unit, &text);
  kStringFree(&text);
  return animation;
}

// Whether what the change is made for is ahead of the unit: the gun, which looks back in tow, has to come round to it.
bool TargetAhead(const char* unit, const char* action) {
  const std::int32_t id = Field<std::int32_t>(action, 0x14);
  const char* target = id < 0 ? nullptr : kUnitById(World(), id);
  if (target == nullptr) {
    return false;
  }
  const float x = Field<float>(target, 0x14) - Field<float>(unit, 0x14), z = Field<float>(target, 0x1C) - Field<float>(unit, 0x1C);
  return x * Field<float>(unit, 0x20) + z * Field<float>(unit, 0x28) > 0;
}

// A change of mode is about to show its clip (modechange.h).
void PickClip(char* action, bool goesOn) {
  const char* unit = Field<const char*>(action, 0x10);
  const Gun* gun = GunOf(unit);
  if (gun == nullptr || gun->lay.empty() || World() == nullptr || !uhc::towbend::InTow(unit, Field<const char*>(unit, 0x58))) {
    return;
  }
  const std::int32_t id = Field<std::int32_t>(unit, 0x10);
  const auto found = g_laid.find(id);
  const bool lay = goesOn && found != g_laid.end() ? found->second == World() : !TargetAhead(unit, action);
  const std::int32_t clip = lay ? Animation(unit, gun->lay) : -1;
  static int told = 0;
  if (told < 20 && !goesOn) {
    ++told;
    uhc::Log(L"hitchBehind: unit %d leaves the tow at %d ms, its target %d: %ls", id, Field<std::int32_t>(World(), 0x108),
             Field<std::int32_t>(action, 0x14), !lay ? L"it swings round" : clip < 0 ? L"no such clip in its model" : L"it stays as it stands");
  }
  if (clip < 0) {
    g_laid.erase(id);
    return;
  }
  *reinterpret_cast<std::int32_t*>(action + 0x70) = clip;
  g_laid[id] = World();
}

// Whether the change that ends now has played that clip.
bool Laid(const char* unit, const char* actions, const Gun& gun) {
  const char* action = Field<const char*>(actions, 0x24);
  g_laid.erase(Field<std::int32_t>(unit, 0x10));
  return !gun.lay.empty() && action != nullptr && Field<std::uint8_t>(action, 0x60) == 0x2A &&
         Field<std::int32_t>(action, 0x70) == Animation(unit, gun.lay);
}

// In place of the call at 0x4F7513: void thiscall(unit actions, int tactic), ret 4. The change of mode is over.
void __fastcall ChangeEnds(char* actions, void*, std::int32_t tactic) {
  char* unit = Field<char*>(actions, 4);
  const Gun* gun = GunOf(unit);
  const bool before = gun != nullptr && uhc::towbend::InTow(unit, actions);
  const bool laid = before && Laid(unit, actions, *gun);
  kSetTactic(actions, tactic);
  if (gun != nullptr && (laid || !before) && uhc::towbend::InTow(unit, actions) != laid && World() != nullptr && Field<float>(unit, 0x64) > 0) {
    TurnRound(unit, gun->back, laid);
  }
}

void Tick(char* world, std::int32_t) {
  if (g_held.empty()) {
    return;
  }
  const std::int32_t now = Field<std::int32_t>(world, 0x108);
  g_instances.clear();
  for (auto it = g_held.begin(); it != g_held.end();) {
    Turned& turned = it->second;
    char* unit = turned.world == world ? kUnitById(world, it->first) : nullptr;
    if (unit == nullptr || GunOf(unit) == nullptr || now < turned.at || now - turned.at > kHoldMs) {
      it = g_held.erase(it);
      continue;
    }
    ++it;
    const float* on = reinterpret_cast<const float*>(unit + 0x20);
    if (!turned.there && on[0] * turned.ahead[0] + on[2] * turned.ahead[2] > 0) {
      turned.there = true;
      turned.at = now;
      if (char* visual = Field<char*>(unit, 0x60)) {  // the piece behind the hitch looks the same way: it is not bent
        std::memcpy(visual + 0x6C, turned.ahead, sizeof turned.ahead);
      }
    }
    if (turned.there) {
      HoldModels(unit);
    }
  }
}

void Pose(void* instance, int first, int count, void* pose) {
  if (g_instances.empty() || first != 0 || count < 1 || pose == nullptr || g_instances.count(instance) == 0) {
    return;
  }
  if (Transform* root = g_local(pose, 0)) {
    root->flags &= ~3u;  // no place and no turn of its own
    root->position[0] = root->position[1] = root->position[2] = 0;
    root->rotation[0] = root->rotation[1] = root->rotation[2] = 0;
    root->rotation[3] = 1;
  }
}

}  // namespace

namespace uhc {

bool hitchbehind::Listed(const char* unit) { return GunOf(unit) != nullptr; }

Outcome ApplyHitchBehind(const Config& config) {
  const auto* entries = config.All("hitchBehind");
  if (entries == nullptr) {
    return Outcome::kNotConfigured;
  }
  bool lays = false;
  for (const auto& line : *entries) {
    char* end = nullptr;
    const float back = line.size() == 2 || line.size() == 3 ? std::strtof(line[1].c_str(), &end) : -1.f;
    if (end == nullptr || *end != '\0' || line[0].empty() || !(back >= 0 && back <= 10)) {
      Log(L"hitchBehind: expected <proto> <metres from the gun's place to its hitch, 0 to 10> [<clip that leaves it where it stands>]");
      return Outcome::kFailed;
    }
    g_guns.push_back({line[0], back, line.size() == 3 ? line[2] : std::string()});
    lays = lays || line.size() == 3;
  }
  g_local = reinterpret_cast<LocalFn>(GrannyExport("_GrannyGetLocalPoseTransform@8", "hitchBehind"));
  if (g_local == nullptr || !VerifyAll("hitchBehind", {&sites::kModeChangeEnd, &sites::kUnitSetPlace, &sites::kUnitById}) ||
      (lays && (!VerifyAll("hitchBehind", {&sites::kBStringFromWide, &sites::kBStringFree, &sites::kMoveStartResolveAnim}) ||
                !AddModeChangeClip(&PickClip))) ||
      !AddGrannySampleObserver(&Pose, "hitchBehind") || !AddWorldTick(&Tick) ||
      !WriteCall(sites::kModeChangeEnd.va + 0x0A, reinterpret_cast<const void*>(&ChangeEnds))) {
    return Outcome::kFailed;
  }
  for (const Gun& g : g_guns) {
    Log(L"hitchBehind: %hs, %.2f m%hs%hs", g.proto.c_str(), static_cast<double>(g.back), g.lay.empty() ? "" : ", ", g.lay.c_str());
  }
  return Outcome::kApplied;
}

}  // namespace uhc
