// lowHitpointHeal [log]: a unit whose hit points get very low heals at once, then not again for a long time.
//
// <LowHitpointHeal below="0.1" cooldown="300">1</LowHitpointHeal> in a proto: when the unit is left with less than
// that share of its 100 % hit points, it heals to the share in the text, and cannot do it again for that many seconds
// of game time. Whatever is left out takes the defaults shown. active="0": the proto starts without the ability, for a
// tech to turn it on. The Data tech subtype LowHitpointHeal (1 on, 0 off) does that on the player's copy of the proto;
// on a proto with no tag it uses the defaults.
//
// The shared add-HP hook (hploss.h) only notes the unit that loses hit points. After the world update of that step
// (worldtick.h), with every hit of the step applied, a noted unit that is alive, built, on its feet and under its
// threshold heals through the stock setter 0x4820A1. So a hit that kills is never undone, and several hits in one step
// count together. A unit under its threshold with its cooldown still running stays noted, and heals when it ends.
// Noted units are walked in unit ID order, the same on every machine.
//
// Saved games: the time of the last heal is a marker of stat 72h on the unit (savedmarkers.h), and it is the only copy.
// In a game that just started or loaded, one walk over the units notes those already under their threshold.
//
// "100 %" is overhealHitpointBars' reference: the maximum for a unit it does not mark, or with that key off.
#include <windows.h>

#include <cstdint>
#include <cstdlib>
#include <cwctype>
#include <set>
#include <string>
#include <unordered_map>

#include "../features.h"
#include "../generated/sites.h"
#include "../hploss.h"
#include "../log.h"
#include "../patch.h"
#include "../protoswitch.h"
#include "../prototags.h"
#include "../savedmarkers.h"
#include "../techsubtypes.h"
#include "../unittypes.h"
#include "../worldtick.h"

extern "C" float UhcOverhealReferenceOf(const char* unit);  // overheal_hooks.asm, cdecl

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;     // game; +13Ch world
constexpr std::int32_t kStat = 0x72;                  // words: kMagic, the game time of the last heal
constexpr std::uint32_t kMagic = 0x4C484801;          // 'LHH', kind 1
constexpr std::uint8_t kKnockedOutAction = 0x2B;      // the type byte [+60h] of a knocked out unit's action
constexpr std::int32_t kDeadBit = 11;                 // in the unit's state bits [+4], count [+8]
constexpr unsigned kMaxLogLines = 400;

using XmlAttributeFn = bool(__thiscall*)(const void* node, const char* name, const void** out);
const auto kXmlAttribute = reinterpret_cast<XmlAttributeFn>(0x00598F37);
using XmlTextFn = const char*(__thiscall*)(const void* text);
const auto kXmlText = reinterpret_cast<XmlTextFn>(0x00402733);
using SetHpFn = void(__thiscall*)(char* unit, float value, std::int32_t flag);
const auto kSetHp = reinterpret_cast<SetHpFn>(0x004820A1);
using UnitTestFn = bool(__thiscall*)(const char* unit);
const auto kIsBuilt = reinterpret_cast<UnitTestFn>(0x0044DDB4);

struct Ability {
  float below = 0.1f;               // share of the 100 % hit points
  float heal = 1.0f;                // heals to this share
  std::uint32_t cooldownMs = 300000;
  bool active = true;
};
const Ability kDefaults;

std::unordered_map<std::int32_t, Ability> g_tags;  // by proto ID; cleared at each data load
uhc::ProtoSwitch g_techs;
std::set<std::int32_t> g_noted;  // unit IDs to look at after the step
bool g_walk = false;             // look at every unit after the step: a tech turned the ability on
const char* g_world = nullptr;
std::uint32_t g_lastTime = 0;
std::uint32_t g_lastStep = 0;
bool g_log = false;
unsigned g_logLines = 0;
std::set<std::int32_t> g_waiting;  // "log" only: units whose wait for the cooldown is logged

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

bool LogLine() { return g_log && g_logLines < kMaxLogLines && ++g_logLines != 0; }

const char* ProtoName(const char* proto) {
  const char* name = Field<const char*>(proto, 0x10);
  return name == nullptr ? "?" : name;
}

const char* World() {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  return game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
}

char* UnitById(const char* world, std::int32_t id) {
  if (id < 0 || (id & 0x3FFFF) >= Field<std::int32_t>(world, 0x10)) {
    return nullptr;
  }
  char* unit = Field<char* const*>(world, 0x0C)[id & 0x3FFFF];
  return unit != nullptr && Field<std::int32_t>(unit, 0x10) == id ? unit : nullptr;
}

