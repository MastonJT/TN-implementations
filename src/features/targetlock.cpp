// attackTargetLock [log]: an attack whose action carries <TargetLock>M</TargetLock> holds on to its target once it has
// begun: while it waits for its next shot and while its attack animation runs up to the shot, a target up to M metres
// past the attack's range counts as in range. Farther than that, or out of the player's sight, the attack is dropped.
//
// Stock: the attack unit action's update FUN_0048A330 asks for the attack the tactic would use on the target now
// (0x48A570) and, when it is another one, orders that one instead (0x48A587 -> 0x4E5346); then it asks whether the
// target is in range (vtable +CCh with [ua+24h], at 0x48A5C8, the answer in BL) and whether the player sees it
// (0x48A605, else state 0Fh), and switches on the state [ua+61h]:
//   - 1, the attack animation: flag 15h is set when it begins (0x48D41E) and cleared by its first Attack tag, the shot
//     (0x48F739). While it is set, no range is asked: the shot goes off at any distance. After it, a target out of
//     range sends the unit walking (0x48BFC7, setState(0)).
//   - 0Ch and 15h, the wait for the next shot (the idle or the reload animation): out of range, setState(0) as well
//     (0x4E6CE3, 0x4F6FAC). The unit has to walk back into range before it begins again.
// In a game: a target walking away dropped the attack in the wait and after the shot, never in the run-up to the shot;
// there the attack was dropped by sight, and by a target that came so close that the tactic picked the hand attack.
//
// Two hooks (hooks/targetlock_hooks.asm), both for a tagged action only:
//   - 0x48A5CD, with the range answer "no": in states 1, 0Ch and 15h the same range function is asked again with
//     [ua+24h] + M, and its "yes" takes the place of the "no". In state 1 before the shot, a "no" there too ends the
//     attack through the stock setState(0), which stock would not do: M is the limit of the lock.
//   - 0x48A585, when the tactic would now use another attack: in state 1 before the shot, the attack goes on as it is.
//     The answer "no attack at all" (a target no longer an enemy) comes before it, at 0x48A578, and stays stock.
// State 0 (the walk into range) and the sight test are stock, so the lock starts only in range. A dead target, a new
// order and a stun replace or end the unit action before or outside these two places. The shot is the stock one: it is
// aimed when it is launched, at where the target then is.
//
// Everything read here is part of the simulation (the unit action, the positions, the data), and nothing is kept.
#include <windows.h>

#include <compare>
#include <cstdint>
#include <cwchar>
#include <map>

#include "../actiontags.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../unittypes.h"

extern "C" {
void UhcTargetLockRangeHook();   // hooks/targetlock_hooks.asm
void UhcTargetLockAttackHook();  // hooks/targetlock_hooks.asm
// Above 0 while some action carries <TargetLock>: the hooks ask the functions below only then.
std::int32_t g_uhcTargetLockOn = 0;
}

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world
constexpr std::uint8_t kStateAttack = 0x01;        // the attack animation
constexpr std::uint8_t kStateWait = 0x0C;          // the wait for the next shot, idle animation
constexpr std::uint8_t kStateReload = 0x15;        // the same, reload animation
constexpr std::int32_t kFlagBeforeShot = 0x15;     // set when the attack animation begins, cleared by its first shot
constexpr float kDefaultMargin = 4.0f;
constexpr float kMaxMargin = 100.0f;
constexpr unsigned kMaxLogLines = 400;

