// hitchToMove: a cannon that cannot move in its deployed mode is hitched up by any order that sends it away.
//
// Stock: a unit of AbstractArtillery ordered to go more than 50 m takes its tactic named Limber first (FUN_004F9E05, the
// group's member loop, 0x6AA3AA); under that it goes in the tactic it is in, slowly. A cannon whose Bombard has a
// <speedmodifier> of 0 then stands still for ever, with the order still open: told to attack a House 30 to 48 m away
// (range 26) it neither went nor fired.
//
// hitchToMove: for the listed units, while their tactic has no speed, 2 m of way are enough. The order goes on when it is
// hitched, and the attack deploys it again, as in stock beyond 50 m. An order on a target in range does not come here.
// Orders are numbered as they are given. When the cannon was deployed by a later one than the group's, the player told it
// to deploy on its way: it stays, as in stock. It stays too when the target of its order is within its range already: an order
// given while it deploys waits for the end of that in a new group.
// The pointer: the game asks a unit what it can do to what is under it (0x47C884), and a unit that cannot move only answers for
// what is in its range, as a building does. So a deployed cannon showed no sword over a far enemy, though the right click
// works. For the listed units the question at 0x5967D6 is asked again without the range.
// Hook: hooks/hitchtomove_hooks.asm.
#include <cstddef>
#include <cstdint>
#include <cstring>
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
void UhcHitchToMoveHook();
float g_hitchDistance = 2.0f;  // metres of way left; read by the hook
}

