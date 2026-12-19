// A short text in the top-left corner of a command button, shared by every key that writes one (showButtonHotkeys'
// key on train, build and unit mode buttons, researchLimit's uses left on research buttons), and an icon in its top-right
// corner (nextBuildFree's free build): the per-button points of the three panels and of the unit modes, and the button
// gadget's draw slot, written once, whichever of those keys are on.
//
// Which buttons: the command panel FUN_0046188E (normal and minimised UI), the native panel FUN_009ACAF4 and the
// trade route panel FUN_009B687E each set a button's click command and then its shift-click; between the two (EDI
// the button, hooks/buttoncorners_hooks.asm) the click is kept for the button. The modes of the selected units (limber,
// bombard) are laid out by another function on buttons of the command panel's own grid, so it has its point too: without
// it, a mode's button kept the text of the train or build button that the same gadget showed before.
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
// button's tech ID | kTechButtonId, enabled or not; 0 in the native and trade route panels and for a unit mode). A unit
// mode's click is given as `squadMode(<mode>`, also for the mode in use, whose own click command is empty. Return false
// when the key writes nothing on that button. `rgb` holds white; the key may change it. `refresh` is set when a panel lays
// the button out (a key may log there).
constexpr unsigned kTechButtonId = 0x20000000;
using ButtonCornerText = bool (*)(const char* click, unsigned id, bool refresh, std::wstring* text, float* rgb);

// Which corner a key writes. Each corner has its own keys and its own text: a top-right icon does not hide the
// top-left hotkey.
enum class ButtonCorner {
  kTopLeft,   // `text` is shown as written, in white unless the key changes `rgb`
  kTopRight,  // `text` is a texture path (as ui\uhc\freebuild\free_wood): a square icon, 18 px on a 43 px button
};

// The first key of that corner whose function returns true writes the button. A key that is not `live` is asked
// when the panel lays the button out, and its text stays until the next layout; a `live` key is asked again on each
// draw of a button it took at the last layout (a count that changes between layouts). Writes the hooks the first
// time, after checking the stock bytes of the four button points, the draw slot and the gadget draw.
bool AddButtonCornerText(const char* feature, ButtonCornerText text, bool live,
                         ButtonCorner corner = ButtonCorner::kTopLeft);

}  // namespace uhc
