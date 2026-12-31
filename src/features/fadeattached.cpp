// fadeAttached: a model hung on a unit fades in or out by itself during one of the unit's clips.
//
// Stock: the game fades a whole unit (state bit 6 of [unit+4], the share seen at [[unit+0B4h]+8Ch]): it draws it in mode 9
// with a colour that carries the share. A model a clip hangs on a bone (<attach> in the unit's animation file) is there or
// not from one frame to the next: a horse that leaves a cannon is cut out in the middle of a stride.
//
// fadeAttached <proto> <animation> <bone> <from> <to> <starts> <ends>: while the unit shows that clip, what hangs on that bone
// is drawn that much, from 0 (not at all) to 1, going from the one to the other between those two seconds of the clip.
// The models are drawn one after another (the loop at 0x40E34F), so the call that draws one is where its mode changes, and
// goes back. Its shadow has no half ways: it is there while half of the model is seen. Display only.
// Hook: hooks/fadeattached_hooks.asm.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../worldref.h"
#include "../worldtick.h"

extern "C" {
void UhcFadeAttachedHook();
std::int32_t g_uhcFades = 0;  // the units of the list that are drawn: with none the hook does nothing
}

namespace {

constexpr std::uintptr_t kBones = 0x00D6F478;  // the table of the names of the bones

struct Fade {
  std::string proto;
  std::wstring clip;
  std::string bone;
  float from, to, starts, ends;
  int animation = -1, at = -1;  // their numbers, in this game
};

struct Drawn {
  const char* visual;
  std::size_t fade;  // the first of its proto's lines
};

using ResolveFn = std::int32_t(__thiscall*)(const void* unit, void* const* name);
using BoneIdFn = std::int32_t(__thiscall*)(void* table, const char* name);
using StringFromFn = void*(__thiscall*)(void* str, const wchar_t* text);
using StringFreeFn = void(__thiscall*)(void* str);
const auto kResolve = reinterpret_cast<ResolveFn>(uhc::sites::kMoveStartResolveAnim.va);
const auto kBoneId = reinterpret_cast<BoneIdFn>(uhc::sites::kBoneNameLookup.va);
const auto kStringFrom = reinterpret_cast<StringFromFn>(uhc::sites::kBStringFromWide.va);
const auto kStringFree = reinterpret_cast<StringFreeFn>(uhc::sites::kBStringFree.va);

std::vector<Fade> g_fades;   // those of one proto one after another
std::vector<Drawn> g_drawn;  // by their visual
std::vector<int> g_units;    // their ids

template <class T>
T Field(const void* object, std::size_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(object) + offset);
}

std::size_t FadeOf(const char* unit) {
  const auto* proto = unit ? Field<const char*>(unit, 0x5C) : nullptr;
  const auto* name = proto ? Field<const char*>(proto, 0x10) : nullptr;
  for (std::size_t i = 0; name && i < g_fades.size(); ++i) {
    if (_stricmp(g_fades[i].proto.c_str(), name) == 0) return i;
  }
  return g_fades.size();
}

void Tick(char* world, std::int32_t) {
  static uhc::WorldRef previous;
  static int scan = -1;
  const int now = Field<int>(world, 0x108);
  if (previous != world || now < scan) {
    g_units.clear();
    for (Fade& f : g_fades) f.animation = f.at = -1;
    previous = world;
    scan = -1;
  }
  const auto* units = Field<char* const*>(world, 0x0C);
  const int count = std::min(Field<int>(world, 0x10), 0x40000);
  g_drawn.clear();
  if (units && (scan < 0 || now-scan >= 500)) {
    scan = now;
    g_units.clear();
    for (int i = 0; i < count; ++i) {
      if (units[i] && FadeOf(units[i]) < g_fades.size()) g_units.push_back(Field<int>(units[i], 0x10));
    }
  }
  for (const int id : g_units) {
    const int slot = id & 0x3FFFF;
    const char* unit = units && slot < count ? units[slot] : nullptr;
    const std::size_t first = unit && Field<int>(unit, 0x10) == id ? FadeOf(unit) : g_fades.size();
    const auto* visual = first < g_fades.size() ? Field<const char*>(unit, 0x60) : nullptr;
    if (!visual || !Field<const char*>(visual, 0)) continue;
    for (std::size_t i = first; i < g_fades.size() && g_fades[i].proto == g_fades[first].proto; ++i) {
      Fade& f = g_fades[i];
      if (f.animation < 0) {
        void* name = nullptr;
        kStringFrom(&name, f.clip.c_str());
        f.animation = kResolve(unit, &name);
        kStringFree(&name);
      }
      if (f.at < 0) f.at = kBoneId(reinterpret_cast<void*>(kBones), f.bone.c_str());
    }
    g_drawn.push_back({visual, first});
  }
  std::sort(g_drawn.begin(), g_drawn.end(), [](const Drawn& a, const Drawn& b) { return a.visual < b.visual; });
  g_uhcFades = static_cast<std::int32_t>(g_drawn.size());
}

}  // namespace

