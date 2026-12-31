// perfHomeCitySpeed [factor]: for tests only (docs/performance.md, "Benchmark harness"). A home city opened outside a
// match runs faster, so a script can wait for a whole round of its traffic in less time.
//
// Every frame the game's clock update 0x405F17 reads timeGetTime once and keeps it at [game+188h] (milliseconds) and the
// frame's length at [game+1A0h] (seconds). The home city's scripts wait on the first and its people, vehicles and
// clips move by the second, so the time that passes is multiplied where it is read. Outside the home city's screen, and
// whenever a world exists, it passes unchanged: a match keeps its own clock.
//
// The factor can be changed while the game runs, through perfExecFile: homeCitySpeed(8), and homeCitySpeed(1) to film.
#include <windows.h>

#include <cstdint>
#include <cstdlib>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"

namespace uhc {
namespace {

constexpr std::uint32_t kGame = 0x00C66234;      // [+13Ch]: the world
constexpr std::uint32_t kModes = 0x00C66244;     // [+60h]: the mode stack, {[+2Ch] data, [+30h] count}; [mode+0Ch]: its ID
constexpr std::uint32_t kHomeCityMode = 0x36;
constexpr float kMaxFactor = 50.0f;

bool g_applied = false;
float g_factor = 1.0f;
bool g_started = false;
std::uint32_t g_real = 0;    // the last timeGetTime
std::uint32_t g_clock = 0;   // the last time handed to the game
double g_rest = 0.0;         // the part of a millisecond not handed out yet

std::uint32_t Read(std::uint32_t address) { return *reinterpret_cast<const std::uint32_t*>(address); }

bool HomeCityWithNoWorld() {
  const std::uint32_t game = Read(kGame), modes = Read(kModes);
  if (game == 0 || modes == 0 || Read(game + 0x13C) != 0) {
    return false;
  }
  const std::uint32_t stack = Read(modes + 0x60);
  if (stack == 0) {
    return false;
  }
  const std::uint32_t data = Read(stack + 0x2C), count = Read(stack + 0x30);
  if (data == 0 || count == 0 || count > 64) {
    return false;
  }
  const std::uint32_t top = Read(data + 4 * (count - 1));
  return top != 0 && Read(top + 0x0C) == kHomeCityMode;
}

float Clamp(float factor) { return factor >= 1.0f && factor <= kMaxFactor ? factor : 1.0f; }

}  // namespace

extern "C" {

// The game's clock for this frame, from timeGetTime's.
std::uint32_t __stdcall UhcHomeCityClock(std::uint32_t now) {
  if (!g_started) {
    g_started = true;
    g_real = g_clock = now;
    return now;
  }
  const std::uint32_t passed = now - g_real;
  g_real = now;
  if (g_factor == 1.0f || !HomeCityWithNoWorld()) {
    g_clock += passed;
    return g_clock;
  }
  const double scaled = passed * static_cast<double>(g_factor) + g_rest;
  const auto whole = static_cast<std::uint32_t>(scaled);
  g_rest = scaled - whole;
  g_clock += whole;
  return g_clock;
}

void UhcHomeCityClockHook();

}  // extern "C"

bool SetHomeCitySpeed(float factor) {
  if (!g_applied) {
    return false;
  }
  g_factor = Clamp(factor);
  return true;
}

Outcome ApplyHomeCitySpeed(const Config& config) {
  const auto* args = config.First("perfHomeCitySpeed");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  if (!VerifyAll("perfHomeCitySpeed", {&sites::kGameClockUpdate})) {
    return Outcome::kFailed;
  }
  if (!args->empty()) {
    g_factor = Clamp(static_cast<float>(std::atof((*args)[0].c_str())));
  }
  if (!WriteJmp(sites::kGameClockUpdate.va, reinterpret_cast<const void*>(&UhcHomeCityClockHook), 7)) {
    return Outcome::kFailed;
  }
  g_applied = true;
  Log(L"perfHomeCitySpeed: a home city outside a match runs at %.1f times its speed", static_cast<double>(g_factor));
  return Outcome::kApplied;
}

}  // namespace uhc
