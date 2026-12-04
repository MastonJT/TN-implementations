// loadingScreenCount N: the loading screen picks one of N pictures, loading1024y0 to loading1024y<N-1>
// (stock 3). The pick at 0x538A37 is `rand() % 3` (`mov ecx,3` / `idiv ecx`, imm32 at 0x538A3E), and the
// index is then clamped to 0..2: `cmp esi,2` / `jg` (imm8 at 0x538A59) to the cold block 0x648D4C,
// `mov esi,2` (imm32 at 0x648D4D). The index fills the format string "loading1024y%ld" (0xBE0764).
// Each immediate is rewritten; no hook. The compare's immediate is a signed byte, hence at most 128.
#include <cstdint>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"

namespace uhc {

Outcome ApplyLoadingScreenCount(const Config& config) {
  if (!config.Has("loadingScreenCount")) {
    return Outcome::kNotConfigured;
  }
  const auto value = config.Int("loadingScreenCount");
  constexpr int kMax = 128;
  if (!value || *value < 1 || *value > kMax) {
    Log(L"loadingScreenCount: needs a number from 1 to %d (stock 3)", kMax);
    return Outcome::kFailed;
  }
  if (!VerifyAll("loadingScreenCount",
                 {&sites::kLoadingScreenModulo, &sites::kLoadingScreenClampCmp, &sites::kLoadingScreenClampMov})) {
    return Outcome::kFailed;
  }
  const auto last = static_cast<std::uint8_t>(*value - 1);
  if (!WriteDword(sites::kLoadingScreenModulo.va + 1, static_cast<std::uint32_t>(*value)) ||
      !WriteBytes(sites::kLoadingScreenClampCmp.va + 2, &last, 1) ||
      !WriteDword(sites::kLoadingScreenClampMov.va + 1, last)) {
    return Outcome::kFailed;
  }
  Log(L"loadingScreenCount: loading1024y0 to loading1024y%d (stock 3 pictures)", *value - 1);
  return Outcome::kApplied;
}

}  // namespace uhc