template <typename T>
T Field(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

std::int32_t Now() {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  const char* world = game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
  return world == nullptr ? 0 : Field<std::int32_t>(world, 0x108);
}

const char* ProtoName(const char* proto) {
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name != nullptr ? name : "?";
}

struct ActionKey {
  std::int32_t proto;
  std::int32_t name;
  auto operator<=>(const ActionKey&) const = default;
};

std::map<ActionKey, float> g_margins;  // filled while the data loads; a later tag of the same action wins
bool g_log = false;
unsigned g_logLines = 0;
unsigned g_tagLines = 0;
unsigned g_invalidLines = 0;
std::map<std::int32_t, std::uint32_t> g_lastLine;  // log only: unit -> what its last line said

void ResetForDataLoad(char*) {
  g_margins.clear();
  g_lastLine.clear();
  g_logLines = 0;
  g_tagLines = 0;
  g_invalidLines = 0;
  g_uhcTargetLockOn = 0;
}

bool IsSpace(wchar_t c) { return c == L' ' || c == L'\t' || c == L'\r' || c == L'\n'; }

// Metres from 0 to 100; an empty tag is the default.
bool ParseMargin(const wchar_t* text, float* out) {
  while (text != nullptr && IsSpace(*text)) {
    ++text;
  }
  if (text == nullptr || *text == L'\0') {
    *out = kDefaultMargin;
    return true;
  }
  wchar_t* end = nullptr;
  const double value = std::wcstod(text, &end);
  if (end == text) {
    return false;
  }
  while (IsSpace(*end)) {
    ++end;
  }
  if (*end != L'\0' || !(value >= 0.0 && value <= kMaxMargin)) {
    return false;
  }
  *out = static_cast<float>(value);
  return true;
}

void ActionTagRead(const uhc::ActionTag& tag) {
  if (_wcsicmp(tag.name, L"TargetLock") != 0) {
    return;
  }
  const wchar_t* source = tag.source == uhc::ActionSource::kTactics ? L"tactics" : L"protoy";
  const ActionKey key{Field<std::int32_t>(tag.proto, 0x04), Field<std::int32_t>(tag.action, 0x04)};
  float margin = 0.0f;
  if (key.name < 0 || !ParseMargin(tag.text, &margin)) {
    if (g_invalidLines < 50) {
      ++g_invalidLines;
      uhc::Log(key.name < 0 ? L"attackTargetLock: %hs (%ls): <TargetLock> before the action's <name>; ignored"
                            : L"attackTargetLock: %hs (%ls): <TargetLock>%ls</TargetLock> is not a number of metres "
                              L"from 0 to 100; ignored",
               ProtoName(tag.proto), source, tag.text == nullptr ? L"" : tag.text);
    }
    return;
  }
  g_margins[key] = margin;
  g_uhcTargetLockOn = 1;
  if (g_log && g_tagLines < 200) {
    ++g_tagLines;
    uhc::Log(L"attackTargetLock: %hs, action name %d (%ls): TargetLock %.2f", ProtoName(tag.proto), key.name, source,
             margin);
  }
}

// The margin of the unit action's attack, or below 0 without the tag.
float MarginOf(const char* unitAction) {
  const char* unit = Field<const char*>(unitAction, 0x10);
  const char* action = Field<const char*>(unitAction, 0x04);
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  if (proto == nullptr || action == nullptr) {
    return -1.0f;
  }
  const auto found = g_margins.find(ActionKey{Field<std::int32_t>(proto, 0x04), Field<std::int32_t>(action, 0x04)});
  return found == g_margins.end() ? -1.0f : found->second;
}

// The attack animation runs and has not fired yet.
bool BeforeShot(const char* unitAction) {
  if (Field<std::uint8_t>(unitAction, 0x61) != kStateAttack ||
      Field<std::uint32_t>(unitAction, 0x34) <= static_cast<std::uint32_t>(kFlagBeforeShot)) {
    return false;
  }
  const std::uint8_t* bits = Field<const std::uint8_t*>(unitAction, 0x30);
  return (bits[kFlagBeforeShot >> 3] >> (kFlagBeforeShot & 7) & 1) != 0;
}

enum class Said : std::uint32_t { kHeldWait = 1, kHeldAttack, kDropped, kKept };

// One line per unit, attack and kind of answer, as the hooks run at every update.
void LogAnswer(const char* unitAction, const char* target, float margin, Said said) {
  const char* unit = Field<const char*>(unitAction, 0x10);
  const std::int32_t id = Field<std::int32_t>(unit, 0x10);
  const std::uint32_t what = Field<std::uint32_t>(unitAction, 0x78) * 8 + static_cast<std::uint32_t>(said);
  if (g_logLines >= kMaxLogLines || g_lastLine[id] == what) {
    return;
  }
  g_lastLine[id] = what;
  ++g_logLines;
  using DistanceFn = float(__thiscall*)(const char* unit, const char* target);
  const float distance = reinterpret_cast<DistanceFn>(Field<const void* const*>(unit, 0)[0xBC / 4])(unit, target);
  uhc::Log(L"attackTargetLock: %d ms, unit %d (%hs), target %d at %.1f, range %.1f + %.1f: %ls", Now(), id,
           ProtoName(Field<const char*>(unit, 0x5C)), Field<std::int32_t>(target, 0x10), distance,
           Field<float>(unitAction, 0x24), margin,
           said == Said::kHeldWait     ? L"held while it waits for the next shot"
           : said == Said::kHeldAttack ? L"held during the attack animation"
           : said == Said::kKept       ? L"the attack under way goes on, though the tactic would now use another"
                                       : L"too far, the attack is dropped before its shot");
}

}  // namespace

