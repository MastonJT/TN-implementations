// The civ a rollover is built for, for keys that change a rollover's text by civ (civSpecificTechText, perCivEffects).
//
// Three builders take a home city as their second argument and build a rollover for it: the card rollover
// FUN_007103CE (Build a Deck 0x9A0714, the shipment panel 0x9A61B7, the deck dialog 0x9A7A1E), the card tree
// rollover FUN_00710991 (View All Cards 0x9A23EF) and the home city tech rollover FUN_00710239 (the purchase dialog,
// through 0x710F96 at 0x710FC4; the selection panel's shipment queue 0x69C4DF). Those six calls, the only ones, go
// through thunks (hooks/rolloverciv_hooks.asm) that keep the home city's civ [hc+30h] while the builder runs: the
// local player's own, an enemy's when their deck is inspected, and the one shown in the menus, where there is no
// player.
#pragma once

#include <cstdint>

namespace uhc {

// Points the six calls at the thunks, once for every key that asks. False when a site is not stock (another DLL
// wrote it; logged with `feature`): the key then works without the home city's civ. `log` logs each outer rollover.
bool InstallRolloverCiv(const char* feature, bool log);

// The civ of the home city whose rollover is being built on this thread, or -1 outside those builders (or when no
// key installed them).
std::int32_t RolloverHomeCityCiv();

}  // namespace uhc
