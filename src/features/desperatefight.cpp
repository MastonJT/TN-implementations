// desperateFight [log]: a unit attacks faster when its hit points are low.
//
// <DesperateFight below="0.5">1.25</DesperateFight> in a proto, one tag per threshold (up to 8): while the unit has
// less than that share of its 100 % hit points, its attacks come that many times as often. With several, the lowest
// threshold it is under decides; the factors do not multiply. An empty <DesperateFight/> takes the two defaults, below
// 0.5 x 1.25 and below 0.3 x 1.5. active="0" on any of them: the proto starts without the ability, for a tech to turn
// it on. The Data tech subtype DesperateFight (1 on, 0 off) does that on the player's copy of the proto; on a proto
// with no tag it uses the defaults.
//
// The interval is the tactics ROF, through the shared reads of rofreads.h, so it covers ranged and melee attacks and
// the rate of their animation. The factor is worked out at each read from the unit's hit points: nothing is kept, and
// a saved game needs nothing. "100 %" is overhealHitpointBars' reference, which is the maximum for a unit it does not
// mark or with that key off.
#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cwchar>
#include <string>
#include <unordered_map>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../protoswitch.h"
#include "../prototags.h"
#include "../rofreads.h"
#include "../techsubtypes.h"
#include "../unittypes.h"

extern "C" float UhcOverhealReferenceOf(const char* unit);  // overheal_hooks.asm, cdecl

