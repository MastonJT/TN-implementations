// multiLaunchpoint [log]: an attack action with <MultiLaunchpoint>1</MultiLaunchpoint> (or enabled per player by a Data
// tech effect subtype="MultiLaunchpoint") fires each of the building's launch points independently on a staggered ROF
// schedule, each covering its own cone (halfway to its neighbours, at least minarc degrees, default 60) and picking its
// target inside that cone using the stock auto-attack target priority engine (FUN_0049A098).
//
// Fewer than 2 launch points: stock behaviour.
//
// Hooks:
// - shared launch hook at 0x48F88D (launchhook.h, shared with numberOfShots "projectiles"): intercepts the stock shot,
//   assigns it to the launch point whose cone holds the main target, and maintains the building's staggered schedule;
// - start override at 0x4995C7 (hooks/multilaunchpoint_hooks.asm, right before turretArc's 0x4995D5): puts the chosen
//   launch point's world position at [esp+1Ch..24h] and skips the stock nearest-point loop;
// - shared world tick (worldtick.h): fires each due staggered launch point at ~ROF/N spacing while each launch point
//   respects the building's full effective ROF (including techs and containedUnitsROF).
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <compare>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <map>
#include <set>
#include <string>
#include <unordered_map>

#include "../actiontags.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../launchhook.h"
#include "../log.h"
#include "../patch.h"
#include "../rofreads.h"
#include "../techsubtypes.h"
#include "../unittypes.h"
#include "../worldtick.h"

extern "C" {
void UhcMultiLpStartHook();  // hooks/multilaunchpoint_hooks.asm
void UhcMlpRowFillHook();
void UhcMlpRowMinHook();
std::int32_t g_uhcMultiLpRows = 0;  // the panel row hooks call in only while it is 1
std::int32_t g_uhcMultiLpOverride = 0;
float g_uhcMultiLpStart[3] = {0.0f, 0.0f, 0.0f};
}

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;           // game; +13Ch world, +140h database
constexpr std::uint32_t kLaunchPointTypeAddr = 0x00D6F680;  // ptr to int32 LaunchPoint attach type
constexpr int kMaxLaunchPoints = 16;
constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 2.0f * kPi;
constexpr float kDefaultMinArcDeg = 60.0f;
constexpr float kCenterEpsilonSq = 0.25f;  // 0.5 m: point within this radius of centre covers 360 deg
constexpr float kSearchSlack = 12.0f;
constexpr unsigned kMaxTagLines = 200;
constexpr unsigned kMaxTechLines = 200;
constexpr unsigned kMaxShotLines = 3000;

struct IdList {
  std::int32_t* data;
  std::int32_t count;
  std::int32_t capacity;
};

using AttachCountFn = std::int32_t(__thiscall*)(const char* visual, std::int32_t attachType);
using AttachPosFn = bool(__thiscall*)(const char* unit, std::int32_t attachType, std::int32_t index, float* out3,
                                      std::int32_t world, std::int32_t flag);
using UnitsNearFn = std::int32_t(__thiscall*)(const char* world, const float* point, float radius, char precise,
                                             IdList* out);
using SeeableFn = bool(__thiscall*)(const char* unit, std::int32_t player);
using FinderResetFn = void(__thiscall*)(char* finder);
using FinderRunFn = bool(__thiscall*)(char* finder, IdList* candidates, const char* attacker);
using AliveFn = bool(__thiscall*)(const char* unit);
using InRangeFn = bool(__thiscall*)(const char* unit, const char* target, float range);
using EffectValueFn = void(__cdecl*)(std::uint8_t relativity, float* target, float base, float amount, bool unapply);
using XmlAttributeFn = bool(__thiscall*)(const void* node, const char* name, const void** out);
using XmlTextFn = const char*(__thiscall*)(const void* text);

const auto kAttachCount = reinterpret_cast<AttachCountFn>(0x00484304);
const auto kAttachPos = reinterpret_cast<AttachPosFn>(0x0045F22D);
const auto kUnitsNear = reinterpret_cast<UnitsNearFn>(0x004A1C55);
const auto kIsSeeable = reinterpret_cast<SeeableFn>(0x0048A9EF);
const auto kFinderReset = reinterpret_cast<FinderResetFn>(0x00492716);
const auto kFinderRun = reinterpret_cast<FinderRunFn>(0x0049A098);
const auto kEffectValue = reinterpret_cast<EffectValueFn>(0x007F892A);
const auto kXmlAttribute = reinterpret_cast<XmlAttributeFn>(0x00598F37);
const auto kXmlText = reinterpret_cast<XmlTextFn>(0x00402733);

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

const char* Database() {
  const char* game = Game();
  return game == nullptr ? nullptr : Field<const char*>(game, 0x140);
}

std::int32_t Now(const char* world) { return world == nullptr ? 0 : Field<std::int32_t>(world, 0x108); }

