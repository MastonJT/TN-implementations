// wheelScrollsText [rows] [log]: the mouse wheel scrolls the text under the cursor.
//
// A `formatText` gadget with textScrollBar has a bar that can be clicked and dragged, but no wheel: the UI turns a wheel step
// into a scroll event (0x6D0C3E) for lists and edit boxes only, and the text has no reader for it.
//
// The hook stands where the UI receives a wheel step, before it looks for a reader. When the cursor is over a text whose bar
// is in use (the text does not fit), the bar moves by `rows` rows per step (default 3) and the step ends there; any other
// step goes on as in the stock game (the camera's zoom, a list). The bar's position is the one a drag writes, and its own
// "value changed" function moves the text. Display only.
#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <string>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../uigadgets.h"

namespace {

constexpr std::uint32_t kFormatText = 0x00B889A0;   // the two vtables of the formatText gadgets
constexpr std::uint32_t kFormatText2 = 0x00B90ED0;
constexpr std::size_t kParent = 0x14;     // any gadget: its parent's handle
constexpr std::size_t kHover = 0x84;      // the gadget manager: the handle of the gadget under the cursor
constexpr std::size_t kTextBar = 0x158;   // formatText: the handle of its scroll bar
constexpr std::size_t kPosition = 0x13C;  // slider: the position, 0 to 1
constexpr std::size_t kMaximum = 0x140;
constexpr std::size_t kMinimum = 0x144;
constexpr std::size_t kValueChanged = 0x1C;  // slider vtable: the position changed, what the drag calls
constexpr std::size_t kSteps = 0x20;         // the wheel event: 120 per step, up positive
constexpr int kMaxParents = 8;

int g_rows = 3;
bool g_log = false;

template <typename T>
T& At(void* base, std::size_t offset) {
  return *reinterpret_cast<T*>(static_cast<char*>(base) + offset);
}

// The scroll bar of the text under the cursor, or null.
void* BarUnderCursor() {
  void* manager = uhc::ui::Manager();
  if (manager == nullptr) {
    return nullptr;
  }
  void* gadget = uhc::ui::Gadget(At<std::int32_t>(manager, kHover), uhc::ui::kAnyGadget);
  for (int i = 0; gadget != nullptr && i < kMaxParents; ++i) {
    const std::uint32_t type = At<std::uint32_t>(gadget, 0);
    if (type == kFormatText || type == kFormatText2) {
      return uhc::ui::Gadget(At<std::int32_t>(gadget, kTextBar), uhc::ui::kAnyGadget);
    }
    gadget = uhc::ui::Gadget(At<std::int32_t>(gadget, kParent), uhc::ui::kAnyGadget);
  }
  return nullptr;
}

}  // namespace

extern "C" {

// True when the step moved a text: the UI does nothing more with it.
bool __stdcall UhcWheelScrollsText(void* event) {
  void* bar = BarUnderCursor();
  if (g_log) {
    void* manager = uhc::ui::Manager();
    void* hover = manager == nullptr ? nullptr : uhc::ui::Gadget(At<std::int32_t>(manager, kHover), 0);
    uhc::Log(L"wheelScrollsText: step %d, cursor over a gadget of class %08X, bar %ls", At<std::int32_t>(event, kSteps),
             hover == nullptr ? 0 : At<std::uint32_t>(hover, 0), bar == nullptr ? L"none" : L"found");
  }
  if (bar == nullptr || uhc::ui::ShownState(uhc::ui::HandleOf(bar)) != 1) {
    return false;
  }
  const float range = At<float>(bar, kMaximum) - At<float>(bar, kMinimum);
  if (!(range > 0.0f)) {
    return false;
  }
  const float steps = static_cast<float>(At<std::int32_t>(event, kSteps)) / 120.0f;
  float& position = At<float>(bar, kPosition);
  const float before = position;
  position = std::clamp(before - steps * static_cast<float>(g_rows) / range, 0.0f, 1.0f);
  if (g_log) {
    uhc::Log(L"wheelScrollsText: range %.2f, position %.4f to %.4f", range, before, position);
  }
  if (position != before) {
    using ValueChangedFn = void(__thiscall*)(void* slider);
    reinterpret_cast<ValueChangedFn>(*reinterpret_cast<std::uint32_t*>(At<char*>(bar, 0) + kValueChanged))(bar);
  }
  return true;
}

void UhcWheelTextHook();

}  // extern "C"

namespace uhc {

Outcome ApplyWheelScrollsText(const Config& config) {
  const char* key = "wheelScrollsText";
  const Config::Args* args = config.First(key);
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    char* end = nullptr;
    const long rows = std::strtol(arg.c_str(), &end, 10);
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else if (!arg.empty() && *end == '\0' && rows >= 1 && rows <= 20) {
      g_rows = static_cast<int>(rows);
    } else {
      Log(L"%hs: unexpected argument %hs (expected: [rows 1-20] [log]); feature not applied", key, arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!ui::VerifyUiGadgets(key) || !ui::VerifyUiShow(key) ||
      !VerifyAll(key, {&sites::kWheelEvent, &sites::kWheelEventEnd, &sites::kUiHover, &sites::kTextBarMade,
                       &sites::kSliderWheelStep, &sites::kSliderChangedSlot, &sites::kSliderChangedSlot2})) {
    return Outcome::kFailed;
  }
  if (!WriteJmp(0x006D0C3E, reinterpret_cast<const void*>(&UhcWheelTextHook), 6)) {
    return Outcome::kFailed;
  }
  Log(L"%hs: %d rows per wheel step", key, g_rows);
  return Outcome::kApplied;
}

}  // namespace uhc