namespace {

constexpr std::size_t kMaxSteps = 8;
constexpr unsigned kMaxLogLines = 400;

using XmlAttributeFn = bool(__thiscall*)(const void* node, const char* name, const void** out);
const auto kXmlAttribute = reinterpret_cast<XmlAttributeFn>(0x00598F37);
using XmlTextFn = const char*(__thiscall*)(const void* text);
const auto kXmlText = reinterpret_cast<XmlTextFn>(0x00402733);

struct Step {
  float below;   // share of the 100 % hit points
  float factor;  // attacks this many times as often
};

struct Ability {
  std::vector<Step> steps;  // lowest threshold first
  bool active = true;
};

const std::vector<Step> kDefaultSteps = {{0.3f, 1.5f}, {0.5f, 1.25f}};

std::unordered_map<std::int32_t, Ability> g_tags;  // by proto ID; cleared at each data load
uhc::ProtoSwitch g_techs;
bool g_log = false;
unsigned g_logLines = 0;
std::unordered_map<std::int32_t, float> g_lastFactor;  // "log" only: by unit ID

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

const char* ProtoName(const char* proto) {
  const char* name = Field<const char*>(proto, 0x10);
  return name == nullptr ? "?" : name;
}

const char* Attribute(const char* node, const char* name) {
  const void* text = nullptr;
  return kXmlAttribute(node, name, &text) && text != nullptr ? kXmlText(text) : nullptr;
}

const std::vector<Step>& StepsOf(const Ability* tag) {
  return tag == nullptr || tag->steps.empty() ? kDefaultSteps : tag->steps;
}

void LogChange(const char* unit, const char* proto, float share, float factor, std::int32_t rof, std::int32_t interval) {
  auto [last, added] = g_lastFactor.try_emplace(Field<std::int32_t>(unit, 0x10), 1.0f);
  if (last->second == factor || g_logLines >= kMaxLogLines) {
    return;
  }
  last->second = factor;
  ++g_logLines;
  uhc::Log(L"desperateFight: unit %d (%hs) of player %d at %.0f %% of its hit points attacks x%g: every %d ms, not %d",
           Field<std::int32_t>(unit, 0x10), ProtoName(proto), Field<std::int32_t>(Field<const char*>(unit, 0x44), 0),
           static_cast<double>(share * 100.0f), static_cast<double>(factor), interval, rof);
}

// From the five ROF reads (rofreads.h): the interval in ms, divided by the factor of the unit's hit points.
std::int32_t __stdcall DesperateRof(const char* unitAction, std::int32_t rof, uhc::RofRead) {
  const char* unit = Field<const char*>(unitAction, 0x10);
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  if (proto == nullptr) {
    return rof;
  }
  const auto found = g_tags.find(Field<std::int32_t>(proto, 8));
  const Ability* tag = found == g_tags.end() ? nullptr : &found->second;
  if (!g_techs.On(proto, tag != nullptr && tag->active)) {
    return rof;
  }
  const float full = UhcOverhealReferenceOf(unit);
  if (!(full > 0.0f)) {
    return rof;
  }
  const float share = Field<float>(unit, 0x64) / full;
  float factor = 1.0f;
  for (const Step& step : StepsOf(tag)) {
    if (share < step.below) {
      factor = step.factor;
      break;
    }
  }
  const double scaled = static_cast<double>(rof) / static_cast<double>(factor);
  const std::int32_t interval = factor == 1.0f ? rof : scaled > 2.0e9 ? 2000000000 : scaled < 1.0 ? 1 : static_cast<std::int32_t>(scaled);
  if (g_log) {
    LogChange(unit, proto, share, factor, rof, interval);
  }
  return interval;
}

void SyncGate() { uhc::SetRofGate(&DesperateRof, !g_tags.empty() || !g_techs.Empty()); }

void Reset(char*) {
  g_tags.clear();
  g_techs.Clear();
  g_lastFactor.clear();
  g_logLines = 0;
  SyncGate();
}

bool ParseNumber(const std::wstring& text, double low, double high, float* out) {
  wchar_t* end = nullptr;
  const double value = std::wcstod(text.c_str(), &end);
  while (end != nullptr && *end == L' ') {
    ++end;
  }
  if (text.empty() || end == text.c_str() || *end != L'\0' || !(value > low) || value > high) {
    return false;
  }
  *out = static_cast<float>(value);
  return true;
}

bool __cdecl ReadTag(void*, const char* node, char* proto) {
  const wchar_t* text = Field<const wchar_t*>(node, 0x14);
  const std::wstring value = text == nullptr ? L"" : text;
  const char* below = Attribute(node, "below");
  const char* active = Attribute(node, "active");
  const std::int32_t id = Field<std::int32_t>(proto, 8);
  const auto found = g_tags.find(id);
  Ability ability = found == g_tags.end() ? Ability{} : found->second;
  if (active != nullptr && std::string(active) == "0") {
    ability.active = false;
  }
  if (below == nullptr && value.find_first_not_of(L" \t\r\n") == std::wstring::npos) {
    g_tags[id] = ability;
    SyncGate();
    if (g_log) {
      uhc::Log(L"desperateFight: proto %hs: the default thresholds%ls", ProtoName(proto),
               ability.active ? L"" : L", off until a tech turns it on");
    }
    return true;
  }
  Step step{};
  if (below == nullptr || !ParseNumber(std::wstring(below, below + std::char_traits<char>::length(below)), 0.0, 1.0, &step.below) ||
      !ParseNumber(value, 0.0, 100.0, &step.factor) || ability.steps.size() == kMaxSteps) {
    uhc::Log(L"desperateFight: proto %hs: expected <DesperateFight below=\"share\">factor</DesperateFight>, a share above 0 "
             L"and up to 1, a factor above 0 and up to 100, at most %u of them; this one is ignored",
             ProtoName(proto), static_cast<unsigned>(kMaxSteps));
    return true;
  }
  ability.steps.push_back(step);
  std::stable_sort(ability.steps.begin(), ability.steps.end(), [](const Step& a, const Step& b) { return a.below < b.below; });
  g_tags[id] = ability;
  SyncGate();
  if (g_log) {
    uhc::Log(L"desperateFight: proto %hs attacks x%g below %g %% of its hit points%ls", ProtoName(proto),
             static_cast<double>(step.factor), static_cast<double>(step.below * 100.0f),
             ability.active ? L"" : L", off until a tech turns it on");
  }
  return true;
}

void ChangeByTech(char* proto, const char* base, float amount, std::uint8_t relativity, bool unapply) {
  const auto tag = g_tags.find(Field<std::int32_t>(base, 8));
  const bool on = g_techs.Change(proto, tag != g_tags.end() && tag->second.active, amount, relativity, unapply);
  SyncGate();
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    uhc::Log(L"desperateFight: a tech turns it %ls for a player's %hs", on ? L"on" : L"off", ProtoName(proto));
  }
}

}  // namespace

namespace uhc {

Outcome ApplyDesperateFight(const Config& config) {
  const Config::Args* args = config.First("desperateFight");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") != 0) {
      Log(L"desperateFight: unexpected argument %hs (only \"log\"); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
    g_log = true;
  }
  if (!VerifyAll("desperateFight", {&sites::kXmlAttribute, &sites::kXmlText, &sites::kMaxHitpointsGetter,
                                    &sites::kEffectValueApply}) ||
      !OnDatabaseLoad(&Reset) || !AddProtoTagHandler("DesperateFight", &ReadTag) ||
      !AddTechSubtype("DesperateFight", &ChangeByTech) || !AddRofFilter(&DesperateRof, "desperateFight")) {
    return Outcome::kFailed;
  }
  Log(L"desperateFight: units with <DesperateFight> attack faster under its shares of their hit points (Data subtype "
      L"DesperateFight; multiplayer unverified)");
  return Outcome::kApplied;
}

}  // namespace uhc