const wchar_t* ActionName(std::int32_t index) {
  const char* db = Database();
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

std::int32_t LaunchPointAttachType() {
  const std::int32_t* ptr = *reinterpret_cast<const std::int32_t* const*>(kLaunchPointTypeAddr);
  return ptr != nullptr ? *ptr : -1;
}

// ----- Tag and tech data ----------------------------------------------------------------------------------------

struct ActionKey {
  std::int32_t proto;
  std::int32_t name;
  auto operator<=>(const ActionKey&) const = default;
};

struct TagEntry {
  std::int32_t enabled = -1;  // -1 absent, 0 off, 1 on
  float minArcDeg = kDefaultMinArcDeg;
};

struct TechEntry {
  ActionKey key;
  float value = 0.0f;
  bool set = false;
};

std::map<ActionKey, TagEntry> g_tags;
std::unordered_map<const char*, TechEntry> g_techs;

struct ActiveBuilding {
  std::int32_t unitId = -1;
  char* unitAction = nullptr;  // the attack unit action of its last shot
  std::int32_t actionNameIdx = -1;
  std::int32_t protoId = -1;
  std::int32_t numPoints = 0;
  std::int32_t mainLp = -1;
  std::int32_t rofMs = 3000;
  std::int32_t lastStockShotMs = 0;
  std::int32_t lastAnyFireMs = 0;
  std::uint32_t savedArg3 = 0;
  std::uint32_t savedArg4 = 0;
  std::uint32_t savedArg5 = 0;
  std::int32_t nextFireMs[kMaxLaunchPoints] = {};
  std::int32_t lastFireMs[kMaxLaunchPoints] = {};
  bool hasFired[kMaxLaunchPoints] = {};
};

// Ordered by unitId for deterministic iteration across machines.
std::map<std::int32_t, ActiveBuilding> g_active;
IdList g_nearIds = {nullptr, 0, 0};
std::int32_t g_lastTickMs = -1;

bool g_log = false;
unsigned g_tagLines = 0;
unsigned g_techLines = 0;
unsigned g_shotLines = 0;
unsigned g_finderLines = 0;
unsigned g_skipLines = 0;
std::set<std::int32_t> g_loggedCones;
std::set<std::int32_t> g_loggedFewPoints;
int g_gateTag = 0;

void SyncGate() {
  bool any = false;
  for (const auto& [k, t] : g_tags) {
    if (t.enabled == 1) {
      any = true;
      break;
    }
  }
  if (!any) {
    for (const auto& [ptr, tech] : g_techs) {
      if (tech.set && tech.value > 0.5f) {
        any = true;
        break;
      }
    }
  }
  uhc::SetLaunchHookGate(&g_gateTag, any);
}

void ResetForDataLoad(char*) {
  g_tags.clear();
  g_techs.clear();
  g_active.clear();
  g_loggedCones.clear();
  g_loggedFewPoints.clear();
  g_lastTickMs = -1;
  g_tagLines = 0;
  g_techLines = 0;
  g_shotLines = 0;
  g_uhcMultiLpOverride = 0;
  SyncGate();
}

TagEntry TagOf(const ActionKey& key) {
  const auto it = g_tags.find(key);
  return it == g_tags.end() ? TagEntry{} : it->second;
}

bool IsEnabled(const char* unit, const char* tacticsAction, float* minArcOut) {
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  if (proto == nullptr || tacticsAction == nullptr) {
    return false;
  }
  const ActionKey key{Field<std::int32_t>(proto, 0x04), Field<std::int32_t>(tacticsAction, 0x04)};
  const TagEntry tag = TagOf(key);
  bool on = tag.enabled == 1;
  if (!g_techs.empty()) {
    const auto it = g_techs.find(tacticsAction);
    if (it != g_techs.end() && it->second.key == key && it->second.set) {
      on = it->second.value > 0.5f;
    }
  }
  if (minArcOut != nullptr) {
    *minArcOut = tag.minArcDeg;
  }
  return on;
}

bool IsBlank(const wchar_t* text) {
  if (text == nullptr) {
    return true;
  }
  while (*text != L'\0') {
    if (!std::iswspace(*text)) {
      return false;
    }
    ++text;
  }
  return true;
}

bool ParseMinArc(const char* node, float* outDeg) {
  if (node == nullptr) {
    return false;
  }
  for (const char* attr : {"minarc", "MinArc", "MINARC", "minArc"}) {
    const void* text = nullptr;
    if (kXmlAttribute(node, attr, &text) && text != nullptr) {
      const char* s = kXmlText(text);
      if (s == nullptr) {
        return false;
      }
      char* end = nullptr;
      const double v = std::strtod(s, &end);
      while (end != nullptr && (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n')) {
        ++end;
      }
      if (end == s || end == nullptr || *end != '\0' || !(v >= 1.0) || !(v <= 360.0)) {
        return false;
      }
      *outDeg = static_cast<float>(v);
      return true;
    }
  }
  return false;
}

void OnActionTag(const uhc::ActionTag& tag) {
  if (_wcsicmp(tag.name, L"MultiLaunchpoint") != 0) {
    return;
  }
  const ActionKey key{Field<std::int32_t>(tag.proto, 0x04), Field<std::int32_t>(tag.action, 0x04)};
  if (key.name < 0) {
    uhc::Log(L"multiLaunchpoint: %hs: <MultiLaunchpoint> before the action's <name>; ignored", ProtoName(tag.proto));
    return;
  }
  const wchar_t* text = tag.text == nullptr ? L"" : tag.text;
  std::int32_t enabled = -1;
  if (IsBlank(text) || _wcsicmp(text, L"1") == 0 || _wcsicmp(text, L"true") == 0) {
    enabled = 1;
  } else if (_wcsicmp(text, L"0") == 0 || _wcsicmp(text, L"false") == 0) {
    enabled = 0;
  } else {
    uhc::Log(L"multiLaunchpoint: %hs/%ls: <MultiLaunchpoint>%ls</MultiLaunchpoint> needs 1, 0 or empty; ignored",
             ProtoName(tag.proto), ActionName(key.name), text);
    return;
  }
  TagEntry& entry = g_tags[key];
  entry.enabled = enabled;
  float minArc = kDefaultMinArcDeg;
  if (ParseMinArc(tag.node, &minArc)) {
    entry.minArcDeg = minArc;
  }
  SyncGate();
  if (g_log && g_tagLines < kMaxTagLines) {
    ++g_tagLines;
    uhc::Log(L"multiLaunchpoint: %hs/%ls (%ls): enabled=%d minarc=%.1f", ProtoName(tag.proto), ActionName(key.name),
             tag.source == uhc::ActionSource::kTactics ? L"tactics" : L"protoy", entry.enabled,
             static_cast<double>(entry.minArcDeg));
  }
}

void OnTechSubtype(char* action, const char* baseAction, const char* proto, float amount, std::uint8_t relativity,
                   bool unapply) {
  const ActionKey key{Field<std::int32_t>(proto, 0x04), Field<std::int32_t>(action, 0x04)};
  auto inserted = g_techs.emplace(action, TechEntry{key, 0.0f, false});
  if (!(inserted.first->second.key == key)) {
    inserted.first->second = TechEntry{key, 0.0f, false};
  }
  TechEntry& tech = inserted.first->second;
  const TagEntry tag = TagOf(key);
  if (!tech.set) {
    tech.value = tag.enabled == 1 ? 1.0f : 0.0f;
  }
  const TagEntry baseTag =
      baseAction == nullptr ? TagEntry{} : TagOf(ActionKey{Field<std::int32_t>(proto, 0x04), Field<std::int32_t>(baseAction, 0x04)});
  const float before = tech.value;
  kEffectValue(relativity, &tech.value, baseTag.enabled == 1 ? 1.0f : 0.0f, amount, unapply);
  tech.set = true;
  SyncGate();
  if (g_log && g_techLines < kMaxTechLines) {
    ++g_techLines;
    uhc::Log(L"multiLaunchpoint: tech subtype MultiLaunchpoint on %hs/%ls (rel=%u amount=%g%ls): %g -> %g",
             ProtoName(proto), ActionName(key.name), relativity, static_cast<double>(amount),
             unapply ? L" unapply" : L"", static_cast<double>(before), static_cast<double>(tech.value));
  }
}

// ----- Cones and launch points ----------------------------------------------------------------------------------

float Wrap2Pi(float a) {
  while (a < 0.0f) {
    a += kTwoPi;
  }
  while (a >= kTwoPi) {
    a -= kTwoPi;
  }
  return a;
}

float WrapSignedPi(float a) {
  while (a > kPi) {
    a -= kTwoPi;
  }
  while (a <= -kPi) {
    a += kTwoPi;
  }
  return a;
}

struct LaunchCones {
  int count = 0;
  float center[3] = {};
  float pos[kMaxLaunchPoints][3] = {};
  bool full360[kMaxLaunchPoints] = {};
  float dir[kMaxLaunchPoints] = {};     // [0, 2*pi)
  float mid[kMaxLaunchPoints] = {};     // cone midpoint angle
  float half[kMaxLaunchPoints] = {};    // cone half-width (radians)
  int order[kMaxLaunchPoints] = {};     // indices sorted by angle (full360 points at end)
};

bool ReadCones(const char* unit, float minArcDeg, LaunchCones* out) {
  out->count = 0;
  const char* visual = Field<const char*>(unit, 0x60);
  const std::int32_t lpType = LaunchPointAttachType();
  if (visual == nullptr || lpType < 0) {
    return false;
  }
  const std::int32_t rawCount = kAttachCount(visual, lpType);
  if (rawCount < 2) {
    if (g_log) {
      const char* proto = Field<const char*>(unit, 0x5C);
      const std::int32_t pid = proto ? Field<std::int32_t>(proto, 0x04) : -1;
      if (pid >= 0 && g_loggedFewPoints.insert(pid).second) {
        uhc::Log(L"multiLaunchpoint: %hs has %d launch point(s) (< 2); stock behaviour", ProtoName(proto), rawCount);
      }
    }
    return false;
  }
  out->center[0] = Field<float>(unit, 0x14);
  out->center[1] = Field<float>(unit, 0x18);
  out->center[2] = Field<float>(unit, 0x1C);
  const int limit = rawCount > kMaxLaunchPoints ? kMaxLaunchPoints : rawCount;
  int directional[kMaxLaunchPoints];
  int dirCount = 0;
  int fullList[kMaxLaunchPoints];
  int fullCount = 0;
  for (int i = 0; i < limit; ++i) {
    float p[3] = {out->center[0], out->center[1], out->center[2]};
    if (!kAttachPos(unit, lpType, i, p, 1, 1)) {
      continue;
    }
    const int idx = out->count++;
    out->pos[idx][0] = p[0];
    out->pos[idx][1] = p[1];
    out->pos[idx][2] = p[2];
    const float dx = p[0] - out->center[0];
    const float dz = p[2] - out->center[2];
    if (dx * dx + dz * dz < kCenterEpsilonSq) {
      out->full360[idx] = true;
      out->dir[idx] = 0.0f;
      out->mid[idx] = 0.0f;
      out->half[idx] = kPi;
      fullList[fullCount++] = idx;
    } else {
      out->full360[idx] = false;
      out->dir[idx] = Wrap2Pi(std::atan2(dz, dx));
      directional[dirCount++] = idx;
    }
  }
  if (out->count < 2) {
    return false;
  }
  std::sort(directional, directional + dirCount, [&](int a, int b) {
    if (out->dir[a] != out->dir[b]) {
      return out->dir[a] < out->dir[b];
    }
    return a < b;
  });
  for (int i = 0; i < dirCount; ++i) {
    out->order[i] = directional[i];
  }
  for (int i = 0; i < fullCount; ++i) {
    out->order[dirCount + i] = fullList[i];
  }

  const float minArcRad = minArcDeg * kPi / 180.0f;
  if (dirCount == 1) {
    const int p = directional[0];
    out->full360[p] = true;
    out->mid[p] = out->dir[p];
    out->half[p] = kPi;
  } else if (dirCount >= 2) {
    for (int k = 0; k < dirCount; ++k) {
      const int p = directional[k];
      const int prev = directional[(k + dirCount - 1) % dirCount];
      const int next = directional[(k + 1) % dirCount];
      float gapLeft = Wrap2Pi(out->dir[p] - out->dir[prev]);
      if (gapLeft < 1e-4f) {
        gapLeft = kTwoPi / static_cast<float>(dirCount);
      }
      float gapRight = Wrap2Pi(out->dir[next] - out->dir[p]);
      if (gapRight < 1e-4f) {
        gapRight = kTwoPi / static_cast<float>(dirCount);
      }
      // Halfway to each neighbour, and at least minarc/2 on each side of the point's own direction: the union of the
      // two, so a widened cone never leaves a gap where its neighbour's half reached.
      const float left = std::max(0.5f * gapLeft, 0.5f * minArcRad);
      const float right = std::max(0.5f * gapRight, 0.5f * minArcRad);
      out->mid[p] = Wrap2Pi(out->dir[p] + 0.5f * (right - left));
      out->half[p] = std::min(kPi, 0.5f * (left + right));
    }
  }

  if (g_log) {
    const char* proto = Field<const char*>(unit, 0x5C);
    const std::int32_t pid = proto ? Field<std::int32_t>(proto, 0x04) : -1;
    if (pid >= 0 && g_loggedCones.insert(pid).second) {
      uhc::Log(L"multiLaunchpoint: %hs (unit %d) has %d launch points (minarc=%.0f deg):", ProtoName(proto),
               Field<std::int32_t>(unit, 0x10), out->count, static_cast<double>(minArcDeg));
      for (int i = 0; i < out->count; ++i) {
        if (out->full360[i]) {
          uhc::Log(L"  lp %d: full 360 deg (within 0.5 m of centre)", i);
        } else {
          const float dirDeg = out->dir[i] * 180.0f / kPi;
          const float loDeg = Wrap2Pi(out->mid[i] - out->half[i]) * 180.0f / kPi;
          const float hiDeg = Wrap2Pi(out->mid[i] + out->half[i]) * 180.0f / kPi;
          const float widthDeg = out->half[i] * 360.0f / kPi;
          uhc::Log(L"  lp %d: dir=%.1f deg cone=[%.1f..%.1f] width=%.1f deg pos=(%.2f,%.2f,%.2f)", i,
                   static_cast<double>(dirDeg), static_cast<double>(loDeg), static_cast<double>(hiDeg),
                   static_cast<double>(widthDeg), static_cast<double>(out->pos[i][0]),
                   static_cast<double>(out->pos[i][1]), static_cast<double>(out->pos[i][2]));
        }
      }
    }
  }
  return true;
}

bool InCone(const LaunchCones& cones, int lp, float targetAngle) {
  if (cones.full360[lp]) {
    return true;
  }
  const float diff = std::fabs(WrapSignedPi(targetAngle - cones.mid[lp]));
  return diff <= cones.half[lp] + 1e-4f;
}

int ChooseMainLaunchPoint(const LaunchCones& cones, const float* targetPos) {
  const float ta = Wrap2Pi(std::atan2(targetPos[2] - cones.center[2], targetPos[0] - cones.center[0]));
  int best = -1;
  float bestDiff = 100.0f;
  for (int i = 0; i < cones.count; ++i) {
    if (!InCone(cones, i, ta)) {
      continue;
    }
    const float diff = cones.full360[i] ? kPi : std::fabs(WrapSignedPi(ta - cones.dir[i]));
    if (best < 0 || diff < bestDiff) {
      best = i;
      bestDiff = diff;
    }
  }
  return best >= 0 ? best : 0;
}

// ----- Attack action & ROF helpers ------------------------------------------------------------------------------

// The attack unit action of the building's last shot, while it is still the unit's current action ([mgr+24h]): an attack
// stays current while it fires and reloads. Compared by address, not by vtable, since another DLL may give the attack
// actions a vtable of its own.
char* CurrentAttack(const char* unit, const char* lastAction, std::int32_t actionNameIdx) {
  const char* manager = Field<const char*>(unit, 0x58);
  char* current = manager == nullptr ? nullptr : Field<char*>(manager, 0x24);
  if (current == nullptr || current != lastAction) {
    return nullptr;
  }
  const char* ta = Field<const char*>(current, 0x04);
  return ta != nullptr && Field<std::int32_t>(ta, 0x04) == actionNameIdx ? current : nullptr;
}

// The wait the stock attack takes after a shot (0x48F8B5 → 0x48FA69): the tactics action's ROF [+34h] through the shared
// ROF filters (containedUnitsROF; numberOfShots' burst interval is left out by asking as kNoShotA), times the unit's
// ROF modifier [[[unit+0B4h]+0C8h]+34h] (1.0 without a record), as 0x48FA69 does.
std::int32_t EffectiveRofMs(const char* unitAction, const char* tacticsAction) {
  std::int32_t rof = Field<std::int32_t>(tacticsAction, 0x34);
  if (rof <= 0) {
    rof = 1000;
  }
  rof = uhc::FilterRof(unitAction, rof, uhc::RofRead::kNoShotA);
  const char* unit = Field<const char*>(unitAction, 0x10);
  const char* record = unit == nullptr ? nullptr : Field<const char*>(unit, 0xB4);
  const char* modifiers = record == nullptr ? nullptr : Field<const char*>(record, 0xC8);
  if (modifiers != nullptr) {
    const float factor = Field<float>(modifiers, 0x34);
    if (factor > 0.0f) {
      rof = static_cast<std::int32_t>(static_cast<float>(rof) * factor);
    }
  }
  return rof < 100 ? 100 : rof;
}

// ----- Shared launch observers (0x48F88D) -----------------------------------------------------------------------

void __stdcall OnPreLaunch(char* unitAction, char* unit, char* target, std::uint32_t arg3, std::uint32_t arg4,
                           std::uint32_t arg5) {
  g_uhcMultiLpOverride = 0;
  if (unitAction == nullptr || unit == nullptr || arg5 != 0) {
    return;
  }
  const char* tacticsAction = Field<const char*>(unitAction, 0x04);
  float minArcDeg = kDefaultMinArcDeg;
  if (!IsEnabled(unit, tacticsAction, &minArcDeg)) {
    // With "log": the shots of a tagged action while a card has it off, as the stock fires them (the control).
    if (g_log && g_shotLines < kMaxShotLines && tacticsAction != nullptr) {
      const char* proto = Field<const char*>(unit, 0x5C);
      const ActionKey key{proto != nullptr ? Field<std::int32_t>(proto, 0x04) : -1, Field<std::int32_t>(tacticsAction, 0x04)};
      if (g_tags.count(key) != 0 || g_techs.count(tacticsAction) != 0) {
        ++g_shotLines;
        uhc::Log(L"multiLaunchpoint: %d ms unit %d (%hs/%ls) OFF (stock shot) -> target %d", Now(World()),
                 Field<std::int32_t>(unit, 0x10), ProtoName(proto), ActionName(key.name),
                 target != nullptr ? Field<std::int32_t>(target, 0x10) : -1);
      }
    }
    return;
  }
  LaunchCones cones;
  if (!ReadCones(unit, minArcDeg, &cones)) {
    return;
  }
  const float* targetPos = target != nullptr ? reinterpret_cast<const float*>(target + 0x14)
                                             : reinterpret_cast<const float*>(unitAction + 0x18);
  const int mainLp = ChooseMainLaunchPoint(cones, targetPos);
  g_uhcMultiLpStart[0] = cones.pos[mainLp][0];
  g_uhcMultiLpStart[1] = cones.pos[mainLp][1];
  g_uhcMultiLpStart[2] = cones.pos[mainLp][2];
  g_uhcMultiLpOverride = 1;

  const char* world = World();
  const std::int32_t now = Now(world);
  const std::int32_t unitId = Field<std::int32_t>(unit, 0x10);
  const std::int32_t actionNameIdx = Field<std::int32_t>(tacticsAction, 0x04);
  const char* proto = Field<const char*>(unit, 0x5C);
  const std::int32_t protoId = proto != nullptr ? Field<std::int32_t>(proto, 0x04) : -1;
  const std::int32_t rofMs = EffectiveRofMs(unitAction, tacticsAction);

  ActiveBuilding& b = g_active[unitId];
  const bool fresh = (b.unitId != unitId || b.actionNameIdx != actionNameIdx || b.numPoints != cones.count ||
                      (now - b.lastStockShotMs) > rofMs * 2 + 1000 || now < b.lastStockShotMs);
  b.unitId = unitId;
  b.unitAction = unitAction;
  b.actionNameIdx = actionNameIdx;
  b.protoId = protoId;
  b.numPoints = cones.count;
  b.mainLp = mainLp;
  b.rofMs = rofMs;
  b.lastStockShotMs = now;
  b.savedArg3 = arg3;
  b.savedArg4 = arg4;
  b.savedArg5 = arg5;

  if (fresh) {
    int mainOrderIdx = 0;
    for (int k = 0; k < cones.count; ++k) {
      if (cones.order[k] == mainLp) {
        mainOrderIdx = k;
        break;
      }
    }
    for (int k = 0; k < cones.count; ++k) {
      const int lp = cones.order[(mainOrderIdx + k) % cones.count];
      if (k == 0) {
        b.lastFireMs[lp] = now;
        b.hasFired[lp] = true;
        b.nextFireMs[lp] = now + rofMs;
      } else {
        b.hasFired[lp] = false;
        b.lastFireMs[lp] = now - rofMs;
        b.nextFireMs[lp] = now + (k * rofMs) / cones.count;
      }
    }
    b.lastAnyFireMs = now;
  } else {
    b.lastFireMs[mainLp] = now;
    b.hasFired[mainLp] = true;
    b.nextFireMs[mainLp] = now + rofMs;
    b.lastAnyFireMs = now;
  }

  if (g_log && g_shotLines < kMaxShotLines) {
    ++g_shotLines;
    const float taDeg = Wrap2Pi(std::atan2(targetPos[2] - cones.center[2], targetPos[0] - cones.center[0])) * 180.0f / kPi;
    uhc::Log(L"multiLaunchpoint: %d ms unit %d (%hs/%ls) MAIN lp %d -> target %d (%hs) angle=%.1f rof=%d",
             now, unitId, ProtoName(proto), ActionName(actionNameIdx), mainLp,
             target != nullptr ? Field<std::int32_t>(target, 0x10) : -1,
             target != nullptr ? ProtoName(Field<const char*>(target, 0x5C)) : "ground",
             static_cast<double>(taDeg), rofMs);
  }
}

void __stdcall OnPostLaunch(char*, char*, char*, std::uint32_t, std::uint32_t, std::uint32_t) {
  g_uhcMultiLpOverride = 0;
}

// ----- Staggered firing & target priority tick ------------------------------------------------------------------

struct TargetCandidate {
  char* unit = nullptr;
  float score = 0.0f;
  float angleDeg = 0.0f;
  int ranked = 0;  // with "log": the cone's valid entries listed in g_rankText, best first
};

std::wstring g_rankText;

// The stock target finder's result (FUN_00499CE4: 38h-byte entries, +0 the unit ID, +4 the attack choice 0x489ECC
// gave, +30h the score; sorted best first by FUN_004A873B): the first entry that this same action attacks (the
// choice equals [tacticsAction+0], as the attack update tests at 0x48A585) and that is alive, in `lp`'s cone, in
// range and seen by the player.
TargetCandidate PickBestInCone(const char* world, const char* building, const char* tacticsAction, float maxRange,
                               std::int32_t playerId, const LaunchCones& cones, int lp, const char* finder) {
  TargetCandidate best;
  const std::int32_t count = Field<std::int32_t>(finder, 0x04);
  const char* entries = Field<const char*>(finder, 0x00);
  if (entries == nullptr || count <= 0) {
    return best;
  }
  const std::int32_t actionIndex = Field<std::int32_t>(tacticsAction, 0x00);
  const auto inRange = Virtual<InRangeFn>(building, 0xCC);
  const std::int32_t selfId = Field<std::int32_t>(building, 0x10);

  for (std::int32_t i = 0; i < count; ++i) {
    const char* entry = entries + i * 0x38;
    const std::int32_t candId = Field<std::int32_t>(entry, 0x00);
    const std::int32_t actionIdx = Field<std::int32_t>(entry, 0x04);
    if (candId == selfId || actionIdx < 0 || actionIdx != actionIndex) {
      continue;
    }
    char* cand = UnitById(world, candId);
    if (cand == nullptr || !Alive(cand) || Inside(cand)) {
      continue;
    }
    const float* cpos = reinterpret_cast<const float*>(cand + 0x14);
    const float ta = Wrap2Pi(std::atan2(cpos[2] - cones.center[2], cpos[0] - cones.center[0]));
    if (!InCone(cones, lp, ta)) {
      continue;
    }
    if (!inRange(building, cand, maxRange)) {
      continue;
    }
    if (!kIsSeeable(cand, playerId)) {
      continue;
    }
    if (best.unit == nullptr) {
      best.unit = cand;
      best.score = Field<float>(entry, 0x30);
      best.angleDeg = ta * 180.0f / kPi;
      if (!g_log || g_shotLines >= kMaxShotLines) {
        return best;
      }
      g_rankText.clear();
    }
    // With "log": the next valid entries of the cone too, to show the pick was the finder's best one there.
    wchar_t line[96];
    swprintf_s(line, L" %d %hs %.1f;", candId, ProtoName(Field<const char*>(cand, 0x5C)),
               static_cast<double>(Field<float>(entry, 0x30)));
    g_rankText += line;
    if (++best.ranked >= 4) {
      break;
    }
  }
  return best;
}

void OnWorldTick(char* world, std::int32_t) {
  // Only the game's own world [game+13Ch]: another world object can be updated too (its clock is not the game's).
  if (g_active.empty() || world == nullptr) {
    return;
  }
  if (world != World()) {
    if (g_log && g_skipLines < 6) {
      ++g_skipLines;
      uhc::Log(L"multiLaunchpoint: a world update of another world (%p, the game's is %p) skipped", world, World());
    }
    return;
  }
  const std::int32_t now = Now(world);
  if (g_lastTickMs >= 0 && now < g_lastTickMs) {
    g_active.clear();
    g_lastTickMs = now;
    return;
  }
  g_lastTickMs = now;

  char* finder = Field<char*>(world, 0x184);
  if (finder == nullptr) {
    return;
  }

  for (auto it = g_active.begin(); it != g_active.end();) {
    ActiveBuilding& b = it->second;
    char* unit = UnitById(world, b.unitId);
    if (unit == nullptr || !Alive(unit)) {
      it = g_active.erase(it);
      continue;
    }
    if (now - b.lastStockShotMs > b.rofMs + 1500) {
      it = g_active.erase(it);
      continue;
    }
    char* ua = CurrentAttack(unit, b.unitAction, b.actionNameIdx);
    if (ua == nullptr && g_log && g_skipLines < 12) {
      ++g_skipLines;
      const char* manager = Field<const char*>(unit, 0x58);
      const char* current = manager == nullptr ? nullptr : Field<const char*>(manager, 0x24);
      uhc::Log(L"multiLaunchpoint: %d ms unit %d: its current action (%p, vtable %08X) is not the attack; waiting", now,
               b.unitId, current, current == nullptr ? 0u : Field<std::uint32_t>(current, 0));
    }
    if (ua == nullptr) {
      ++it;
      continue;
    }
    const char* tacticsAction = Field<const char*>(ua, 0x04);
    float minArcDeg = kDefaultMinArcDeg;
    if (!IsEnabled(unit, tacticsAction, &minArcDeg)) {
      it = g_active.erase(it);
      continue;
    }
    const std::int32_t rofMs = EffectiveRofMs(ua, tacticsAction);
    b.rofMs = rofMs;
    const std::int32_t minGap = std::max(50, rofMs / (2 * std::max(2, b.numPoints)));

    // Find due launch points (excluding mainLp, which is driven by the stock attack).
    int dueLps[kMaxLaunchPoints];
    int dueCount = 0;
    for (int lp = 0; lp < b.numPoints; ++lp) {
      if (lp == b.mainLp) {
        continue;
      }
      if (now >= b.nextFireMs[lp] && (!b.hasFired[lp] || (now - b.lastFireMs[lp]) >= rofMs)) {
        dueLps[dueCount++] = lp;
      }
    }
    if (dueCount == 0 || (now - b.lastAnyFireMs) < minGap) {
      ++it;
      continue;
    }

    // Order due launch points by earliest scheduled time (tie-break by lp index).
    std::sort(dueLps, dueLps + dueCount, [&](int a, int c) {
      if (b.nextFireMs[a] != b.nextFireMs[c]) {
        return b.nextFireMs[a] < b.nextFireMs[c];
      }
      return a < c;
    });

    LaunchCones cones;
    if (!ReadCones(unit, minArcDeg, &cones)) {
      it = g_active.erase(it);
      continue;
    }
    if (cones.count != b.numPoints) {
      b.numPoints = cones.count;
    }

    const char* player = Field<const char*>(unit, 0x44);
    const char* proto = Field<const char*>(unit, 0x5C);
    if (player == nullptr || proto == nullptr) {
      ++it;
      continue;
    }
    const std::int32_t playerId = Field<std::int32_t>(player, 0x00);
    float maxRange = Field<float>(ua, 0x24);
    if (!(maxRange > 0.0f)) {
      maxRange = 26.0f;
    }
    const float obsX = Field<float>(proto, 0x88);
    const float obsZ = Field<float>(proto, 0x8C);
    const float obsR = obsX > obsZ ? obsX : obsZ;
    const float queryRadius = maxRange + obsR + kSearchSlack;

    g_nearIds.count = 0;
    kUnitsNear(world, cones.center, queryRadius, 1, &g_nearIds);

    // The stock target finder [world+184h], set up as the auto-attack does (0x492531..0x4A1523): its reset FUN_00492716
    // (default weights: distance 95, hit points 5), the reach test on (+8Ch), all players unless the unit's player is
    // above 0 (+8Eh), the leash test on (+93h). One run per building; each due point takes the best entry in its cone.
    kFinderReset(finder);
    FieldMut<std::uint8_t>(finder, 0x8C) = 1;
    FieldMut<std::uint8_t>(finder, 0x8E) = playerId > 0 ? 0 : 1;
    FieldMut<std::uint8_t>(finder, 0x93) = 1;

    kFinderRun(finder, &g_nearIds, unit);
    if (g_log && g_finderLines < 12) {
      ++g_finderLines;
      uhc::Log(L"multiLaunchpoint: %d ms unit %d: %d units near, the finder kept %d", now, b.unitId, g_nearIds.count,
               Field<std::int32_t>(finder, 0x04));
    }

    const std::int32_t emptyRetry = std::min(300, std::max(100, rofMs / (2 * cones.count)));
    for (int d = 0; d < dueCount; ++d) {
      const int lp = dueLps[d];
      if (lp >= cones.count) {
        continue;
      }
      const TargetCandidate picked =
          PickBestInCone(world, unit, tacticsAction, maxRange, playerId, cones, lp, finder);
      if (picked.unit != nullptr) {
        // Clear finder count before launching in case launch internals touch it.
        FieldMut<std::int32_t>(finder, 0x04) = 0;
        g_uhcMultiLpStart[0] = cones.pos[lp][0];
        g_uhcMultiLpStart[1] = cones.pos[lp][1];
        g_uhcMultiLpStart[2] = cones.pos[lp][2];
        g_uhcMultiLpOverride = 1;
        const std::int32_t projCount = uhc::LaunchProjectilesFor(ua);
        for (std::int32_t p = 0; p < projCount; ++p) {
          uhc::CallStockLaunch(ua, unit, picked.unit, b.savedArg3, b.savedArg4, b.savedArg5);
        }
        g_uhcMultiLpOverride = 0;

        b.lastFireMs[lp] = now;
        b.hasFired[lp] = true;
        b.nextFireMs[lp] = now + rofMs;
        b.lastAnyFireMs = now;

        if (g_log && g_shotLines < kMaxShotLines) {
          ++g_shotLines;
          uhc::Log(L"multiLaunchpoint: %d ms unit %d (%hs/%ls) STAG lp %d -> target %d (%hs) angle=%.1f score=%.1f rof=%d",
                   now, b.unitId, ProtoName(proto), ActionName(b.actionNameIdx), lp,
                   Field<std::int32_t>(picked.unit, 0x10), ProtoName(Field<const char*>(picked.unit, 0x5C)),
                   static_cast<double>(picked.angleDeg), static_cast<double>(picked.score), rofMs);
          if (picked.ranked > 1) {
            uhc::Log(L"multiLaunchpoint:   lp %d cone, finder order (id proto score):%ls", lp, g_rankText.c_str());
          }
        }
        break;  // Fire at most one staggered launch point per building per tick.
      } else {
        b.nextFireMs[lp] = now + emptyRetry;
      }
    }
    FieldMut<std::int32_t>(finder, 0x04) = 0;
    ++it;
  }
}

// ----- The unit panel row ---------------------------------------------------------------------------------------
//
// An attack row of a unit whose action has the switch on and whose model has N >= 2 launch points gets "<icon> xN"
// after its range, before the multipliers, and its help text a line "N launch points": the stat panel fill (0x4D7E12,
// icons "(16)") and the minimized block (0x699A29, icons "(10)"), as the game writes those rows. The row's BStrings on
// the stack at each site, found in game (2026-11-30, a fort selected in both interfaces): the value at +14h and the
// help text at +54h with the unit at +38h (stat panel); the value at +28h and the help text at +48h (minimized
// block, whose unit is [esp+54h], engine-symbols.md, "Minimized interface").

struct BString {
  wchar_t* text;
};
using BStringFormatFn = void(__cdecl*)(BString* out, const wchar_t* format, ...);
const auto kBStringFormat = reinterpret_cast<BStringFormatFn>(0x00444EFB);
constexpr const wchar_t* kRowIcon = L"ui\\uhc\\stat_icon_launchpoints";
unsigned g_rowLines = 0;
constexpr int kFillValue = 0x14;
constexpr int kFillTip = 0x54;
constexpr int kFillUnit = 0x38;
constexpr int kMinValue = 0x28;
constexpr int kMinTip = 0x48;

int LaunchPointCount(const char* unit) {
  const char* visual = unit == nullptr ? nullptr : Field<const char*>(unit, 0x60);
  const std::int32_t lpType = LaunchPointAttachType();
  if (visual == nullptr || lpType < 0) {
    return 0;
  }
  const std::int32_t count = kAttachCount(visual, lpType);
  return count > 0 ? count : 0;
}

void AppendRow(const char* unit, const char* action, BString* value, BString* tip, int iconSize, const wchar_t* where) {
  if (unit == nullptr || action == nullptr || value == nullptr || !IsEnabled(unit, action, nullptr)) {
    return;
  }
  const int count = LaunchPointCount(unit);
  if (count < 2) {
    return;
  }
  const std::wstring before = value->text != nullptr ? value->text : L"";
  kBStringFormat(value, L"%s <icon=\"(%d)(%s)\"> x%d", before.c_str(), iconSize, kRowIcon, count);
  if (tip != nullptr && tip->text != nullptr) {
    const std::wstring tipBefore = tip->text;
    kBStringFormat(tip, L"%s<ttf><ttb>%d launch points, each firing on its own <icon=\"(%d)(%s)\">", tipBefore.c_str(),
                   count, iconSize, kRowIcon);
  }
  if (g_log && g_rowLines < 6) {
    ++g_rowLines;
    uhc::Log(L"multiLaunchpoint: %ls row of unit %d (%hs/%ls): \"%ls\" -> \"%ls\"", where, Field<std::int32_t>(unit, 0x10),
             ProtoName(Field<const char*>(unit, 0x5C)), ActionName(Field<std::int32_t>(action, 0x04)), before.c_str(),
             value->text != nullptr ? value->text : L"");
  }
}

// The unit a stack slot holds, checked against the world (read under SEH: a slot that holds something else only
// skips the row).
const char* UnitAt(const char* slot) {
  __try {
    const char* unit = *reinterpret_cast<const char* const*>(slot);
    if (unit == nullptr || reinterpret_cast<std::uintptr_t>(unit) < 0x10000) {
      return nullptr;
    }
    return UnitById(World(), Field<std::int32_t>(unit, 0x10)) == unit ? unit : nullptr;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return nullptr;
  }
}

}  // namespace

extern "C" void __stdcall UhcMlpRowFill(const char*, const char* action, const char* stack) {
  char* s = const_cast<char*>(stack);
  AppendRow(UnitAt(stack + kFillUnit), action, reinterpret_cast<BString*>(s + kFillValue),
            reinterpret_cast<BString*>(s + kFillTip), 16, L"stat panel");
}

extern "C" void __stdcall UhcMlpRowMin(const char* unit, const char* action, const char* stack) {
  char* s = const_cast<char*>(stack);
  AppendRow(UnitAt(reinterpret_cast<const char*>(&unit)), action, reinterpret_cast<BString*>(s + kMinValue),
            reinterpret_cast<BString*>(s + kMinTip), 10, L"minimized panel");
}

namespace uhc {

Outcome ApplyMultiLaunchpoint(const Config& config) {
  const Config::Args* args = config.First("multiLaunchpoint");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else {
      Log(L"multiLaunchpoint: unexpected argument %hs (expected: [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll("multiLaunchpoint",
                 {&sites::kMultiLpStartChoice, &sites::kMultiLpAttachCount, &sites::kBoneLocalPosition,
                  &sites::kMultiLpFinderReset, &sites::kMultiLpFinderRun, &sites::kAttackUnitsNear,
                  &sites::kAttackUnitSeeable}) ||
      !OnDatabaseLoad(&ResetForDataLoad) || !AddActionTagHandler(&OnActionTag) ||
      !AddTechActionSubtype("MultiLaunchpoint", &OnTechSubtype) || !AddPreLaunchObserver(&OnPreLaunch, "multiLaunchpoint") ||
      !AddPostLaunchObserver(&OnPostLaunch, "multiLaunchpoint") || !AddWorldTick(&OnWorldTick)) {
    return Outcome::kFailed;
  }
  // xor esi,esi / test eax,eax / mov [esp+40h],eax (8 B) at 0x4995C7, right before jg 0x4AB4F8 (0x4995CF).
  if (!WriteJmp(sites::kMultiLpStartChoice.va, reinterpret_cast<const void*>(&UhcMultiLpStartHook), 8)) {
    return Outcome::kFailed;
  }
  // The panel row: xor ebx,ebx / cmp [edi+2Ch],ebx (5 B) at 0x4D7E12 and cmp [ebx+2Ch],0 / mov [esp+18h],0 (12 B) at
  // 0x699A29, each before its row's multipliers.
  if (VerifyAll("multiLaunchpoint panel row", {&sites::kMultiLpRowFill, &sites::kMultiLpRowMin, &sites::kBStringFormat})) {
    if (!WriteJmp(sites::kMultiLpRowFill.va, reinterpret_cast<const void*>(&UhcMlpRowFillHook), 5) ||
        !WriteJmp(sites::kMultiLpRowMin.va, reinterpret_cast<const void*>(&UhcMlpRowMinHook), 12)) {
      return Outcome::kFailed;
    }
    g_uhcMultiLpRows = 1;
  } else {
    Log(L"multiLaunchpoint: the panel rows' sites are not stock (another DLL); the attack rows show no launch points");
  }
  Log(L"multiLaunchpoint: actions with <MultiLaunchpoint>1 (or Data subtype MultiLaunchpoint) fire each launch point "
      L"staggered at full ROF in its own cone using stock target priorities%ls (every player needs the same line)",
      g_log ? L"; tags, cones and shots logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