// The unit's ability, by its proto (its player's copy), or nullptr without one.
const Ability* AbilityOf(const char* unit) {
  const char* proto = Field<const char*>(unit, 0x5C);
  if (proto == nullptr) {
    return nullptr;
  }
  const auto found = g_tags.find(Field<std::int32_t>(proto, 8));
  const Ability* tag = found == g_tags.end() ? nullptr : &found->second;
  if (!g_techs.On(proto, tag != nullptr && tag->active)) {
    return nullptr;
  }
  return tag == nullptr ? &kDefaults : tag;
}

// Alive, built and not knocked out (a knocked out unit recovers its hit points slowly, under an action of its own).
bool CanHeal(const char* unit) {
  if (!(Field<float>(unit, 0x64) > 0.0f)) {
    return false;
  }
  if (Field<std::int32_t>(unit, 8) > kDeadBit &&
      (Field<const std::uint8_t*>(unit, 4)[kDeadBit >> 3] & (1u << (kDeadBit & 7))) != 0) {
    return false;
  }
  const char* manager = Field<const char*>(unit, 0x58);
  const char* action = manager == nullptr ? nullptr : Field<const char*>(manager, 0x24);
  if (action != nullptr && Field<std::uint8_t>(action, 0x60) == kKnockedOutAction) {
    return false;
  }
  return (*reinterpret_cast<UnitTestFn const* const*>(unit))[0xA4 / 4](unit) && kIsBuilt(unit);
}

void HpLoss(const char* unit, float) {
  if ((g_tags.empty() && g_techs.Empty()) || AbilityOf(unit) == nullptr) {
    return;
  }
  g_noted.insert(Field<std::int32_t>(unit, 0x10));
}

void WriteLastHeal(char* unit, std::uint32_t now) {
  namespace markers = uhc::markers;
  char* marker = markers::Find(unit, kStat, kMagic);
  if (marker == nullptr) {
    marker = markers::Take(unit, kStat);
  }
  if (marker != nullptr) {
    markers::Word(marker, 0) = kMagic;
    markers::Word(marker, 1) = now;
  }
}

// After the step: heals the unit if it is time. False: nothing more to do with it until it loses hit points again.
bool Check(char* unit, std::uint32_t now) {
  const Ability* ability = AbilityOf(unit);
  if (ability == nullptr || !CanHeal(unit)) {
    return false;
  }
  const float full = UhcOverhealReferenceOf(unit);
  const float hp = Field<float>(unit, 0x64);
  if (!(full > 0.0f) || !(hp < full * ability->below)) {
    return false;
  }
  const std::int32_t id = Field<std::int32_t>(unit, 0x10);
  if (char* marker = uhc::markers::Find(unit, kStat, kMagic)) {
    const std::uint32_t since = now - uhc::markers::Word(marker, 1);
    if (since < ability->cooldownMs) {
      if (g_log && g_waiting.insert(id).second && LogLine()) {
        uhc::Log(L"lowHitpointHeal: unit %d (%hs) of player %d at %.1f of %.1f waits %.1f s more", id,
                 ProtoName(Field<const char*>(unit, 0x5C)), Field<std::int32_t>(Field<const char*>(unit, 0x44), 0),
                 static_cast<double>(hp), static_cast<double>(full), (ability->cooldownMs - since) / 1000.0);
      }
      return true;
    }
  }
  kSetHp(unit, full * ability->heal, 0);
  WriteLastHeal(unit, now);
  g_waiting.erase(id);
  if (LogLine()) {
    uhc::Log(L"lowHitpointHeal: %.1f s: unit %d (%hs) of player %d heals from %.1f to %.1f of %.1f; not again for %g s",
             now / 1000.0, id, ProtoName(Field<const char*>(unit, 0x5C)),
             Field<std::int32_t>(Field<const char*>(unit, 0x44), 0), static_cast<double>(hp),
             static_cast<double>(Field<float>(unit, 0x64)), static_cast<double>(full), ability->cooldownMs / 1000.0);
  }
  return false;
}

// Notes every unit with the ability; the check that follows forgets those above their threshold.
void NoteAll(const char* world) {
  const std::int32_t count = Field<std::int32_t>(world, 0x10);
  char* const* units = Field<char* const*>(world, 0x0C);
  for (std::int32_t i = 0; i < count; ++i) {
    if (units[i] != nullptr && AbilityOf(units[i]) != nullptr) {
      g_noted.insert(Field<std::int32_t>(units[i], 0x10));
    }
  }
}

void Tick(char* world, std::int32_t) {
  if (world != World()) {
    return;  // the home city's world, for example
  }
  const std::uint32_t now = Field<std::uint32_t>(world, 0x108);
  const std::uint32_t step = Field<std::uint32_t>(world, 0xF8);
  const bool sameGame = world == g_world && now >= g_lastTime && step - g_lastStep <= 1;
  g_world = world;
  g_lastTime = now;
  g_lastStep = step;
  if (g_tags.empty() && g_techs.Empty()) {
    return;
  }
  if (!sameGame) {
    g_noted.clear();
    g_waiting.clear();
    g_walk = true;
  }
  if (g_walk) {
    g_walk = false;
    NoteAll(world);
  }
  for (auto it = g_noted.begin(); it != g_noted.end();) {
    char* unit = UnitById(world, *it);
    it = unit != nullptr && Check(unit, now) ? std::next(it) : g_noted.erase(it);
  }
}

