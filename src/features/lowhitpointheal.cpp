// lowHitpointHeal [log]: a unit whose hit points get very low heals at once, then not again for a long time.
//
// <LowHitpointHeal below="0.1" cooldown="300">1</LowHitpointHeal> in a proto: when the unit is left with less than
// that share of its 100 % hit points, it heals to the share in the text, and cannot do it again for that many seconds
// of game time. Whatever is left out takes the defaults shown. active="0": the proto starts without the ability, for a
// tech to turn it on. The Data tech subtype LowHitpointHeal (1 on, 0 off) does that on the player's copy of the proto;
// on a proto with no tag it uses the defaults. LowHitpointHealBelow, LowHitpointHealTo and LowHitpointHealCooldown
// change the three numbers on that copy.
//
// Four more attributes, all off by default:
//   over="10"        the heal is spread over these seconds of game time, in steps of 250 ms; damage goes on meanwhile
//   uses="1"         a unit heals at most this many times (up to 255)
//   survive="1"      while the heal is ready, a hit that would kill the unit leaves it with 1 hit point, and it heals
//   killReduces="20" each enemy the unit kills takes this many seconds off its wait
//
// The shared add-HP hook (hploss.h) only notes the unit that loses hit points. After the world update of that step
// (worldtick.h), with every hit of the step applied, a noted unit that is alive, built, on its feet and under its
// threshold heals through the stock setter 0x4820A1. So a hit that kills is never undone, and several hits in one step
// count together. A unit under its threshold with its cooldown still running stays noted, and heals when it ends.
// Noted units are walked in unit ID order, the same on every machine.
//
// survive limits the hit through the cap of the stock TakeDamage (takedamage.h), so for the game the blow does not kill:
// no experience, no kill observers, no death. It sees what goes through TakeDamage: hits, area damage, the triggers
// that damage a unit. A death that is no damage (the trigger Kill, the Delete key) is still one.
//
// Saved games: the time of the last heal, the uses, the seconds taken off by kills and a spread heal's amount are a
// marker of stat 72h on the unit (savedmarkers.h), and it is the only copy. A transform in place ends the unit's
// modifiers, so the marker is put back after it, also on a proto without the ability: it may turn back later.
// In a game that just started or loaded, one walk over the units notes those already under their threshold.
//
// "100 %" is overhealHitpointBars' reference: the maximum for a unit it does not mark, or with that key off.
#include <windows.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <cwctype>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../hploss.h"
#include "../killobservers.h"
#include "../log.h"
#include "../patch.h"
#include "../protoswitch.h"
#include "../prototags.h"
#include "../savedmarkers.h"
#include "../takedamage.h"
#include "../techsubtypes.h"
#include "../transformcalls.h"
#include "../unitinfo.h"
#include "../unittypes.h"
#include "../worldref.h"
#include "../worldtick.h"

extern "C" float UhcOverhealReferenceOf(const char* unit);  // overheal_hooks.asm, cdecl

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;     // game; +13Ch world
// words: kMagic; the game time of the last heal; the uses (low byte) and the tenths of a second kills took off its wait;
// the hit points a spread heal gives, a float, 0 when it is done
constexpr std::int32_t kStat = 0x72;
constexpr std::uint32_t kUsesMask = 0xFF;
constexpr std::uint32_t kMaxTenths = 0xFFFFFF;
constexpr std::uint32_t kHealStepMs = 250;
constexpr std::uint32_t kMaxCooldownMs = 86400000;
constexpr float kLeft = 1.0f;         // the hit points survive leaves
constexpr float kLeastDamage = 1e-5f;  // a hit on a unit that has no more than that; under 1e-6 stock sees no cap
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
  std::uint32_t overMs = 0;          // 0: at once
  std::uint32_t uses = 0;            // 0: no limit
  bool survive = false;
  std::uint32_t killTenths = 0;      // tenths of a second off the wait for each kill
};
const Ability kDefaults;

std::unordered_map<std::int32_t, Ability> g_tags;  // by proto ID; cleared at each data load
uhc::ProtoSwitch g_techs;
enum Value : std::int32_t { kBelow, kHeal, kCooldown };  // the cooldown in seconds
uhc::ProtoValues g_values;
bool g_anySurvive = false;  // some tag has it: the TakeDamage limit has something to look at
bool g_anyKill = false;
bool g_applied = false;
std::vector<std::array<std::uint32_t, 3>> g_kept;  // the markers of the units inside a transform, innermost last
std::set<std::int32_t> g_noted;  // unit IDs to look at after the step
bool g_walk = false;             // look at every unit after the step: a tech turned the ability on
uhc::WorldRef g_world;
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