extern "C" {

// From the hook at 0x48A5CD, when the target is out of the attack's range: 0 = out of range, as stock; 1 = as in range;
// 2 = end the attack (setState(0)).
std::int32_t __stdcall UhcTargetLockRange(const char* unitAction, const char* target) {
  const std::uint8_t state = Field<std::uint8_t>(unitAction, 0x61);
  if (target == nullptr || (state != kStateAttack && state != kStateWait && state != kStateReload)) {
    return 0;
  }
  const float margin = MarginOf(unitAction);
  if (margin < 0.0f) {
    return 0;
  }
  const char* unit = Field<const char*>(unitAction, 0x10);
  using InRangeFn = bool(__thiscall*)(const char* unit, const char* target, float range);
  const auto inRange = reinterpret_cast<InRangeFn>(Field<const void* const*>(unit, 0)[0xCC / 4]);
  const bool beforeShot = BeforeShot(unitAction);
  const bool held = inRange(unit, target, Field<float>(unitAction, 0x24) + margin);
  if (g_log && (held || beforeShot)) {
    LogAnswer(unitAction, target, margin,
              !held ? Said::kDropped : state == kStateAttack ? Said::kHeldAttack : Said::kHeldWait);
  }
  return held ? 1 : beforeShot ? 2 : 0;
}

// From the hook at 0x48A585, when the tactic would now use another attack on the target: 1 to go on with this one.
std::int32_t __stdcall UhcTargetLockKeepAttack(const char* unitAction, const char* target) {
  if (target == nullptr || !BeforeShot(unitAction)) {
    return 0;
  }
  const float margin = MarginOf(unitAction);
  if (margin < 0.0f) {
    return 0;
  }
  if (g_log) {
    LogAnswer(unitAction, target, margin, Said::kKept);
  }
  return 1;
}

}  // extern "C"

namespace uhc {

Outcome ApplyAttackTargetLock(const Config& config) {
  const Config::Args* args = config.First("attackTargetLock");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else {
      Log(L"attackTargetLock: unexpected argument %hs (expected: [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll("attackTargetLock", {&sites::kAttackChoiceCompare, &sites::kAttackChoiceOther,
                                      &sites::kAttackInRange, &sites::kTurretAttackWait}) ||
      !OnDatabaseLoad(&ResetForDataLoad) || !AddActionTagHandler(&ActionTagRead)) {
    return Outcome::kFailed;
  }
  // cmp eax,[ecx] / jne 4E5346h (8 B) at 0x48A585; cmp dword ptr [esi+34h],1 / mov bl,al (6 B) at 0x48A5CD.
  if (!WriteJmp(sites::kAttackChoiceCompare.va, reinterpret_cast<const void*>(&UhcTargetLockAttackHook), 8) ||
      !WriteJmp(sites::kAttackInRange.va, reinterpret_cast<const void*>(&UhcTargetLockRangeHook), 6)) {
    return Outcome::kFailed;
  }
  Log(L"attackTargetLock: an attack whose action has <TargetLock>M keeps its target up to M metres past its range "
      L"while it waits for its next shot and prepares it%ls (every player needs the same line)",
      g_log ? L"; tags and locks logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