namespace {

constexpr std::uint8_t kChangesMode = 42;
constexpr int kAttack = 15, kMove = 8, kMoveByGroup = 9;  // answers of 0x47C884; below 0: nothing

// What the unit's tactic can hit: an action of it, or -1. `inRange`: from where it stands, when it cannot move.
using AttackChoiceFn = int(__thiscall*)(const char* tactic, const char* unit, const char* target, int inRange, int, int, int,
                                        float);
const auto kAttackChoice = reinterpret_cast<AttackChoiceFn>(0x00489ECC);
using PointerAskFn = int(__thiscall*)(void* manager, int id, int proto, int player, const float* at, int inRange, int, int);
const auto kPointerAsk = reinterpret_cast<PointerAskFn>(0x0047C884);
constexpr std::uint32_t kPointerCall = 0x005967D6;
constexpr std::uint32_t kGameGlobal = 0x00C66234;

std::vector<std::string> g_protos;
std::map<std::int32_t, std::int32_t> g_ordered;  // by unit: the order of its last change of mode

template <typename T>
T Field(const void* base, std::size_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

bool Listed(const char* unit) {
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  for (const std::string& p : g_protos) {
    if (name != nullptr && _stricmp(p.c_str(), name) == 0) {
      return true;
    }
  }
  return false;
}

const char* World() {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  return game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
}

const char* UnitById(const char* world, std::int32_t id) {
  if (world == nullptr || id < 0 || (id & 0x3FFFF) >= Field<std::int32_t>(world, 0x10)) {
    return nullptr;
  }
  const char* unit = Field<const char* const*>(world, 0x0C)[id & 0x3FFFF];
  return unit != nullptr && Field<std::int32_t>(unit, 0x10) == id ? unit : nullptr;
}

// The first target of the order the unit walks for. The unit has the numbers of its army and of its plan; the army's plans
// are in a list, by number (as 0x4F83E9 reads them).
const char* TargetOf(const char* unit) {
  const char* world = World();
  const char* state = Field<const char*>(unit, 0xB4);
  const auto army = state == nullptr ? -1 : Field<std::int32_t>(state, 0x14);
  if (world == nullptr || army < 0 || army >= Field<std::int32_t>(world, 0x14C)) {
    return nullptr;
  }
  const char* owner = Field<const char* const*>(world, 0x148)[army];
  const char* list = owner == nullptr ? nullptr : Field<const char*>(owner, 0x1C);
  if (list == nullptr) {
    return nullptr;
  }
  const auto number = Field<std::int32_t>(state, 0x18), count = Field<std::int32_t>(list, 0x2C);
  const auto* plans = Field<const char* const*>(list, 0x28);
  for (std::int32_t i = 0; number >= 0 && plans != nullptr && i < count; ++i) {
    if (plans[i] != nullptr && Field<std::int32_t>(plans[i], 0x04) == number) {
      const auto* targets = Field<const std::int32_t*>(plans[i], 0x1C);
      return targets != nullptr && Field<std::int32_t>(plans[i], 0x20) > 0 ? UnitById(world, targets[0]) : nullptr;
    }
  }
  return nullptr;
}

// Instead of the call of 0x47C884 at 0x5967D6 (both take their arguments off the stack).
int __fastcall PointerAsk(void* manager, void*, int id, int proto, int player, const float* at, int inRange, int a, int b) {
  const int answer = kPointerAsk(manager, id, proto, player, at, inRange, a, b);
  if (inRange == 0 || (answer >= 0 && answer != kMove && answer != kMoveByGroup) ||
      !Listed(Field<const char*>(manager, 0x04))) {
    return answer;
  }
  return kPointerAsk(manager, id, proto, player, at, 0, a, b) == kAttack ? kAttack : answer;
}

// A change of mode takes a second or more, so looking five times a second sees each one.
void Tick(char* world, std::int32_t) {
  static uhc::WorldRef previous;
  static std::int32_t last = 0;
  const auto now = Field<std::int32_t>(world, 0x108);
  if (world != previous || now < last) {
    g_ordered.clear();
    previous = world;
  } else if (now - last < 200) {
    return;
  }
  last = now;
  const auto* units = Field<const char* const*>(world, 0x0C);
  const auto count = units == nullptr ? 0 : Field<std::int32_t>(world, 0x10);
  for (std::int32_t i = 0; i < count; ++i) {
    if (!Listed(units[i])) {
      continue;
    }
    const char* manager = Field<const char*>(units[i], 0x58);
    const char* action = manager == nullptr ? nullptr : Field<const char*>(manager, 0x24);
    if (action != nullptr && Field<std::uint8_t>(action, 0x60) == kChangesMode) {
      g_ordered[Field<std::int32_t>(units[i], 0x10)] = Field<std::int32_t>(action, 0x0C);
    }
  }
}

}  // namespace

// 1: a listed unit in a tactic with no speed, unless it was told to deploy after its group was told to go, or its target is
// within its range.
extern "C" int __stdcall UhcHitchesToMove(const char* unit, const char* group) {
  const char* proto = Field<const char*>(unit, 0x5C);
  const char* manager = Field<const char*>(unit, 0x58);
  const char* set = proto == nullptr ? nullptr : Field<const char*>(proto, 0x44);
  if (set == nullptr || manager == nullptr || !Listed(unit)) {
    return 0;
  }
  const std::int32_t now = Field<std::int32_t>(manager, 0xA8);
  if (now < 0 || now >= Field<std::int32_t>(set, 0x14)) {
    return 0;
  }
  const char* tactic = Field<const char* const*>(set, 0x10)[now];
  if (tactic == nullptr || Field<float>(tactic, 0x2C) > 0.0f) {
    return 0;
  }
  const auto change = g_ordered.find(Field<std::int32_t>(unit, 0x10));
  if (change != g_ordered.end() && change->second > Field<std::int32_t>(group, 0x60)) {
    return 0;
  }
  const char* target = TargetOf(unit);
  if (target != nullptr && kAttackChoice(tactic, unit, target, 1, 1, 0, 1, -1.0f) >= 0) {
    return 0;
  }
  static int told = 0;
  if (told < 20) {
    ++told;
    uhc::Log(L"hitchToMove: unit %d is hitched up to go where it is sent", Field<std::int32_t>(unit, 0x10));
  }
  return 1;
}

namespace uhc {

Outcome ApplyHitchToMove(const Config& config) {
  const auto* entries = config.All("hitchToMove");
  if (entries == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const auto& line : *entries) {
    if (line.empty() || line.front().empty()) {
      Log(L"hitchToMove: expected <proto> [<proto> ...]");
      return Outcome::kFailed;
    }
    g_protos.insert(g_protos.end(), line.begin(), line.end());
  }
  if (!VerifyAll("hitchToMove", {&sites::kHitchToMoveLimit, &sites::kHitchAttackAsk, &sites::kPointerAsk}) ||
      !AddWorldTick(&Tick) ||
      !WriteJmp(sites::kHitchToMoveLimit.va, reinterpret_cast<const void*>(&UhcHitchToMoveHook), 6) ||
      !WriteCall(kPointerCall, reinterpret_cast<const void*>(&PointerAsk))) {
    return Outcome::kFailed;
  }
  for (const std::string& proto : g_protos) {
    Log(L"hitchToMove: %hs", proto.c_str());
  }
  return Outcome::kApplied;
}

}  // namespace uhc
