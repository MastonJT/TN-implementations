// popCapBuildMessage <string ID>: a building that takes population and does not fit under the cap is refused with
// its own message, not with the build limit's.
//
// Stock: the build command's executor FUN_007D79D6 tests the build limit (0x7D7D48), then the population
// (0x7D7E65..0x7D7E89: used 0x45805C plus [proto+D8h] against the cap 0x4581A1). Both failures go to the same
// refusal at 0x7D7D50: string 17986 (cStringCannotBuildMore, "You cannot build another %s.") with the building's
// name. The key sends the second one there with the given string instead; its text takes the name as %s. It shows
// as the 2 s message in the middle of the screen, like "not enough resources", not as a chat line. The check itself,
// the sound and what follows are stock: only the owner's message changes.
// The hooks are in hooks/popcapbuildmsg_hooks.asm.
#include <cstdint>
#include <cstdlib>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"

extern "C" {
std::int32_t g_uhcPopCapBuildString = 17986;

void UhcPopCapBuildTestHook();
void UhcPopCapBuildStringHook();
void UhcPopCapBuildToastHook();
}

namespace uhc {

Outcome ApplyPopCapBuildMessage(const Config& config) {
  const Config::Args* args = config.First("popCapBuildMessage");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  char* end = nullptr;
  const long id = args->size() == 1 ? std::strtol((*args)[0].c_str(), &end, 10) : 0;
  if (id <= 0 || end == nullptr || *end != '\0') {
    Log(L"popCapBuildMessage: expected <string ID>, a text with one %%s for the building's name; feature not applied");
    return Outcome::kFailed;
  }
  if (!VerifyAll("popCapBuildMessage", {&sites::kBuildRefusalText, &sites::kBuildPopTest})) {
    return Outcome::kFailed;
  }
  g_uhcPopCapBuildString = static_cast<std::int32_t>(id);
  // push 4642h at 0x7D7D72 (5 bytes); jg 7D7D50h at 0x7D7E89 (6 bytes);
  // mov ecx,[0C66234h] at 0x7D7DB4 (6 bytes)
  if (!WriteJmp(0x007D7D72, reinterpret_cast<const void*>(&UhcPopCapBuildStringHook), 5) ||
      !WriteJmp(0x007D7E89, reinterpret_cast<const void*>(&UhcPopCapBuildTestHook), 6) ||
      !WriteJmp(0x007D7DB4, reinterpret_cast<const void*>(&UhcPopCapBuildToastHook), 6)) {
    return Outcome::kFailed;
  }
  Log(L"popCapBuildMessage: a building with no population room is refused with string %d (message only)",
      static_cast<int>(id));
  return Outcome::kApplied;
}

}  // namespace uhc
