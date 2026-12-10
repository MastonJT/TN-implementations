#include "buttoncorners.h"

#include <windows.h>

#include <cstdint>
#include <cstring>
#include <unordered_map>

#include "generated/sites.h"
#include "log.h"
#include "patch.h"

namespace {

constexpr std::uint32_t kUiGlobal = 0x00C66244;    // [ui+44h] the gadget manager
constexpr std::uint32_t kFontGlobal = 0x00C66044;  // [x]+8DECh the font manager
constexpr std::uint32_t kStockDraw = 0x00443036;
constexpr std::size_t kMaxTexts = 4;

using DrawFn = void(__fastcall*)(char* gadget, void* unusedEdx);
using StringNewFn = void*(__fastcall*)(void* text, void* unusedEdx, const wchar_t* wide);
using StringFreeFn = void(__fastcall*)(void* text);
using SetTextFn = void(__fastcall*)(void* drawable, void* unusedEdx, void* text);
using SetColourFn = void(__fastcall*)(void* drawable, void* unusedEdx, const float* rgb);
using FontFn = void*(__fastcall*)(void* fonts, void* unusedEdx, void* name, std::int32_t size);
// Virtual calls (thiscall through the vtable), as fastcall with an unused EDX.
using MakeFn = void*(__fastcall*)(void* manager, void* unusedEdx, std::int32_t kind);
using FlagFn = void(__fastcall*)(void* drawable, void* unusedEdx, std::int32_t flag);
using SizeFn = void(__fastcall*)(void* drawable, void* unusedEdx, const std::int32_t* size);
using PlaceFn = void(__fastcall*)(void* drawable, void* unusedEdx, const std::int32_t* point, std::int32_t layer,
                                  std::int32_t zero);

const auto kDraw = reinterpret_cast<DrawFn>(kStockDraw);
const auto kStringNew = reinterpret_cast<StringNewFn>(0x00401A12);
const auto kStringFree = reinterpret_cast<StringFreeFn>(0x004010CA);
const auto kSetText = reinterpret_cast<SetTextFn>(0x00593DA0);
const auto kSetColour = reinterpret_cast<SetColourFn>(0x005BF372);
const auto kFont = reinterpret_cast<FontFn>(0x0058EBA5);

template <typename T>
T Field(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

template <typename Fn>
Fn Virtual(const void* object, std::uint32_t slot) {
  return reinterpret_cast<Fn>(Field<void*>(Field<const void*>(object, 0), slot));
}

struct Source {
  const char* feature;
  uhc::ButtonCornerText text;
  bool live;
};

struct Button {
  std::int32_t handle = 0;    // [gadget+0Ch] at the last layout: a new gadget at the same address differs
  int source = -1;            // the key that took the button at its last layout, -1 none
  char click[256] = {};       // the click command of that layout (a live key reads it again)
  unsigned id = 0;            // and the button's ID
  std::wstring text;          // the text to show; empty: none
  float rgb[3] = {1.0f, 1.0f, 1.0f};
  void* drawable = nullptr;   // ours, made on the first draw
  std::wstring shown;         // the text the drawable holds
  float shownRgb[3] = {-1.0f, -1.0f, -1.0f};
};

Source g_sources[kMaxTexts] = {};
std::size_t g_count = 0;
bool g_installed = false;
std::unordered_map<const char*, Button> g_buttons;  // by gadget; the game's main thread only
bool g_loggedDraw = false;
const wchar_t* const kFontName = L"Arial Outlined";
constexpr std::int32_t kFontSize = 12;
void* g_font = nullptr;  // the font the drawables use (null: the drawable's own)
bool g_fontLooked = false;

void* Manager() {
  const char* ui = *reinterpret_cast<const char* const*>(kUiGlobal);
  return ui == nullptr ? nullptr : Field<void*>(ui, 0x44);
}

void* Font() {
  if (!g_fontLooked) {
    g_fontLooked = true;
    const char* fonts = *reinterpret_cast<const char* const*>(kFontGlobal);
    if (fonts != nullptr) {
      void* name = nullptr;
      kStringNew(&name, nullptr, kFontName);
      g_font = kFont(const_cast<char*>(fonts) + 0x8DEC, nullptr, &name, kFontSize);
      kStringFree(&name);
    }
    uhc::Log(L"button corners: font %ls %d: %ls", kFontName, kFontSize,
             g_font != nullptr ? L"found" : L"not found, the drawable's own font");
  }
  return g_font;
}

void Show(char* gadget, Button& button) {
  void* manager = Manager();
  if (manager == nullptr) {
    return;
  }
  if (button.drawable == nullptr) {
    button.drawable = Virtual<MakeFn>(manager, 0x14)(manager, nullptr, 1);
    if (button.drawable == nullptr) {
      return;
    }
    void* font = Font();
    if (font != nullptr) {
      *reinterpret_cast<void**>(static_cast<char*>(button.drawable) + 0x6C) = font;
    }
    for (const std::int32_t flag : {0x06, 0x07, 0x0C, 0x0D, 0x23, 0x24}) {
      Virtual<FlagFn>(button.drawable, 0x2C)(button.drawable, nullptr, flag);  // no centring, no wrap
    }
    button.shown.clear();
    button.shownRgb[0] = -1.0f;
  }
  if (std::memcmp(button.shownRgb, button.rgb, sizeof(button.rgb)) != 0) {
    kSetColour(button.drawable, nullptr, button.rgb);
    std::memcpy(button.shownRgb, button.rgb, sizeof(button.rgb));
  }
  const std::int32_t x0 = Field<std::int32_t>(gadget, 0x30);
  const std::int32_t y0 = Field<std::int32_t>(gadget, 0x34);
  const std::int32_t width = Field<std::int32_t>(gadget, 0x40) - x0;
  const std::int32_t height = Field<std::int32_t>(gadget, 0x44) - y0;
  if (button.shown != button.text) {
    // The drawable centres its text in its size, so the size is the text's own box: on a 58 x 43 px button
    // (1920 x 1080) about 10 px per character and 16 px high, placed 3 px from the left and 1 px from the top so that
    // a letter sits where showButtonHotkeys' approved mock-up has it (5 and 3 px in).
    const std::int32_t boxWidth = (height * 10 * static_cast<std::int32_t>(button.text.size()) + height * 4 + 21) / 43;
    const std::int32_t boxHeight = (height * 16 + 21) / 43;
    void* text = nullptr;
    kStringNew(&text, nullptr, button.text.c_str());
    kSetText(button.drawable, nullptr, &text);
    kStringFree(&text);
    button.shown = button.text;
    const std::int32_t size[3] = {boxWidth, boxHeight, 0};
    Virtual<SizeFn>(button.drawable, 0x10)(button.drawable, nullptr, size);
  }
  const std::int32_t point[3] = {x0 + (width * 3 + 29) / 58, y0 + (height + 21) / 43, 0};
  Virtual<PlaceFn>(button.drawable, 0x18)(button.drawable, nullptr, point, Field<std::int32_t>(gadget, 0x110), 0);
}

// Asks the keys in order; the first that takes the button gives its text. -1: none took it.
int Ask(const char* click, unsigned id, bool refresh, std::wstring* text, float* rgb, int only = -1) {
  for (std::size_t i = 0; i < g_count; ++i) {
    if (only >= 0 && static_cast<int>(i) != only) {
      continue;
    }
    text->clear();
    rgb[0] = rgb[1] = rgb[2] = 1.0f;
    if (g_sources[i].text(click, id, refresh, text, rgb)) {
      return static_cast<int>(i);
    }
  }
  return -1;
}

}  // namespace

// From the three panel hooks, with the button, its click command and its ID (0 where the panel gives none).
extern "C" void __stdcall UhcCornerButton(const char* gadget, const char* click, unsigned id) {
  if (gadget == nullptr || click == nullptr) {
    return;
  }
  std::wstring text;
  float rgb[3];
  const int source = Ask(click, id, true, &text, rgb);
  auto found = g_buttons.find(gadget);
  if (source < 0) {
    if (found != g_buttons.end()) {
      found->second.source = -1;
      found->second.text.clear();
    }
    return;
  }
  Button& button = found != g_buttons.end() ? found->second : g_buttons[gadget];
  const std::int32_t handle = Field<std::int32_t>(gadget, 0x0C);
  if (button.handle != handle) {
    button.handle = handle;
    button.drawable = nullptr;  // a gadget of a rebuilt panel: the old drawable went with the old UI
    button.shown.clear();
  }
  button.source = source;
  strncpy_s(button.click, click, _TRUNCATE);
  button.id = id;
  button.text = std::move(text);
  std::memcpy(button.rgb, rgb, sizeof(rgb));
}

// The button vtable's slot +10h: thiscall(gadget), no arguments.
extern "C" void __fastcall UhcCornerDraw(char* gadget, void* unusedEdx) {
  kDraw(gadget, unusedEdx);
  if (g_buttons.empty() || (Field<std::uint8_t>(gadget, 0xA4) & 2) == 0) {
    return;
  }
  const auto found = g_buttons.find(gadget);
  if (found == g_buttons.end() || found->second.source < 0 ||
      found->second.handle != Field<std::int32_t>(gadget, 0x0C)) {
    return;
  }
  Button& button = found->second;
  if (g_sources[button.source].live) {
    std::wstring text;
    float rgb[3];
    if (Ask(button.click, button.id, false, &text, rgb, button.source) < 0) {
      return;
    }
    button.text = std::move(text);
    std::memcpy(button.rgb, rgb, sizeof(rgb));
  }
  if (button.text.empty()) {
    return;
  }
  if (!g_loggedDraw) {
    g_loggedDraw = true;
    uhc::Log(L"hook reached: button corners draw (vtable 0xB90A30 +10h)");
  }
  Show(gadget, button);
}

extern "C" void UhcCornerCmdHook();
extern "C" void UhcCornerNativeHook();
extern "C" void UhcCornerRouteHook();

namespace uhc {

bool AddButtonCornerText(const char* feature, ButtonCornerText text, bool live) {
  if (g_count == kMaxTexts) {
    Log(L"%hs: no room for another button corner text", feature);
    return false;
  }
  if (!g_installed) {
    if (!VerifyAll(feature, {&sites::kHotkeyCmdButton, &sites::kHotkeyNativeButton, &sites::kHotkeyRouteButton,
                             &sites::kHotkeyButtonDrawSlot, &sites::kHotkeyGadgetDraw, &sites::kBStringFromWide,
                             &sites::kBStringFree}) ||
        !WriteDword(sites::kHotkeyButtonDrawSlot.va,
                    static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&UhcCornerDraw))) ||
        !WriteJmp(sites::kHotkeyCmdButton.va + 0x0F, reinterpret_cast<const void*>(&UhcCornerCmdHook), 7) ||
        !WriteJmp(sites::kHotkeyNativeButton.va + 0x0F, reinterpret_cast<const void*>(&UhcCornerNativeHook), 7) ||
        !WriteJmp(sites::kHotkeyRouteButton.va + 0x0F, reinterpret_cast<const void*>(&UhcCornerRouteHook), 7)) {
      return false;
    }
    g_installed = true;
  }
  g_sources[g_count++] = {feature, text, live};
  return true;
}

}  // namespace uhc