// The tag of the unit's ability, by its proto (its player's copy), or nullptr without one.
const Ability* TagOf(const char* unit) {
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

// The same with the techs' numbers in it.
bool AbilityOf(const char* unit, Ability* out) {
  const Ability* tag = TagOf(unit);
  if (tag == nullptr) {
    return false;
  }
  *out = *tag;
  if (!g_values.Empty()) {
    const char* proto = Field<const char*>(unit, 0x5C);
    out->below = g_values.Get(proto, kBelow, tag->below);
    out->heal = (std::clamp)(g_values.Get(proto, kHeal, tag->heal), 0.0f, 1.0f);
    const double ms = static_cast<double>(g_values.Get(proto, kCooldown, tag->cooldownMs / 1000.0f)) * 1000.0;
    out->cooldownMs = static_cast<std::uint32_t>((std::clamp)(ms, 0.0, static_cast<double>(kMaxCooldownMs)) + 0.5);
  }
  return true;
}

// What the unit's marker says at game time `now`.
struct State {
  char* marker = nullptr;
  std::uint32_t since = 0;   // ms since the last heal
  std::uint32_t waitMs = 0;  // until the next one
  bool used = false;         // no uses left
  float spread = 0.0f;       // a spread heal under way: what it gives in all
  bool Ready() const { return waitMs == 0 && !used && spread == 0.0f; }
};

State StateOf(const char* unit, const Ability& ability, std::uint32_t now) {
  namespace markers = uhc::markers;
  State state;
  state.marker = markers::Find(unit, kStat, kMagic);
  if (state.marker == nullptr) {
    return state;
  }
  const std::uint32_t uses = markers::Word(state.marker, 2);
  state.since = now - markers::Word(state.marker, 1);
  const std::uint64_t passed = static_cast<std::uint64_t>(state.since) + (uses >> 8) * 100ull;
  state.waitMs = passed < ability.cooldownMs ? static_cast<std::uint32_t>(ability.cooldownMs - passed) : 0;
  state.used = ability.uses != 0 && (uses & kUsesMask) >= ability.uses;
  state.spread = *reinterpret_cast<const float*>(state.marker + 0x74);
  return state;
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
  if ((g_tags.empty() && g_techs.Empty()) || TagOf(unit) == nullptr) {
    return;
  }
  g_noted.insert(Field<std::int32_t>(unit, 0x10));
}

// The heal of `now`, and the hit points it gives bit by bit, 0 when it was at once.
void WriteLastHeal(char* unit, std::uint32_t now, float spread) {
  namespace markers = uhc::markers;
  char* marker = markers::Find(unit, kStat, kMagic);
  if (marker == nullptr) {
    marker = markers::Take(unit, kStat);
  }
  if (marker != nullptr) {
    const std::uint32_t uses = markers::Word(marker, 2) & kUsesMask;
    markers::Word(marker, 0) = kMagic;
    markers::Word(marker, 1) = now;
    markers::Word(marker, 2) = (std::min)(uses + 1, kUsesMask);
    *reinterpret_cast<float*>(marker + 0x74) = spread;
  }
}

// From TakeDamage: a unit with survive whose heal is ready keeps a hit point.
float Limit(const char* unit, const uhc::TakeDamageArgs&) {
  if (!g_anySurvive || unit == nullptr) {
    return 0.0f;
  }
  const Ability* tag = TagOf(unit);
  const char* world = tag != nullptr && tag->survive ? World() : nullptr;
  Ability ability;
  if (world == nullptr || !AbilityOf(unit, &ability) || !CanHeal(unit) ||
      !StateOf(unit, ability, Field<std::uint32_t>(world, 0x108)).Ready()) {
    return 0.0f;
  }
  return (std::max)(Field<float>(unit, 0x64) - kLeft, kLeastDamage);
}

// A killing blow: the attacker's wait gets shorter.
void OnKill(char* attacker, char* attackerPlayer, std::int32_t, char* victim) {
  if (!g_anyKill || attacker == nullptr || attackerPlayer == nullptr) {
    return;
  }
  const Ability* ability = TagOf(attacker);
  const char* owner = Field<const char*>(victim, 0x44);
  if (ability == nullptr || ability->killTenths == 0 || owner == nullptr || owner == Field<const char*>(attacker, 0x44)) {
    return;
  }
  char* marker = uhc::markers::Find(attacker, kStat, kMagic);
  if (marker == nullptr) {
    return;  // it has not healed yet: nothing to wait for
  }
  std::uint32_t& word = uhc::markers::Word(marker, 2);
  const std::uint32_t tenths = (std::min)((word >> 8) + ability->killTenths, kMaxTenths);
  word = (word & kUsesMask) | (tenths << 8);
  if (LogLine()) {
    uhc::Log(L"lowHitpointHeal: unit %d (%hs) kills unit %d (%hs): %.1f s off its wait in all",
             Field<std::int32_t>(attacker, 0x10), ProtoName(Field<const char*>(attacker, 0x5C)),
             Field<std::int32_t>(victim, 0x10), ProtoName(Field<const char*>(victim, 0x5C)), tenths / 10.0);
  }
}

// Around a transform in place (transformcalls.h), which ends the unit's modifiers.
float KeepMarker(const char* unit) {
  const char* marker = uhc::markers::Find(unit, kStat, kMagic);
  std::array<std::uint32_t, 3> words{};
  for (int i = 0; marker != nullptr && i < 3; ++i) {
    words[static_cast<std::size_t>(i)] = uhc::markers::Word(const_cast<char*>(marker), i + 1);
  }
  g_kept.push_back(words);
  return marker == nullptr ? 0.0f : 1.0f;
}

void RestoreMarker(char* unit, float had) {
  const std::array<std::uint32_t, 3> words = g_kept.back();
  g_kept.pop_back();
  if (had != 0.0f && uhc::markers::Find(unit, kStat, kMagic) == nullptr) {
    if (char* marker = uhc::markers::Take(unit, kStat)) {
      uhc::markers::Word(marker, 0) = kMagic;
      for (int i = 0; i < 3; ++i) {
        uhc::markers::Word(marker, i + 1) = words[static_cast<std::size_t>(i)];
      }
    }
    if (LogLine()) {
      uhc::Log(L"lowHitpointHeal: unit %d keeps its wait as a %hs", Field<std::int32_t>(unit, 0x10),
               ProtoName(Field<const char*>(unit, 0x5C)));
    }
  }
  if (TagOf(unit) != nullptr) {
    g_noted.insert(Field<std::int32_t>(unit, 0x10));
  }
}

// The part of a spread heal due between the last step and this one, by whole quarters of a second since it began, so
// that a saved game goes on where it was. False when it is done.
bool SpreadStep(char* unit, const State& state, const Ability& ability, std::uint32_t lastTime, std::uint32_t now,
                float full) {
  const std::uint32_t before = (std::min)(state.since - (std::min)(now - lastTime, state.since), ability.overMs);
  const std::uint32_t after = (std::min)(state.since, ability.overMs);
  const bool done = state.since >= ability.overMs;
  const std::uint32_t from = before / kHealStepMs * kHealStepMs;
  const std::uint32_t to = done ? after : after / kHealStepMs * kHealStepMs;
  if (to > from && ability.overMs > 0) {
    const float hp = Field<float>(unit, 0x64);
    const float gain = state.spread * static_cast<float>(to - from) / static_cast<float>(ability.overMs);
    const float target = (std::min)(full, hp + gain);
    if (target > hp) {
      kSetHp(unit, target, 0);
    }
  }
  if (done) {
    uhc::markers::Word(state.marker, 3) = 0;
  }
  return !done;
}

// After the step: heals the unit if it is time. False: nothing more to do with it until it loses hit points again.
bool Check(char* unit, std::uint32_t lastTime, std::uint32_t now) {
  Ability ability;
  if (!AbilityOf(unit, &ability) || !CanHeal(unit)) {
    return false;
  }
  const float full = UhcOverhealReferenceOf(unit);
  if (!(full > 0.0f)) {
    return false;
  }
  const State state = StateOf(unit, ability, now);
  if (state.spread != 0.0f && SpreadStep(unit, state, ability, lastTime, now, full)) {
    return true;
  }
  const float hp = Field<float>(unit, 0x64);
  if (!(hp < full * ability.below) && !(ability.survive && hp <= kLeft)) {
    return false;
  }
  const std::int32_t id = Field<std::int32_t>(unit, 0x10);
  if (state.used) {
    if (g_log && g_waiting.insert(id).second && LogLine()) {
      uhc::Log(L"lowHitpointHeal: unit %d (%hs) has healed %u time(s), its limit", id,
               ProtoName(Field<const char*>(unit, 0x5C)), ability.uses);
    }
    return false;
  }
  if (state.waitMs != 0) {
    if (g_log && g_waiting.insert(id).second && LogLine()) {
      uhc::Log(L"lowHitpointHeal: unit %d (%hs) of player %d at %.1f of %.1f waits %.1f s more", id,
               ProtoName(Field<const char*>(unit, 0x5C)), Field<std::int32_t>(Field<const char*>(unit, 0x44), 0),
               static_cast<double>(hp), static_cast<double>(full), state.waitMs / 1000.0);
    }
    return true;
  }
  const float target = full * ability.heal;
  if (!(target > hp)) {
    return false;  // a tech brought the two shares across each other
  }
  if (ability.overMs == 0) {
    kSetHp(unit, target, 0);
  }
  WriteLastHeal(unit, now, ability.overMs == 0 ? 0.0f : target - hp);
  g_waiting.erase(id);
  if (LogLine()) {
    uhc::Log(L"lowHitpointHeal: %.1f s: unit %d (%hs) of player %d heals from %.1f to %.1f of %.1f%ls; not again for %g s",
             now / 1000.0, id, ProtoName(Field<const char*>(unit, 0x5C)),
             Field<std::int32_t>(Field<const char*>(unit, 0x44), 0), static_cast<double>(hp),
             static_cast<double>(target), static_cast<double>(full), ability.overMs == 0 ? L"" : L", bit by bit",
             ability.cooldownMs / 1000.0);
  }
  return ability.overMs != 0;
}

// Notes every unit with the ability; the check that follows forgets those above their threshold.
void NoteAll(const char* world) {
  const std::int32_t count = Field<std::int32_t>(world, 0x10);
  char* const* units = Field<char* const*>(world, 0x0C);
  for (std::int32_t i = 0; i < count; ++i) {
    if (units[i] != nullptr && TagOf(units[i]) != nullptr) {
      g_noted.insert(Field<std::int32_t>(units[i], 0x10));
    }
  }
}

void Tick(char* world, std::int32_t deltaMs) {
  if (world != World()) {
    return;  // the home city's world, for example
  }
  const std::uint32_t now = Field<std::uint32_t>(world, 0x108);
  const std::uint32_t step = Field<std::uint32_t>(world, 0xF8);
  const bool sameGame = world == g_world && now >= g_lastTime && step - g_lastStep <= 1;
  // After a load the step before this one is the save's last: a spread heal gets the part due since then too.
  const std::uint32_t lastTime = sameGame ? g_lastTime : now - (std::min)(now, static_cast<std::uint32_t>(deltaMs));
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
    it = unit != nullptr && Check(unit, lastTime, now) ? std::next(it) : g_noted.erase(it);
  }
}

