// matchPortraitFix: a player with no avatar shows the civ's portrait in the match's chat.
//
// The chat line of a human player draws the texture [player+0DCh] (0x644ADA) and, when that is -1, the small portrait of
// the player's civ, [civ+0D0h] (0x644B06). An AI's line takes its personality's picture before either (0x644A90).
//
// When a match starts, FUN_0070904B (and FUN_0070A488, its multiplayer twin) read each player's AvatarID setting and
// look it up in the avatar table (0x7A77EF). Only the online service ever wrote that setting, and the lookup of an
// empty name returns the table's first entry, so every player gets the same picture, the monk of avatarY52, and the
// civ's portrait is never reached.
//
// The two calls of the lookup (0x7097DF and 0x70AA43) go through a function that answers "no avatar" for an empty name:
// the callers then leave [player+0DCh] at -1 and the path [player+0D8h] empty, and the chat draws the civ's portrait. A
// saved game keeps that path, so the loaded game does the same; a game saved without the key keeps the stock picture.
//
// The chat draws the picture at its texture's own size. The avatars are 64 x 64 and a civ's portrait may be larger, so
// a hook at 0x644B6C caps the size at 64.
#include <windows.h>

#include <cstdint>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"

namespace uhc {
namespace {

using LookupFn = void*(__thiscall*)(void* table, const wchar_t* const* name);
const auto kLookup = reinterpret_cast<LookupFn>(0x007A77EF);

constexpr std::uint32_t kLookupCallA = 0x007097DF;
constexpr std::uint32_t kLookupCallB = 0x0070AA43;

bool g_logged = false;

}  // namespace

extern "C" {

void* __fastcall UhcMatchPortraitLookup(void* table, void*, const wchar_t* const* name) {
  if (name != nullptr && *name != nullptr && **name != L'\0') {
    return kLookup(table, name);
  }
  if (!g_logged) {
    g_logged = true;
    Log(L"hook reached: matchPortraitFix: a player with no avatar shows the civ's portrait");
  }
  return nullptr;
}

void UhcMatchPortraitSizeHook();

}  // extern "C"

Outcome ApplyMatchPortraitFix(const Config& config) {
  if (config.First("matchPortraitFix") == nullptr) {
    return Outcome::kNotConfigured;
  }
  if (!VerifyAll("matchPortraitFix", {&sites::kMatchPortraitCallA, &sites::kMatchPortraitCallB,
                                      &sites::kMatchPortraitLookup, &sites::kMatchPortraitChat,
                                      &sites::kMatchPortraitSize})) {
    return Outcome::kFailed;
  }
  if (!WriteCall(kLookupCallA, reinterpret_cast<const void*>(&UhcMatchPortraitLookup)) ||
      !WriteCall(kLookupCallB, reinterpret_cast<const void*>(&UhcMatchPortraitLookup)) ||
      !WriteJmp(sites::kMatchPortraitSize.va, reinterpret_cast<const void*>(&UhcMatchPortraitSizeHook), 8)) {
    return Outcome::kFailed;
  }
  return Outcome::kApplied;
}

}  // namespace uhc