// How much is drawn of the model a visual has at that place of its list, of 255; 255 or more: as the game does.
extern "C" std::int32_t __stdcall UhcFadeAttachedShare(const char* visual, std::int32_t index) {
  const auto found = std::lower_bound(g_drawn.begin(), g_drawn.end(), visual, [](const Drawn& d, const char* v) { return d.visual < v; });
  if (found == g_drawn.end() || found->visual != visual) return 255;
  const int animation = Field<int>(Field<const char*>(visual, 0), 0x14);
  const auto* const* hung = Field<const char* const*>(Field<const char*>(visual, 0xA8), 0x10);
  const int bone = Field<int>(hung[index], 0x1C);
  for (std::size_t i = found->fade; i < g_fades.size() && g_fades[i].proto == g_fades[found->fade].proto; ++i) {
    const Fade& f = g_fades[i];
    if (f.animation < 0 || f.animation != animation || f.at < 0 || f.at != bone) continue;
    const float u = std::clamp((Field<float>(visual, 8)-f.starts)/(f.ends-f.starts), 0.f, 1.f);
    return static_cast<std::int32_t>((f.from + (f.to-f.from)*u*u*(3.f-2.f*u))*255.f + .5f);
  }
  return 255;
}

namespace uhc {

Outcome ApplyFadeAttached(const Config& config) {
  const auto* entries = config.All("fadeAttached");
  if (entries == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const auto& line : *entries) {
    float n[4] = {-1, -1, -1, -1};
    for (std::size_t i = 0; line.size() == 7 && i < 4; ++i) n[i] = std::strtof(line[3+i].c_str(), nullptr);
    if (!(n[0] >= 0 && n[0] <= 1) || !(n[1] >= 0 && n[1] <= 1) || !(n[2] >= 0 && n[3] > n[2] && n[3] <= 600) || line[0].empty()) {
      Log(L"fadeAttached: expected <proto> <animation> <bone> <from, 0 to 1> <to, 0 to 1> <starts> <ends, seconds of the clip>");
      return Outcome::kFailed;
    }
    g_fades.push_back({line[0], std::wstring(line[1].begin(), line[1].end()), line[2], n[0], n[1], n[2], n[3]});
  }
  std::stable_sort(g_fades.begin(), g_fades.end(), [](const Fade& a, const Fade& b) { return _stricmp(a.proto.c_str(), b.proto.c_str()) < 0; });
  for (std::size_t i = 1; i < g_fades.size(); ++i) {
    if (_stricmp(g_fades[i].proto.c_str(), g_fades[i-1].proto.c_str()) == 0) g_fades[i].proto = g_fades[i-1].proto;
  }
  if (!VerifyAll("fadeAttached", {&sites::kAttachedDraw, &sites::kAttachedDrawModel, &sites::kDrawColour, &sites::kMoveStartResolveAnim,
                                  &sites::kBoneNameLookup, &sites::kBStringFromWide, &sites::kBStringFree}) ||
      !AddWorldTick(&Tick) || !WriteJmp(sites::kAttachedDraw.va + 0xC, reinterpret_cast<const void*>(&UhcFadeAttachedHook), 5)) {
    return Outcome::kFailed;
  }
  for (const Fade& f : g_fades) {
    Log(L"fadeAttached: %hs, %ls: %hs from %.2f to %.2f between %.2f and %.2f s", f.proto.c_str(), f.clip.c_str(), f.bone.c_str(),
        double(f.from), double(f.to), double(f.starts), double(f.ends));
  }
  return Outcome::kApplied;
}

}  // namespace uhc
