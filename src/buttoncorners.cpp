#include "buttoncorners.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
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
// The font manager's fonts by their full name, 1-based, 0 for none; and a new one from a name and its values.
using FontFindFn = std::int32_t(__fastcall*)(void* fonts, void* unusedEdx, void* name);
using FontAddFn = std::int32_t(__fastcall*)(void* fonts, void* unusedEdx, void* name, const void* values);
// Virtual calls (thiscall through the vtable), as fastcall with an unused EDX.
using MakeFn = void*(__fastcall*)(void* manager, void* unusedEdx, std::int32_t kind);
using FlagFn = void(__fastcall*)(void* drawable, void* unusedEdx, std::int32_t flag);
using SizeFn = void(__fastcall*)(void* drawable, void* unusedEdx, const std::int32_t* size);
using PlaceFn = void(__fastcall*)(void* drawable, void* unusedEdx, const std::int32_t* point, std::int32_t layer,
                                  std::int32_t zero);
// The UI drawable's texture by path (vtable 0xB988B0 +7Ch = 0x638883, thiscall(drawable, BString* path, int), the call
// a gadget's `background` makes): loads the texture and keeps the drawable's coordinates.
using TexturePathFn = void(__fastcall*)(void* drawable, void* unusedEdx, void* path, std::int32_t arg);

const auto kDraw = reinterpret_cast<DrawFn>(kStockDraw);
const auto kStringNew = reinterpret_cast<StringNewFn>(0x00401A12);
const auto kStringFree = reinterpret_cast<StringFreeFn>(0x004010CA);
const auto kSetText = reinterpret_cast<SetTextFn>(0x00593DA0);
const auto kSetColour = reinterpret_cast<SetColourFn>(0x005BF372);
const auto kFont = reinterpret_cast<FontFn>(0x0058EBA5);
const auto kFontFind = reinterpret_cast<FontFindFn>(0x0058EB1F);
const auto kFontAdd = reinterpret_cast<FontAddFn>(0x00544811);

