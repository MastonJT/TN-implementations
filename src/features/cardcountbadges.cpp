// cardCountBadges [log]: a home city card that can be sent 3 to 9 times shows its own number, x3 to x9.
//
// The game has two pictures for it, x2 (`ui\home_city\2x_hc_icon`) and infinity. In a match the panel draws x2 on every
// card with more than one send left (0x9A5328). The card lists, "View All Cards" and the cards to choose from in "Build a
// Deck" (0x9A1E8B), and the deck's own rows there (0x99FC72) draw x2 only when <maxcount> is exactly 2, so a card sent 3
// times or more shows nothing.
//
// The three places now ask UhcCardBadge for the picture of the number. The pictures are `art\ui\uhc\badges\3x_hc_icon.ddt` to
// `9x_hc_icon.ddt`; 10 sends or more show x9. A picture that is not in the folder leaves the stock x2. Display only.
#include <windows.h>

#include <array>
#include <cstdint>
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

constexpr int kFirst = 3;
constexpr int kLast = 9;
constexpr std::int32_t kNotAsked = -2;
constexpr std::int32_t kNoPicture = -1;

bool g_log = false;
std::array<std::int32_t, kLast + 1> g_pictures{};  // by number: the texture's handle, or one of the two above

std::wstring PicturePath(int number) { return L"ui\\uhc\\badges\\" + std::to_wstring(number) + L"x_hc_icon"; }

bool HasFile(int number) {
  const std::wstring file = uhc::ExeFolder() + L"art\\" + PicturePath(number) + L".ddt";
  return GetFileAttributesW(file.c_str()) != INVALID_FILE_ATTRIBUTES;
}

}  // namespace

extern "C" {

// The picture for a card with `count` sends (2 or more); `stock` is the x2 one.
std::int32_t __stdcall UhcCardBadge(int count, std::int32_t stock) {
  if (count < kFirst) {
    return stock;
  }
  const int number = count > kLast ? kLast : count;
  std::int32_t& picture = g_pictures[number];
  if (picture == kNotAsked) {
    char* app = *reinterpret_cast<char**>(kAppGlobal);
    if (app == nullptr) {
      return stock;
    }
    picture = HasFile(number) ? kTextureByName(app + kTextureMgrOffset, PicturePath(number).c_str(), 0, 0, -1) : kNoPicture;
    if (g_log) {
      uhc::Log(L"cardCountBadges: first card with %d sends: x%d, texture ID %d", count, number, picture);
    }
  }
  return picture >= 0 ? picture : stock;
}

void UhcCardBadgePanelHook();
void UhcCardBadgeListHook();
void UhcCardBadgeDeckHook();

}  // extern "C"

namespace uhc {

Outcome ApplyCardCountBadges(const Config& config) {
  const char* key = "cardCountBadges";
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
  if (!VerifyAll(key, {&sites::kCardBadgePanel, &sites::kCardBadgeList, &sites::kCardBadgeDeck, &sites::kCardBadgeBind,
                       &sites::kTextureByName})) {
    return Outcome::kFailed;
  }
  g_pictures.fill(kNotAsked);
  std::wstring missing;
  for (int number = kFirst; number <= kLast; ++number) {
    if (!HasFile(number)) {
      missing += L" x" + std::to_wstring(number);
    }
  }
  if (!missing.empty()) {
    Log(L"%hs: no picture in art\\ui\\uhc\\badges for%ls; those cards show x2", key, missing.c_str());
  }
  if (!WriteJmp(0x009A5328, reinterpret_cast<const void*>(&UhcCardBadgePanelHook), 6) ||
      !WriteJmp(0x009A1E8B, reinterpret_cast<const void*>(&UhcCardBadgeListHook), 9) ||
      !WriteJmp(0x0099FC72, reinterpret_cast<const void*>(&UhcCardBadgeDeckHook), 9)) {
    return Outcome::kFailed;
  }
  return Outcome::kApplied;
}

}  // namespace uhc
