// sliderArt [log]: a slider or a scroll bar of an interface file with pictures of its own.
//
// The game gives every slider the same pictures: the constructor loads the track's (`slider_background_vertical_18` at
// 0x5BE44C, the horizontal one at 0x5BE46C) and the first drawing the thumb's (`slider_pip_vertical` or `_horizontal`,
// 0x5BE5DC, only while its handle is negative). No attribute of the interface files changes them.
//
// Two new attributes do, on any gadget of the slider family: barTrackArt="<path>" and barThumbArt="<path>", under art\ and
// without the extension. The hook stands at the head of the family's attribute reader 0x5CDFCD, which the three classes
// share and which runs once per gadget, after the constructor and before the slider is drawn. A slider without the
// attributes is left as it is; a picture whose file is missing leaves the game's own and logs one line. Display only.
#include <windows.h>

#include <cstdint>
#include <set>
#include <string>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../startup.h"

namespace {

using TextureByNameFn = std::int32_t(__thiscall*)(void* manager, const wchar_t* path, int, int, int);
const auto kTextureByName = reinterpret_cast<TextureByNameFn>(0x0058E3EB);
constexpr std::uint32_t kAppGlobal = 0x00C66044;
constexpr std::size_t kTextureMgrOffset = 0x6A8;

// An attribute of a gadget's XML node, as the game's own string (one pointer, null when empty); false when it is absent.
using AttributeTextFn = bool(__thiscall*)(void* node, const char* name, wchar_t** text, int);
const auto kAttributeText = reinterpret_cast<AttributeTextFn>(0x006288D7);
using StringFreeFn = void(__thiscall*)(wchar_t** text);
const auto kStringFree = reinterpret_cast<StringFreeFn>(0x004010CA);

// The slider's texture handles.
constexpr std::size_t kThumb = 0x1B8;  // -1 until the first drawing loads the game's own
constexpr std::size_t kTrackVertical = 0x1BC;
constexpr std::size_t kTrackHorizontal = 0x1C0;

bool g_log = false;

// The handle of the picture the attribute names, or -1: no attribute, an empty one or no such file.
std::int32_t Picture(void* node, const char* attribute) {
  wchar_t* text = nullptr;
  std::int32_t picture = -1;
  if (kAttributeText(node, attribute, &text, 0) && text != nullptr && *text != L'\0') {
    const std::wstring path = text;
    const std::wstring file = uhc::ExeFolder() + L"art\\" + path + L".ddt";
    char* app = *reinterpret_cast<char**>(kAppGlobal);
    if (GetFileAttributesW(file.c_str()) == INVALID_FILE_ATTRIBUTES) {
      static std::set<std::wstring> logged;
      if (logged.insert(path).second) {
        uhc::Log(L"sliderArt: %hs: no file art\\%ls.ddt; that slider keeps the game's picture", attribute, path.c_str());
      }
    } else if (app != nullptr) {
      picture = kTextureByName(app + kTextureMgrOffset, path.c_str(), 0, 0, -1);
      if (g_log) {
        uhc::Log(L"sliderArt: %hs=\"%ls\": texture ID %d", attribute, path.c_str(), picture);
      }
    }
  }
  kStringFree(&text);
  return picture;
}

}  // namespace

extern "C" {

void __stdcall UhcSliderArt(char* slider, void* node) {
  const std::int32_t track = Picture(node, "barTrackArt");
  if (track >= 0) {
    *reinterpret_cast<std::int32_t*>(slider + kTrackVertical) = track;
    *reinterpret_cast<std::int32_t*>(slider + kTrackHorizontal) = track;
  }
  const std::int32_t thumb = Picture(node, "barThumbArt");
  if (thumb >= 0) {
    *reinterpret_cast<std::int32_t*>(slider + kThumb) = thumb;
  }
}

void UhcSliderArtHook();

}  // extern "C"

namespace uhc {

Outcome ApplySliderArt(const Config& config) {
  const char* key = "sliderArt";
  const Config::Args* args = config.First(key);
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else {
      Log(L"%hs: unexpected argument %hs (expected: [log]); feature not applied", key, arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll(key, {&sites::kSliderAttributes, &sites::kSliderAttributeText, &sites::kSliderTrackLoad,
                       &sites::kSliderThumbLoad, &sites::kSliderThumbTest, &sites::kRandomMapStringFree,
                       &sites::kTextureByName})) {
    return Outcome::kFailed;
  }
  return WriteJmp(0x005CDFCD, reinterpret_cast<const void*>(&UhcSliderArtHook), 6) ? Outcome::kApplied : Outcome::kFailed;
}

}  // namespace uhc