template <typename T>
T Field(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

template <typename Fn>
Fn Virtual(const void* object, std::uint32_t slot) {
  return reinterpret_cast<Fn>(Field<void*>(Field<const void*>(object, 0), slot));
}

constexpr int kCorners = 2;  // uhc::ButtonCorner: 0 top left (a text), 1 top right (an icon)

struct Source {
  const char* feature;
  uhc::ButtonCornerText text;
  bool live;
  int corner;
};

struct Corner {
  int source = -1;                // the key that took the corner at the button's last layout, -1 none
  std::wstring text;              // the text to show (top right: the texture); empty: none
  float rgb[3] = {1.0f, 1.0f, 1.0f};
  void* drawable = nullptr;       // ours, made on the first draw
  std::wstring shown;             // the text the drawable holds
  std::int32_t shownHeight = -1;  // and the button height it was sized for
  float shownRgb[3] = {-1.0f, -1.0f, -1.0f};
};

struct Button {
  std::int32_t handle = 0;  // [gadget+0Ch] at the last layout: a new gadget at the same address differs
  char click[256] = {};     // the click command of that layout (a live key reads it again)
  unsigned id = 0;          // and the button's ID
  Corner corners[kCorners];
};

Source g_sources[kMaxTexts] = {};
std::size_t g_count = 0;
bool g_installed = false;
std::unordered_map<const char*, Button> g_buttons;  // by gadget; the game's main thread only
bool g_loggedDraw = false;
const wchar_t* const kFontName = L"Arial Outlined";
constexpr std::int32_t kFontSize = 12;
const wchar_t* const kSmallFontName = L"uhc Button Corner";

// The values of a font (a `<Font>` of fonts3.xml after its resolution's overrides), as the font object keeps them at
// +10h and the manager copies them for a new font.
struct FontValues {
  const wchar_t* typeFace;  // a BString's text
  std::int32_t ascentHeight;
  std::uint8_t antialiased, bold, italic, outline, shadow, pad[3];
  std::int32_t backgroundOffset;
  float backgroundAlpha, spacing, horizontalOffset, verticalOffset;
};
static_assert(sizeof(FontValues) == 0x24);

void* Manager() {
  const char* ui = *reinterpret_cast<const char* const*>(kUiGlobal);
  return ui == nullptr ? nullptr : Field<void*>(ui, 0x44);
}

// The values of the manager's font `index` (1-based), or null.
const FontValues* ValuesOf(const char* fonts, std::int32_t index) {
  if (index <= 0 || index > Field<std::int32_t>(fonts, 0xCC)) {
    return nullptr;
  }
  const char* entry = Field<const char* const*>(fonts, 0xC8)[index - 1];
  const char* font = entry == nullptr ? nullptr : Field<const char*>(entry, 8);
  return font == nullptr ? nullptr : reinterpret_cast<const FontValues*>(font + 0x10);
}

std::int32_t FindFont(char* fonts, const wchar_t* fullName) {
  void* name = nullptr;
  kStringNew(&name, nullptr, fullName);
  const std::int32_t index = kFontFind(fonts, nullptr, &name);
  kStringFree(&name);
  return index;
}

// The letters' font: the game's outlined one at 4/5 of its height. The font files have no outlined font smaller than
// 12, and a name they lack gives "Arial 10" (0x5C4537), which has no outline, so a smaller copy is added once, with the
// call the credits screen adds its own fonts with. Looked up again for each new drawable: a font is its number in the
// manager's list, which a reload of the fonts makes again. Null: the drawable keeps its own font.
void* Font() {
  char* fonts = *reinterpret_cast<char* const*>(kFontGlobal);
  if (fonts == nullptr) {
    return nullptr;
  }
  fonts += 0x8DEC;
  std::int32_t index = FindFont(fonts, kSmallFontName);
  if (index > 0) {
    return reinterpret_cast<void*>(static_cast<std::intptr_t>(index));
  }
  wchar_t fullName[64];
  swprintf_s(fullName, L"%ls %d", kFontName, kFontSize);
  const FontValues* outlined = ValuesOf(fonts, FindFont(fonts, fullName));
  if (outlined != nullptr && outlined->ascentHeight > 0) {
    FontValues values = *outlined;  // the manager copies the typeface's text, so ours is only lent
    values.ascentHeight = (outlined->ascentHeight * 4 + 2) / 5;
    void* name = nullptr;
    kStringNew(&name, nullptr, kSmallFontName);
    index = kFontAdd(fonts, nullptr, &name, &values);
    kStringFree(&name);
    if (index > 0) {
      uhc::Log(L"button corners: font %ls at height %d, from %ls (height %d)", values.typeFace, values.ascentHeight,
               fullName, outlined->ascentHeight);
      return reinterpret_cast<void*>(static_cast<std::intptr_t>(index));
    }
  }
  static bool logged = false;
  if (!logged) {
    logged = true;
    uhc::Log(L"button corners: no smaller copy of the font %ls, its own size is used", fullName);
  }
  void* name = nullptr;
  kStringNew(&name, nullptr, kFontName);
  void* font = kFont(fonts, nullptr, &name, kFontSize);
  kStringFree(&name);
  return font;
}

void Show(char* gadget, Corner& button, int corner) {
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
    button.shownHeight = -1;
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
  // The drawable centres its text in its size, so the size is the text's own box: on a 58 x 43 px button
  // (1920 x 1080) about 8 px per character and 13 px high, placed 3 px from the left and 1 px from the top so that
  // a letter sits where showButtonHotkeys' approved mock-up has it (5 and 3 px in). An icon (top right) is the same
  // drawable with a texture in place of a text: an 18 px square on that button, 2 px from the right and 1 px from the
  // top.
  const std::int32_t boxHeight = corner == 0 ? (height * 13 + 21) / 43 : (height * 18 + 21) / 43;
  const std::int32_t boxWidth =
      corner == 0 ? (height * 8 * static_cast<std::int32_t>(button.text.size()) + height * 3 + 21) / 43 : boxHeight;
  if (button.shown != button.text || button.shownHeight != height) {
    void* text = nullptr;
    kStringNew(&text, nullptr, button.text.c_str());
    if (corner == 0) {
      kSetText(button.drawable, nullptr, &text);
    } else {
      Virtual<TexturePathFn>(button.drawable, 0x7C)(button.drawable, nullptr, &text, -1);
    }
    kStringFree(&text);
    button.shown = button.text;
    button.shownHeight = height;
    const std::int32_t size[3] = {boxWidth, boxHeight, 0};
    Virtual<SizeFn>(button.drawable, 0x10)(button.drawable, nullptr, size);
  }
  const std::int32_t left =
      corner == 0 ? x0 + (width * 3 + 29) / 58 : x0 + width - boxWidth - (width * 2 + 29) / 58;
  const std::int32_t point[3] = {left, y0 + (height + 21) / 43, 0};
  Virtual<PlaceFn>(button.drawable, 0x18)(button.drawable, nullptr, point, Field<std::int32_t>(gadget, 0x110), 0);
}

// Asks the keys in order; the first that takes the button gives its text. -1: none took it.
int Ask(int corner, const char* click, unsigned id, bool refresh, std::wstring* text, float* rgb, int only = -1) {
  for (std::size_t i = 0; i < g_count; ++i) {
    if (g_sources[i].corner != corner || (only >= 0 && static_cast<int>(i) != only)) {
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

// From the panel hooks, with the button, its click command and its ID (0 where the panel gives none).
extern "C" void __stdcall UhcCornerButton(const char* gadget, const char* click, unsigned id) {
  if (gadget == nullptr || click == nullptr) {
    return;
  }
  std::wstring text[kCorners];
  float rgb[kCorners][3];
  int source[kCorners];
  bool any = false;
  for (int c = 0; c < kCorners; ++c) {
    source[c] = Ask(c, click, id, true, &text[c], rgb[c]);
    any = any || source[c] >= 0;
  }
  auto found = g_buttons.find(gadget);
  if (!any) {
    if (found != g_buttons.end()) {
      for (Corner& corner : found->second.corners) {
        corner.source = -1;
        corner.text.clear();
      }
    }
    return;
  }
  Button& button = found != g_buttons.end() ? found->second : g_buttons[gadget];
  const std::int32_t handle = Field<std::int32_t>(gadget, 0x0C);
  if (button.handle != handle) {
    button.handle = handle;
    for (Corner& corner : button.corners) {
      corner.drawable = nullptr;  // a gadget of a rebuilt panel: the old drawable went with the old UI
      corner.shown.clear();
    }
  }
  strncpy_s(button.click, click, _TRUNCATE);
  button.id = id;
  for (int c = 0; c < kCorners; ++c) {
    Corner& corner = button.corners[c];
    corner.source = source[c];
    if (source[c] < 0) {
      corner.text.clear();
      continue;
    }
    corner.text = std::move(text[c]);
    std::memcpy(corner.rgb, rgb[c], sizeof(rgb[c]));
  }
}

// From the unit modes' layout, with the button and its mode's ID. The button of the mode in use has no click command, so
// the keys get the one of the mode, as the panel writes it for the others.
extern "C" void __stdcall UhcCornerModeButton(const char* gadget, std::int32_t mode) {
  char click[32];
  sprintf_s(click, "squadMode(%d", mode);
  UhcCornerButton(gadget, click, 0);
}

// The button vtable's slot +10h: thiscall(gadget), no arguments.
extern "C" void __fastcall UhcCornerDraw(char* gadget, void* unusedEdx) {
  kDraw(gadget, unusedEdx);
  if (g_buttons.empty() || (Field<std::uint8_t>(gadget, 0xA4) & 2) == 0) {
    return;
  }
  const auto found = g_buttons.find(gadget);
  if (found == g_buttons.end() || found->second.handle != Field<std::int32_t>(gadget, 0x0C)) {
    return;
  }
  Button& button = found->second;
  for (int c = 0; c < kCorners; ++c) {
    Corner& corner = button.corners[c];
    if (corner.source < 0) {
      continue;
    }
    if (g_sources[corner.source].live) {
      std::wstring text;
      float rgb[3];
      if (Ask(c, button.click, button.id, false, &text, rgb, corner.source) < 0) {
        continue;
      }
      corner.text = std::move(text);
      std::memcpy(corner.rgb, rgb, sizeof(rgb));
    }
    if (corner.text.empty()) {
      continue;
    }
    if (!g_loggedDraw) {
      g_loggedDraw = true;
      uhc::Log(L"hook reached: button corners draw (vtable 0xB90A30 +10h)");
    }
    Show(gadget, corner, c);
  }
}

extern "C" void UhcCornerCmdHook();
extern "C" void UhcCornerNativeHook();
extern "C" void UhcCornerRouteHook();
extern "C" void UhcCornerModeHook();

namespace uhc {

bool AddButtonCornerText(const char* feature, ButtonCornerText text, bool live, ButtonCorner corner) {
  if (g_count == kMaxTexts) {
    Log(L"%hs: no room for another button corner text", feature);
    return false;
  }
  if (!g_installed) {
    if (!VerifyAll(feature, {&sites::kHotkeyCmdButton, &sites::kHotkeyNativeButton, &sites::kHotkeyRouteButton,
                             &sites::kHotkeyModeButton, &sites::kHotkeyButtonDrawSlot, &sites::kHotkeyGadgetDraw,
                             &sites::kBStringFromWide, &sites::kBStringFree, &sites::kFontFindByName, &sites::kFontAdd}) ||
        !WriteDword(sites::kHotkeyButtonDrawSlot.va,
                    static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&UhcCornerDraw))) ||
        !WriteJmp(sites::kHotkeyCmdButton.va + 0x0F, reinterpret_cast<const void*>(&UhcCornerCmdHook), 7) ||
        !WriteJmp(sites::kHotkeyNativeButton.va + 0x0F, reinterpret_cast<const void*>(&UhcCornerNativeHook), 7) ||
        !WriteJmp(sites::kHotkeyRouteButton.va + 0x0F, reinterpret_cast<const void*>(&UhcCornerRouteHook), 7) ||
        !WriteJmp(sites::kHotkeyModeButton.va + 0x0F, reinterpret_cast<const void*>(&UhcCornerModeHook), 7)) {
      return false;
    }
    g_installed = true;
  }
  g_sources[g_count++] = {feature, text, live, corner == ButtonCorner::kTopLeft ? 0 : 1};
  return true;
}

}  // namespace uhc
