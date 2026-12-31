// desperateFight [log]: a unit attacks faster when its hit points are low.
//
// <DesperateFight below="0.5">1.25</DesperateFight> in a proto, one tag per threshold (up to 8): while the unit has
// less than that share of its 100 % hit points, its attacks come that many times as often. With several, the lowest
// threshold it is under decides; the factors do not multiply. An empty <DesperateFight/> takes the two defaults, below
// 0.5 x 1.25 and below 0.3 x 1.5. active="0" on any of them: the proto starts without the ability, for a tech to turn
// it on. The Data tech subtype DesperateFight (1 on, 0 off) does that on the player's copy of the proto; on a proto
// with no tag it uses the defaults. Two more subtypes change the numbers on that copy: DesperateFightFactor and
// DesperateFightBelow, of every threshold or, with step="0.5" on the effect, of the one the data puts at that share.
//
// The interval is the tactics ROF, through the shared reads of rofreads.h, so it covers ranged and melee attacks and
// the rate of their animation. The factor is worked out at each read from the unit's hit points: nothing is kept, and
// a saved game needs nothing. "100 %" is overhealHitpointBars' reference, which is the maximum for a unit it does not
// mark or with that key off. The unit panel (minUIStats) asks for the factor through unitinfo.h.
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
#include "../unitinfo.h"
#include "../unittypes.h"

extern "C" float UhcOverhealReferenceOf(const char* unit);  // overheal_hooks.asm, cdecl

