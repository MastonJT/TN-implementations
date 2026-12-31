// landBroadside: a land unit fires broadsides, like a ship.
//
// A BroadsideAttack action (protoaction type 29h) turns its unit to put the target abeam and fires the cannons of
// that side, one projectile per MuzzleR or MuzzleL attach point of the model. Its set-up, FUN_0050339A, gives
// those points their firing slots only when the owner's proto is a Ship (abstract bit 1, the raw bit test 0x44CAC4
// at 0x5033C2); any other owner leaves with no slot (jne 50353Ch at 0x5033C9), so its action never fires. The turn
// and the fire step (0x4C1020, FUN_004C1290) do not test the type. With the key, the set-up runs for every owner, so
// a wagon whose model has muzzle points (bones bone_muzzler01.. / bone_muzzlel01.., named in its animation file with
// <definebone>) fires from its sides. broadsideBothSides, broadsideArc, broadsideSoundSet and broadsideMuzzleLimit
// read the same action and work on it as on a ship's. The hook is in hooks/landbroadside_hooks.asm.
#include <cstdint>
#include <cstring>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"

namespace {

constexpr int kMaxLogLines = 200;

bool g_log = false;
int g_logLines = 0;

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

}  // namespace

extern "C" {
void UhcLandBroadsideHook();

// Called by the hook for an action whose owner is not a ship, before its firing slots are set up. Logs only.
void __stdcall UhcLandBroadsideSetup(const char* action) {
  if (!g_log || g_logLines > kMaxLogLines) {
    return;
  }
  if (++g_logLines > kMaxLogLines) {
    uhc::Log(L"landBroadside: %d set-ups logged; the next ones are not", kMaxLogLines);
    return;
  }
  const char* unit = Field<const char*>(action, 0x10);
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  uhc::Log(L"landBroadside: unit %d (%hs), not a ship, gets the firing slots of its broadside",
           unit == nullptr ? -1 : Field<std::int32_t>(unit, 0x10), name == nullptr ? "?" : name);
}
}

namespace uhc {

Outcome ApplyLandBroadside(const Config& config) {
  const auto* lines = config.All("landBroadside");
  if (lines == nullptr) {
    return Outcome::kNotConfigured;
  }
  if (lines->size() != 1) {
    Log(L"landBroadside: %u lines, expected one; feature not applied", static_cast<unsigned>(lines->size()));
    return Outcome::kFailed;
  }
  for (const auto& arg : lines->front()) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else {
      Log(L"landBroadside: unexpected argument %hs (expected: [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll("landBroadside", {&sites::kBroadsideShipTest})) {
    return Outcome::kFailed;
  }
  if (!WriteJmp(sites::kBroadsideShipTest.va, reinterpret_cast<const void*>(&UhcLandBroadsideHook),
                sites::kBroadsideShipTest.size)) {
    return Outcome::kFailed;
  }
  Log(L"landBroadside: a BroadsideAttack action fires from the muzzle points of any unit, not only a ship's%ls "
      L"(every player needs the same line)",
      g_log ? L", every land unit's set-up logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
