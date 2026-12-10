// A short text in the top-left corner of a command button, shared by every key that writes one (showButtonHotkeys'
// key on train and build buttons, researchLimit's uses left on research buttons): the three panels' per-button
// points and the button gadget's draw slot, written once, whichever of those keys are on.
//
// Which buttons: the command panel FUN_0046188E (normal and minimised UI), the native panel FUN_009ACAF4 and the
// trade route panel FUN_009B687E each set a button's click command and then its shift-click; between the two (EDI
// the button, hooks/buttoncorners_hooks.asm) the click is kept for the button.
//
// The drawing: a button gadget (type "button", vtable 0xB90A30) draws through its slot +10h, the gadget draw
// 0x443036 (its picture, then its text drawable [g+140h], then its children). The slot points here: the stock
// draw, then, for a button a key writes on, a text drawable of our own (one per button, made by the UI manager as
// the button makes its text) at the button's top-left corner [g+30h], [g+34h]. UI only.
#pragma once

#include <string>

namespace uhc {

// The text a key puts on a button, from its click command (`trainInSelectedByID(12, 1)`, `researchByID(...)`, ...;
// empty for a disabled button) and, in the command panel, the button's ID (`[esp+2Ch]` of the refresh: a tech
// button's tech ID | kTechButtonId, enabled or not; 0 in the native and trade route panels). Return false when the
// key writes nothing on that button. `rgb` holds white; the key may change it. `refresh` is set when a panel lays
// the button out (a key may log there).
constexpr unsigned kTechButtonId = 0x20000000;
using ButtonCornerText = bool (*)(const char* click, unsigned id, bool refresh, std::wstring* text, float* rgb);

// The first key whose function returns true writes the button. A key that is not `live` is asked when the panel lays
// the button out, and its text stays until the next layout; a `live` key is asked again on each draw of a button it
// took at the last layout (a count that changes between layouts). Writes the hooks the first time, after checking
// the stock bytes of the three button points, the draw slot and the gadget draw.
bool AddButtonCornerText(const char* feature, ButtonCornerText text, bool live);

}  // namespace uhc
