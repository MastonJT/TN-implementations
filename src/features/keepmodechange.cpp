// keepModeChange: a new order does not start a change of mode again: the unit goes on with the one under way.
//
// Stock: an order makes a new plan, and the end of the old one drops every action of its members (FUN_004FFD55, 0x68C898:
// the unit's vtable +6Ch, 0x4947D4), a change of mode (unit action 2Ah) too. In the same update the new plan asks for the
// same mode, so FUN_004F7C58 makes the action anew: its time ([action+68h]) from 0 and its clip from the first frame. A
// cannon told again and again to go far never finished hitching up.
//
// keepModeChange: for the listed units the time gone is noted at every update of the action (0x4F6D1D). When an action
// made at once after it changes to the same tactic, it takes that time, and the clip that is still showing goes on
// (0x4F7D0E). Another tactic, or a pause in between, starts as in stock, and a mode button still does nothing until the
// change ends. What decides is simulation state only: the unit, the tactic, the time.
// Hooks: hooks/keepmodechange_hooks.asm, and the shared one of modechange.h.
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../modechange.h"
#include "../patch.h"
#include "../worldref.h"

extern "C" {
void UhcModeTimeHook();
}

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;
constexpr std::int32_t kPauseMs = 100;  // game time: an update is about 50 ms

struct Change {
  uhc::WorldRef world;
  std::int32_t to = -1;    // the tactic it changes to
  std::int32_t gone = 0;   // ms
  std::int32_t at = 0;     // game time of that update
};

std::vector<std::string> g_protos;
std::map<std::int32_t, Change> g_changes;  // by unit

using ShowFn = void(__thiscall*)(char* unit, std::int32_t animation, char* action);
const auto kShow = reinterpret_cast<ShowFn>(0x0048713C);
using LengthFn = float(__thiscall*)(const char* unit);  // of the clip the unit shows, s
const auto kLength = reinterpret_cast<LengthFn>(0x004939BD);

template <typename T>
T Field(const void* base, std::size_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

const char* World() {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  return game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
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

// A change of mode is about to show its clip, at its start: the ms it had gone when an order cut it off, -1 for a new one.
std::int32_t Gone(char* action) {
  const char* unit = Field<const char*>(action, 0x10);
  const char* world = World();
  if (world == nullptr || !Listed(unit)) {
    return -1;
  }
  const auto found = g_changes.find(Field<std::int32_t>(unit, 0x10));
  if (found == g_changes.end()) {
    return -1;
  }
  const Change& change = found->second;
  const std::int32_t pause = Field<std::int32_t>(world, 0x108) - change.at;
  return change.world != world || pause < 0 || pause > kPauseMs || change.to != Field<std::int32_t>(action, 0x64) ||
                 change.gone >= Field<std::int32_t>(action, 0x6C)
             ? -1
             : change.gone;
}

// 1: its clip is still showing. 2: it has been shown from there.
int Resume(char* action, std::int32_t gone) {
  char* unit = Field<char*>(action, 0x10);
  const std::int32_t length = Field<std::int32_t>(action, 0x6C), clip = Field<std::int32_t>(action, 0x70);
  *reinterpret_cast<std::int32_t*>(action + 0x68) = gone;
  static int told = 0;
  if (told < 20) {
    ++told;
    uhc::Log(L"keepModeChange: unit %d goes on with its change of mode, %d of %d ms gone", Field<std::int32_t>(unit, 0x10),
             gone, length);
  }
  char* visual = Field<char*>(unit, 0x60);
  const char* shown = visual == nullptr ? nullptr : Field<const char*>(visual, 0x00);
  if (shown != nullptr && Field<std::int32_t>(shown, 0x14) == clip) {
    return 1;
  }
  kShow(unit, clip, action);
  if (visual != nullptr) {
    *reinterpret_cast<float*>(visual + 0x08) = kLength(unit) * static_cast<float>(gone) / static_cast<float>(length);
  }
  return 2;
}

}  // namespace

// After the update has added its time.
extern "C" void __stdcall UhcNoteModeChange(const char* action) {
  const char* unit = Field<const char*>(action, 0x10);
  const char* world = World();
  if (world == nullptr || !Listed(unit)) {
    return;
  }
  const std::int32_t id = Field<std::int32_t>(unit, 0x10), gone = Field<std::int32_t>(action, 0x68);
  if (gone >= Field<std::int32_t>(action, 0x6C)) {
    g_changes.erase(id);
    return;
  }
  g_changes[id] = {world, Field<std::int32_t>(action, 0x64), gone, Field<std::int32_t>(world, 0x108)};
}

namespace uhc {

Outcome ApplyKeepModeChange(const Config& config) {
  const auto* entries = config.All("keepModeChange");
  if (entries == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const auto& line : *entries) {
    if (line.empty() || line.front().empty()) {
      Log(L"keepModeChange: expected <proto> [<proto> ...]");
      return Outcome::kFailed;
    }
    g_protos.insert(g_protos.end(), line.begin(), line.end());
  }
  if (!VerifyAll("keepModeChange", {&sites::kModeChangeTime}) ||
      !WriteJmp(sites::kModeChangeTime.va, reinterpret_cast<const void*>(&UhcModeTimeHook), 9) ||
      !SetModeChangeResume({&Gone, &Resume})) {
    return Outcome::kFailed;
  }
  for (const std::string& proto : g_protos) {
    Log(L"keepModeChange: %hs", proto.c_str());
  }
  return Outcome::kApplied;
}

}  // namespace uhc
