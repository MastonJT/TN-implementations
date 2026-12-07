// The civ a home city rollover is built for (rolloverciv.h): the C++ side of the thunks in
// hooks/rolloverciv_hooks.asm.
#include "rolloverciv.h"

#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

#include "generated/sites.h"
#include "log.h"
#include "patch.h"

namespace {

constexpr std::uint32_t kHcCiv = 0x30;  // the home city's civ ID, from its file's <Civ> (0x62F02C)

// The rollovers being built (the UI thread only): each one's caller's return address and the civ before it, so a
// builder inside another gives back the outer one's civ. g_civ is -1 outside them.
struct Frame {
  std::uint32_t returnAddress;
  std::int32_t civBefore;
};
std::vector<Frame> g_frames;
std::int32_t g_civ = -1;
DWORD g_thread = 0;
bool g_log = false;
int g_logLines = 0;  // the log notes the first 100 outer rollovers
int g_installed = 0;  // 0 not yet, 1 hooked, -1 refused

}  // namespace

// The thunks of hooks/rolloverciv_hooks.asm, around each call of a builder. Enter keeps the caller's return address
// (the thunk drops it from the stack) and sets the home city's civ; Leave restores the civ and gives the return
// address back. They must pair, so they take no lock: the civ is read only on the thread that set it.
extern "C" void __stdcall UhcRolloverCivEnter(std::uint32_t returnAddress, const char* homeCity) {
  const DWORD thread = GetCurrentThreadId();
  const std::int32_t before = (g_frames.empty() || g_thread != thread) ? -1 : g_civ;
  g_frames.push_back({returnAddress, before});
  g_thread = thread;
  g_civ = homeCity == nullptr ? -1 : *reinterpret_cast<const std::int32_t*>(homeCity + kHcCiv);
  if (g_log && g_frames.size() == 1 && g_logLines < 100) {
    ++g_logLines;
    uhc::Log(L"rollover civ: a rollover for the home city of civ %d (called from 0x%08X)", g_civ, returnAddress);
  }
}

extern "C" std::uint32_t __stdcall UhcRolloverCivLeave() {
  if (g_frames.empty()) {
    uhc::Log(L"rollover civ: a rollover left without an entry");  // cannot happen: the thunks pair
    TerminateProcess(GetCurrentProcess(), 3);
  }
  const Frame frame = g_frames.back();
  g_frames.pop_back();
  g_civ = frame.civBefore;
  return frame.returnAddress;
}

extern "C" void UhcRolloverCivCard();
extern "C" void UhcRolloverCivCardTree();
extern "C" void UhcRolloverCivHcTech();

namespace uhc {

bool InstallRolloverCiv(const char* feature, bool log) {
  g_log = g_log || log;
  if (g_installed != 0) {
    return g_installed > 0;
  }
  struct Call {
    const Site* site;
    const void* thunk;
  };
  const Call calls[] = {
      {&sites::kCivTextCardDeckBuilder, reinterpret_cast<const void*>(&UhcRolloverCivCard)},
      {&sites::kCivTextCardShipPanel, reinterpret_cast<const void*>(&UhcRolloverCivCard)},
      {&sites::kCivTextCardDeckDialog, reinterpret_cast<const void*>(&UhcRolloverCivCard)},
      {&sites::kCivTextCardTree, reinterpret_cast<const void*>(&UhcRolloverCivCardTree)},
      {&sites::kRolloverCivHcTechBuy, reinterpret_cast<const void*>(&UhcRolloverCivHcTech)},
      {&sites::kRolloverCivHcTechQueue, reinterpret_cast<const void*>(&UhcRolloverCivHcTech)},
  };
  std::string name = std::string(feature) + " (rollover civ)";
  if (!VerifyAll(name.c_str(), {calls[0].site, calls[1].site, calls[2].site, calls[3].site, calls[4].site,
                                calls[5].site})) {
    g_installed = -1;
    return false;
  }
  for (const Call& call : calls) {
    if (!WriteCall(call.site->va, call.thunk)) {
      g_installed = -1;  // WriteCall logs it; the calls written before stay valid
      return false;
    }
  }
  g_installed = 1;
  return true;
}

std::int32_t RolloverHomeCityCiv() {
  return (g_civ >= 0 && GetCurrentThreadId() == g_thread) ? g_civ : -1;
}

}  // namespace uhc