void Reset(char*) {
  g_tags.clear();
  g_techs.Clear();
  g_values.Clear();
  g_anySurvive = false;
  g_anyKill = false;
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
  const char* over = Attribute(node, "over");
  const char* uses = Attribute(node, "uses");
  const char* survive = Attribute(node, "survive");
  const char* killReduces = Attribute(node, "killReduces");
  float seconds = ability.cooldownMs / 1000.0f;
  float overSeconds = 0.0f;
  float useCount = 0.0f;
  float killSeconds = 0.0f;
  if ((below != nullptr && !Number(below, 0.0, 1.0, &ability.below)) ||
      (cooldown != nullptr && !Number(cooldown, 0.0, 86400.0, &seconds)) ||
      (over != nullptr && !Number(over, 0.0, 3600.0, &overSeconds)) ||
      (uses != nullptr && !Number(uses, 0.0, 255.0, &useCount)) ||
      (killReduces != nullptr && !Number(killReduces, 0.0, 86400.0, &killSeconds)) ||
      (!heal.empty() && !Number(heal, 0.0, 1.0, &ability.heal)) || !(ability.heal > ability.below)) {
    uhc::Log(L"lowHitpointHeal: proto %hs: expected <LowHitpointHeal below=\"share\" cooldown=\"seconds\">share</LowHitpointHeal>, "
             L"shares from 0 to 1, the text above \"below\", 0 to 86400 seconds; over 0 to 3600, uses 0 to 255, "
             L"killReduces 0 to 86400; the tag is ignored",
             ProtoName(proto));
    return true;
  }
  ability.cooldownMs = static_cast<std::uint32_t>(static_cast<double>(seconds) * 1000.0 + 0.5);
  ability.active = active == nullptr || std::string(active) != "0";
  ability.overMs = static_cast<std::uint32_t>(static_cast<double>(overSeconds) * 1000.0 + 0.5);
  ability.uses = static_cast<std::uint32_t>(useCount);
  ability.survive = survive != nullptr && std::string(survive) != "0";
  ability.killTenths = static_cast<std::uint32_t>(static_cast<double>(killSeconds) * 10.0 + 0.5);
  g_anySurvive |= ability.survive;
  g_anyKill |= ability.killTenths != 0;
  g_tags[Field<std::int32_t>(proto, 8)] = ability;
  if (g_log) {
    uhc::Log(L"lowHitpointHeal: proto %hs heals to %g %% below %g %% of its hit points, every %g s at most%ls", ProtoName(proto),
             static_cast<double>(ability.heal * 100.0f), static_cast<double>(ability.below * 100.0f),
             static_cast<double>(seconds), ability.active ? L"" : L", off until a tech turns it on");
    if (ability.overMs != 0 || ability.uses != 0 || ability.survive || ability.killTenths != 0) {
      uhc::Log(L"lowHitpointHeal: proto %hs: over %g s, uses %u (0: no limit), survive %ls, %g s off for each kill",
               ProtoName(proto), static_cast<double>(overSeconds), ability.uses, ability.survive ? L"on" : L"off",
               static_cast<double>(killSeconds));
    }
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

void ChangeValue(Value value, char* proto, const char* base, float amount, std::uint8_t relativity, bool unapply) {
  const auto found = g_tags.find(Field<std::int32_t>(base, 8));
  const Ability& tag = found == g_tags.end() ? kDefaults : found->second;
  const float own = value == kBelow ? tag.below : value == kHeal ? tag.heal : tag.cooldownMs / 1000.0f;
  const float now = g_values.Change(proto, value, own, amount, relativity, unapply);
  g_walk = true;
  if (LogLine()) {
    uhc::Log(L"lowHitpointHeal: a tech changes a player's %hs: %ls %g, not %g", ProtoName(proto),
             value == kBelow ? L"below" : value == kHeal ? L"heals to" : L"cooldown", static_cast<double>(now),
             static_cast<double>(own));
  }
}

void ChangeBelow(char* proto, const char* base, float amount, std::uint8_t relativity, bool unapply) {
  ChangeValue(kBelow, proto, base, amount, relativity, unapply);
}

void ChangeHeal(char* proto, const char* base, float amount, std::uint8_t relativity, bool unapply) {
  ChangeValue(kHeal, proto, base, amount, relativity, unapply);
}

void ChangeCooldown(char* proto, const char* base, float amount, std::uint8_t relativity, bool unapply) {
  ChangeValue(kCooldown, proto, base, amount, relativity, unapply);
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
      !AddTechSubtype("LowHitpointHeal", &ChangeByTech) || !AddTechSubtype("LowHitpointHealBelow", &ChangeBelow) ||
      !AddTechSubtype("LowHitpointHealTo", &ChangeHeal) ||
      !AddTechSubtype("LowHitpointHealCooldown", &ChangeCooldown) || !AddTakeDamageLimit(&Limit) ||
      !AddKillObserver(&OnKill) || !AddTransformObserver({&KeepMarker, &RestoreMarker}) ||
      !AddHpLossObserver(&HpLoss) || !InstallOverhealAddHook() ||
      !AddWorldTick(&Tick)) {
    return Outcome::kFailed;
  }
  Log(L"lowHitpointHeal: units with <LowHitpointHeal> heal when their hit points get low (Data subtypes "
      L"LowHitpointHeal, LowHitpointHealBelow, LowHitpointHealTo and LowHitpointHealCooldown; every player needs the same line)");
  g_applied = true;
  return Outcome::kApplied;
}

}  // namespace uhc

namespace uhc::unitinfo {

bool LowHitpointHeal(const char* unit, std::wstring* out) {
  const char* world = g_applied && unit != nullptr ? World() : nullptr;
  Ability ability;
  if (world == nullptr || !AbilityOf(unit, &ability)) {
    return false;
  }
  const State state = StateOf(unit, ability, Field<std::uint32_t>(world, 0x108));
  if (state.spread != 0.0f && state.since < ability.overMs) {
    *out = L"Healing";
  } else if (state.used) {
    *out = L"Heal used";
  } else if (state.waitMs == 0) {
    *out = L"Heal ready";
  } else {
    *out = L"Heal in " + std::to_wstring((state.waitMs + 999) / 1000) + L"s";
  }
  return true;
}

}  // namespace uhc::unitinfo