void Reset(char*) {
  g_tags.clear();
  g_techs.Clear();
  g_noted.clear();
  g_waiting.clear();
  g_logLines = 0;
}

bool Number(const std::string& text, double low, double high, float* out) {
  char* end = nullptr;
  const double value = std::strtod(text.c_str(), &end);
  if (text.empty() || end != text.c_str() + text.size() || !(value >= low) || value > high) {
    return false;
  }
  *out = static_cast<float>(value);
  return true;
}

const char* Attribute(const char* node, const char* name) {
  const void* text = nullptr;
  return kXmlAttribute(node, name, &text) && text != nullptr ? kXmlText(text) : nullptr;
}

bool __cdecl ReadTag(void*, const char* node, char* proto) {
  Ability ability;
  const wchar_t* text = Field<const wchar_t*>(node, 0x14);
  std::string heal;
  for (const wchar_t* c = text; c != nullptr && *c != L'\0'; ++c) {
    if (!std::iswspace(*c)) {
      heal += static_cast<char>(*c);
    }
  }
  const char* below = Attribute(node, "below");
  const char* cooldown = Attribute(node, "cooldown");
  const char* active = Attribute(node, "active");
  float seconds = ability.cooldownMs / 1000.0f;
  if ((below != nullptr && !Number(below, 0.0, 1.0, &ability.below)) ||
      (cooldown != nullptr && !Number(cooldown, 0.0, 86400.0, &seconds)) ||
      (!heal.empty() && !Number(heal, 0.0, 1.0, &ability.heal)) || !(ability.heal > ability.below)) {
    uhc::Log(L"lowHitpointHeal: proto %hs: expected <LowHitpointHeal below=\"share\" cooldown=\"seconds\">share</LowHitpointHeal>, "
             L"shares from 0 to 1, the text above \"below\", 0 to 86400 seconds; the tag is ignored",
             ProtoName(proto));
    return true;
  }
  ability.cooldownMs = static_cast<std::uint32_t>(static_cast<double>(seconds) * 1000.0 + 0.5);
  ability.active = active == nullptr || std::string(active) != "0";
  g_tags[Field<std::int32_t>(proto, 8)] = ability;
  if (g_log) {
    uhc::Log(L"lowHitpointHeal: proto %hs heals to %g %% below %g %% of its hit points, every %g s at most%ls", ProtoName(proto),
             static_cast<double>(ability.heal * 100.0f), static_cast<double>(ability.below * 100.0f),
             static_cast<double>(seconds), ability.active ? L"" : L", off until a tech turns it on");
  }
  return true;
}

void ChangeByTech(char* proto, const char* base, float amount, std::uint8_t relativity, bool unapply) {
  const auto tag = g_tags.find(Field<std::int32_t>(base, 8));
  const bool on = g_techs.Change(proto, tag != g_tags.end() && tag->second.active, amount, relativity, unapply);
  g_walk = true;
  if (LogLine()) {
    uhc::Log(L"lowHitpointHeal: a tech turns it %ls for a player's %hs", on ? L"on" : L"off", ProtoName(proto));
  }
}

}  // namespace

namespace uhc {

Outcome ApplyLowHitpointHeal(const Config& config) {
  const Config::Args* args = config.First("lowHitpointHeal");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") != 0) {
      Log(L"lowHitpointHeal: unexpected argument %hs (only \"log\"); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
    g_log = true;
  }
  // An earlier key may already have written the add-HP hook: its bytes are then ours.
  const Site* addEntry = OverhealAddHookInstalled() ? &sites::kHpSetter : &sites::kOverhealAddEntry;
  if (!VerifyAll("lowHitpointHeal", {addEntry, &sites::kHpSetter, &sites::kMaxHitpointsGetter, &sites::kUnitAliveSlot,
                                     &sites::kIsBuilt, &sites::kKnockoutTest, &sites::kXmlAttribute, &sites::kXmlText,
                                     &sites::kEffectValueApply}) ||
      !OnDatabaseLoad(&Reset) || !AddProtoTagHandler("LowHitpointHeal", &ReadTag) ||
      !AddTechSubtype("LowHitpointHeal", &ChangeByTech) || !AddHpLossObserver(&HpLoss) || !InstallOverhealAddHook() ||
      !AddWorldTick(&Tick)) {
    return Outcome::kFailed;
  }
  Log(L"lowHitpointHeal: units with <LowHitpointHeal> heal when their hit points get low (Data subtype "
      L"LowHitpointHeal; multiplayer unverified)");
  return Outcome::kApplied;
}

}  // namespace uhc