namespace {

constexpr std::size_t kMaxSteps = 8;
constexpr unsigned kMaxLogLines = 400;
constexpr float kMinFactor = 0.01f;  // what a tech can bring a factor to
constexpr float kMaxFactor = 100.0f;
constexpr std::int32_t kAllSteps = -1;  // a tech effect's field +10h without step=, else the share x 10000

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
uhc::ProtoValues g_values;  // index: 2 x the step for its share, + 1 for its factor
bool g_applied = false;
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

// How many times as often the unit attacks now, and its share of its 100 % hit points (0 when not asked for).
float FactorOf(const char* unit, float* shareOut) {
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  if (proto == nullptr) {
    return 1.0f;
  }
  const auto found = g_tags.find(Field<std::int32_t>(proto, 8));
  const Ability* tag = found == g_tags.end() ? nullptr : &found->second;
  if (!g_techs.On(proto, tag != nullptr && tag->active)) {
    return 1.0f;
  }
  const float full = UhcOverhealReferenceOf(unit);
  if (!(full > 0.0f)) {
    return 1.0f;
  }
  const float share = Field<float>(unit, 0x64) / full;
  *shareOut = share;
  const std::vector<Step>& steps = StepsOf(tag);
  float factor = 1.0f;
  float lowest = 0.0f;  // techs can change the order of the thresholds
  for (std::size_t i = 0; i < steps.size(); ++i) {
    const std::int32_t index = static_cast<std::int32_t>(2 * i);
    const float below = g_values.Get(proto, index, steps[i].below);
    if (share < below && (lowest == 0.0f || below < lowest)) {
      lowest = below;
      factor = (std::clamp)(g_values.Get(proto, index + 1, steps[i].factor), kMinFactor, kMaxFactor);
    }
  }
  return factor;
}

// From the five ROF reads and the broadside's (rofreads.h): the interval in ms, divided by the factor
// of the unit's hit points.
std::int32_t __stdcall DesperateRof(const char* unitAction, std::int32_t rof, uhc::RofRead) {
  const char* unit = Field<const char*>(unitAction, 0x10);
  float share = -1.0f;
  const float factor = unit == nullptr ? 1.0f : FactorOf(unit, &share);
  if (share < 0.0f) {
    return rof;  // no ability
  }
  const double scaled = static_cast<double>(rof) / static_cast<double>(factor);
  const std::int32_t interval = factor == 1.0f ? rof : scaled > 2.0e9 ? 2000000000 : scaled < 1.0 ? 1 : static_cast<std::int32_t>(scaled);
  if (g_log) {
    LogChange(unit, Field<const char*>(unit, 0x5C), share, factor, rof, interval);
  }
  return interval;
}

void SyncGate() { uhc::SetRofGate(&DesperateRof, !g_tags.empty() || !g_techs.Empty()); }

void Reset(char*) {
  g_tags.clear();
  g_techs.Clear();
  g_values.Clear();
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

// The step="share" of a DesperateFightFactor or DesperateFightBelow effect, into the effect's field +10h.
bool ParseStep(void*, char* effect, const char* node) {
  const char* step = Attribute(node, "step");
  std::int32_t field = kAllSteps;
  if (step != nullptr) {
    float share = 0.0f;
    if (!ParseNumber(std::wstring(step, step + std::char_traits<char>::length(step)), 0.0, 1.0, &share)) {
      uhc::Log(L"desperateFight: a tech effect has step=\"%hs\", not a share above 0 and up to 1; effect dropped", step);
      return false;
    }
    field = static_cast<std::int32_t>(share * 10000.0f + 0.5f);
  }
  *reinterpret_cast<std::int32_t*>(effect + 0x10) = field;
  return true;
}

void ChangeValue(char* proto, const char* base, std::int32_t field, float amount, std::uint8_t relativity, bool unapply,
                 bool factor) {
  const auto tag = g_tags.find(Field<std::int32_t>(base, 8));
  const std::vector<Step>& steps = StepsOf(tag == g_tags.end() ? nullptr : &tag->second);
  bool found = false;
  for (std::size_t i = 0; i < steps.size(); ++i) {
    if (field != kAllSteps && static_cast<std::int32_t>(steps[i].below * 10000.0f + 0.5f) != field) {
      continue;
    }
    found = true;
    const float now = g_values.Change(proto, static_cast<std::int32_t>(2 * i + (factor ? 1 : 0)),
                                      factor ? steps[i].factor : steps[i].below, amount, relativity, unapply);
    if (g_log && g_logLines < kMaxLogLines) {
      ++g_logLines;
      uhc::Log(L"desperateFight: a tech changes the %ls of the step at %g %% of a player's %hs to %g",
               factor ? L"factor" : L"threshold", static_cast<double>(steps[i].below * 100.0f), ProtoName(proto),
               static_cast<double>(now));
    }
  }
  if (!found && g_logLines < kMaxLogLines) {
    ++g_logLines;
    uhc::Log(L"desperateFight: a tech effect names step %g, and %hs has no threshold there; nothing changed",
             field / 10000.0, ProtoName(proto));
  }
}

void ChangeFactor(char* proto, const char* base, std::int32_t field, float amount, std::uint8_t relativity,
                  bool unapply) {
  ChangeValue(proto, base, field, amount, relativity, unapply, true);
}

void ChangeBelow(char* proto, const char* base, std::int32_t field, float amount, std::uint8_t relativity,
                 bool unapply) {
  ChangeValue(proto, base, field, amount, relativity, unapply, false);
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
      !AddTechSubtype("DesperateFight", &ChangeByTech) ||
      !AddTechProtoSubtype("DesperateFightFactor", &ParseStep, &ChangeFactor) ||
      !AddTechProtoSubtype("DesperateFightBelow", &ParseStep, &ChangeBelow) ||
      !AddRofFilter(&DesperateRof, "desperateFight") ||
      !AddBroadsideRofFilter(&DesperateRof, "desperateFight")) {
    return Outcome::kFailed;
  }
  Log(L"desperateFight: units with <DesperateFight> attack faster under its shares of their hit points (Data subtypes "
      L"DesperateFight, DesperateFightFactor and DesperateFightBelow; every player needs the same line)");
  g_applied = true;
  return Outcome::kApplied;
}

}  // namespace uhc

namespace uhc::unitinfo {

float AttackSpeed(const char* unit) {
  float share = 0.0f;
  return g_applied && unit != nullptr ? FactorOf(unit, &share) : 1.0f;
}

bool DesperateFight(const char* unit, std::wstring* out) {
  const float factor = AttackSpeed(unit);
  if (factor == 1.0f) {
    return false;
  }
  wchar_t text[48];
  swprintf_s(text, L"Attack speed x%.4g", static_cast<double>(factor));
  *out = text;
  return true;
}

}  // namespace uhc::unitinfo
