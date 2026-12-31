// minUILayout [selection <gadget>]... [log]: what a minimized layout with the command grid at the bottom needs from
// the engine. Nothing changes unless the layout has a gadget named uhcMinUILayout (any type, it may be off the
// screen): the normal interface and any other minimized layout stay stock with the key on.
//
// - The map view fills the screen. Stock ends it at the top of the command panel (0x44FC12: screen height - the
//   root gadget's top), so a panel narrower than the screen has a black strip beside it.
// - With a gadget named uhcShipsDial, the bar of the next shipment round the flag: its picture has 130 steps of it, and the
//   key shows the one of the moment. Without it, and with a gadget named uhcShipsRing, the edge of the flag, the gadgets uhcShipsBar0 to 4 are laid on it as five strips,
//   clockwise from 12 o'clock, as far as the next shipment has come, between the brass line and the dark one of the
//   picture ui\uhc\ring: the share of the stock bar shipsTimerFG (0x465A33), which has no picture in such a layout. They belong inside the stock bar's background shipsTimerBG,
//   which the game shows with a home city, and deletes when the player changes to the normal interface.
// - With a gadget named uhcAgeBar (it may be off the screen), the age-up bar uimain-AgeAdvFG has the picture
//   ui\uhc\age_1 to age_5 of the shown player's age. Stock cuts the bar to its share at every update: it takes the
//   left and right of uimain-AgeAdvBG's texture coordinates and keeps the bar's own top and bottom, so the pictures
//   have the bar at the same left and right as the stock texture, and fill it from top to bottom.
// - With a gadget named uhcAgeBoard, the age-up bar's container uimain-Score has no picture: the layout draws its own.
//   Both of them are in the main interface file, which the normal interface shares: a switch to it gives them back what they had.
// - With a gadget named uhcMapButtons (it may be off the screen), the minimap's filter button has the pictures
//   ui\ingame\uhc_map_{all,military,econ}_{normal,depressed,active}. The game gives it the ones of the button sets
//   MinimapFilter{Normal,Military,Economic}Min whenever the filter changes, whatever the layout says.
// - With a gadget named uhcNoticeBottom, the game's notice in the middle (NotifyTextDisplay: "choose a place...") ends
//   at its top. Stock puts it right over the flag's button, out of the screen when the flag is at the top.
// - With a gadget named uhcPowersMiddle, the buttons of the wonders' powers that show (WonderPowerPanel-Button0 to 4)
//   stay centred on its middle: the game fills them from the left.
// - While the training queue's column (uiunittrainingpanel) shows a unit, the chat's text and its input box stand at the
//   column's right, and go back when it empties. The game keeps the text on two invisible gadgets of the layout
//   (chatOutputDisplayBorder-defaultLocation, -besideChatLocation), looked at whenever a line is written: they, the
//   box, the history's frame and the lines that show already are moved, and only when the column appears or goes.
// - With the key legacyMinUI, for the player to choose in the options menu: the layout's other arrangement, whose pieces
//   are in the same files, hidden. Those of kLegacyPairs show in place of the ones they stand for, and each gadget of
//   the game in kLegacyMoved goes where the layout has a gadget uhcLegacy-<its name>. All of it is undone, or done,
//   at once when the choice changes, and when the player changes to the normal interface.
// - The gadgets named on the cfg line (default unitselectionpanel and commandpanel2) are hidden while nothing is
//   selected ([0x4051B6(game)+8] = 0), and the command panel also while no selected unit is the shown player's (it
//   would be an empty strip: the game gives no buttons for another player's units or nature's; an empty native
//   socket has nativePreview's), from Direct3D's Present like techGadgets, so also while paused. The key shows
//   again only what it hid itself: a gadget the engine hides (a cinematic, the home city) stays hidden. The match
//   screen shows the command panel again on every update (0x4543A1): that call is redirected.
// - {uhcVillagerPop} and {uhcMilitaryPop}: the population of the shown player's units of type AbstractVillager
//   (a mod's fishing boats may be of it too) and Military, with the decimals of decimalPopulation; counted in the world
//   update every 500 ms of game time.
// Interface only: nothing reaches the simulation or the network.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <string>
#include <vector>

#include "../d3d9hooks.h"
#include "../datarefs.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../menuoptions.h"
#include "../panelbuttons.h"
#include "../patch.h"
#include "../uigadgets.h"
#include "../unitinfo.h"
#include "../unittypes.h"
#include "../worldref.h"
#include "../worldtick.h"

extern "C" {
bool __stdcall UhcNpChooserPreview(const char* unit);  // nativepreview.cpp: false with that key off
void UhcMapViewInset();  // hooks/minuilayout_hooks.asm
void UhcNoticePlace();
bool __stdcall UhcMinLayoutOn();
void __stdcall UhcPlaceNotice(char* notice);
}

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +3C0h the shown player
constexpr const char* kMarker = "uhcMinUILayout";
constexpr const char* kCommandPanel = "commandpanel2";
constexpr std::uint32_t kPlayerAge = 0x50;         // [player+50h], 0 for the first one
constexpr std::int32_t kAges = 5;                  // the pictures age_1 to age_5
constexpr std::uint32_t kUiGlobal = 0x00C67310;    // [[+920h]+234h] the match screen's number
constexpr std::uint32_t kScreens = 0x00C66244;     // [+64h] the screens: [+4] their pointers, [+8] how many
constexpr std::uint32_t kMatchScreen = 0x00B92C98;  // its vtable
constexpr std::uint32_t kChat = 0x274;              // [screen+274h] the chat's text, as at 0x70B8B3
constexpr std::uint32_t kGadgetBackground = 0x58;  // a gadget's background drawable
constexpr std::uint32_t kScreenFilter = 0x234;     // [screen+234h] the minimap's filter button
constexpr std::uint32_t kScreenFilterNow = 0x42C;  // [screen+42Ch] 0 all, 1 military, 2 economic, as at 0x64562E
constexpr std::uint32_t kStateCount = 0x198;       // a button's states: how many, and their drawables at +1A0h
constexpr std::uint32_t kStates = 0x1A0;
constexpr std::uint32_t kStateButton = 0x00B90B58;  // the vtable of type="stateButton", the filter button's
constexpr std::uint32_t kUiDrawable = 0x00B988B0;   // the vtable of the interface's drawable
constexpr std::uint32_t kDrawableTexture = 0xA8;    // its texture's handle, then the second argument of vtable +78h
constexpr std::uint32_t kDrawableCoords = 0xC0;     // null, or its four texture coordinates
constexpr const wchar_t* kNoPicture = L"ui\\uhc\\empty";
constexpr DWORD kRetryMs = 250;
constexpr DWORD kBarsMs = 100;
constexpr std::int32_t kTickMs = 500;
constexpr std::int32_t kMaxUnits = 100000;  // sanity bound on the player's unit list
constexpr int kMaxLogLines = 300;
constexpr std::int32_t kMaxChatLines = 64;

using SelectionOfGameFn = const char*(__thiscall*)(const char* game);
using UnitByIdFn = const char*(__thiscall*)(const void* world, std::int32_t id);
using PlayerByIdFn = const char*(__thiscall*)(const void* world, std::int32_t id);
using ProtoIsTypeFn = bool(__thiscall*)(const char* proto, std::int32_t type);
using BStringAssignFn = void(__thiscall*)(wchar_t** self, const void* source, std::int32_t, std::int32_t);
using BStringFromWideFn = void*(__thiscall*)(wchar_t** self, const wchar_t* text);
using BStringFreeFn = void(__thiscall*)(wchar_t** self);
using UpdateGadgetFn = void(__thiscall*)(void* manager, std::int32_t handle);
using ShipmentShareFn = float(__thiscall*)(const char* player);  // 0 to 1, the stock bar's own share
const auto kSelectionOfGame = reinterpret_cast<SelectionOfGameFn>(0x004051B6);
const auto kUnitById = reinterpret_cast<UnitByIdFn>(0x0044CC6D);
const auto kPlayerById = reinterpret_cast<PlayerByIdFn>(0x0044CB21);
const auto kProtoIsType = reinterpret_cast<ProtoIsTypeFn>(0x0044D7FA);
const auto kBStringAssign = reinterpret_cast<BStringAssignFn>(0x00443BB8);
const auto kBStringFromWide = reinterpret_cast<BStringFromWideFn>(0x00401A12);
const auto kBStringFree = reinterpret_cast<BStringFreeFn>(0x004010CA);
const auto kUpdateGadget = reinterpret_cast<UpdateGadgetFn>(uhc::sites::kGadgetUpdate.va);
const auto kShipmentShare = reinterpret_cast<ShipmentShareFn>(0x00465A33);

using uhc::ui::SetRect;

template <typename T>
T Field(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

// A gadget found by name in any panel, its handle kept until it goes stale (a rebuilt interface), and looked up
// again at most every kRetryMs while missing.
struct Named {
  std::string name;
  std::int32_t handle = 0;
  DWORD lastLookup = 0;
  bool looked = false;
  bool hiddenByKey = false;
  bool ownOnly = false;  // the command panel: only with a unit of the shown player selected, or a previewed socket

  std::int32_t Resolve() {
    if (handle != 0 && uhc::ui::Gadget(handle, uhc::ui::kAnyGadget) != nullptr) {
      return handle;
    }
    const DWORD now = GetTickCount();
    if (looked && handle == 0 && now - lastLookup < kRetryMs) {
      return 0;
    }
    looked = true;
    lastLookup = now;
    hiddenByKey = false;
    handle = uhc::ui::FindAnywhere(name.c_str());
    return handle;
  }
};

Named g_marker{kMarker};
Named g_dial{"uhcShipsDial"};
Named g_ring{"uhcShipsRing"};
Named g_bar[] = {{"uhcShipsBar0"}, {"uhcShipsBar1"}, {"uhcShipsBar2"}, {"uhcShipsBar3"}, {"uhcShipsBar4"}};
constexpr std::size_t kBarPieces = std::size(g_bar);
Named g_noticeBottom{"uhcNoticeBottom"};
Named g_powersMiddle{"uhcPowersMiddle"};
Named g_powers{"uiwonderpowerpanel"};
Named g_power[] = {{"WonderPowerPanel-Button0"}, {"WonderPowerPanel-Button1"}, {"WonderPowerPanel-Button2"},
                   {"WonderPowerPanel-Button3"}, {"WonderPowerPanel-Button4"}};
Named g_ageMark{"uhcAgeBar"};
Named g_ageBoard{"uhcAgeBoard"};
Named g_ageBox{"uimain-Score"};
Named g_mapButtons{"uhcMapButtons"};
Named g_ageBar{"uimain-AgeAdvFG"};
Named g_column{"unitTrainingPanel"};
Named g_columnFirst{"unittrainpanel-unitButton0"};
Named g_chatInput{"chatInput"};
std::vector<Named> g_gadgets;
bool g_log = false;
int g_logLines = 0;
bool g_present = false;
bool g_bars = false;            // the shipments' bar, the age bar's pictures and the filter button's can be drawn
DWORD g_lastBars = 0;
std::int32_t g_ageShown = -1;    // the age whose picture the age-up bar has

uhc::WorldRef g_world;  // the world the populations belong to
std::int32_t g_player = -1;
std::int32_t g_elapsed = 0;
std::int32_t g_villagerType = -1;
std::int32_t g_militaryType = -1;
std::int32_t g_villagers = 0;  // stored times PopulationScale()
std::int32_t g_military = 0;

const char* Game() { return *reinterpret_cast<const char* const*>(kGameGlobal); }

const char* World(const char* game) { return game == nullptr ? nullptr : Field<const char*>(game, 0x13C); }

// True if a selected unit is the shown player's ([game+3C0h]): entries [selection+4] of 12 bytes, the unit ID at +8.
bool OwnUnitSelected(const char* game, const char* selection) {
  const char* entries = Field<const char*>(selection, 0x04);
  const std::int32_t count = Field<std::int32_t>(selection, 0x08);
  for (std::int32_t i = 0; entries != nullptr && i < count && i < kMaxUnits; ++i) {
    const std::int32_t id = Field<std::int32_t>(entries + i * 12, 0x08);
    const char* unit = id < 0 ? nullptr : kUnitById(World(game), id);
    const char* owner = unit == nullptr ? nullptr : Field<const char*>(unit, 0x44);
    if (owner != nullptr && Field<std::int32_t>(owner, 0) == Field<std::int32_t>(game, 0x3C0)) {
      return true;
    }
  }
  return false;
}

// True if a selected unit gets nativePreview's read-only buttons in the command panel.
bool PreviewSelected(const char* game, const char* selection) {
  const char* entries = Field<const char*>(selection, 0x04);
  const std::int32_t count = Field<std::int32_t>(selection, 0x08);
  for (std::int32_t i = 0; entries != nullptr && i < count && i < kMaxUnits; ++i) {
    const std::int32_t id = Field<std::int32_t>(entries + i * 12, 0x08);
    if (id >= 0 && UhcNpChooserPreview(kUnitById(World(game), id))) {
      return true;
    }
  }
  return false;
}

void ApplySelection() {
  const char* game = Game();
  if (World(game) == nullptr || uhc::ui::Manager() == nullptr || !UhcMinLayoutOn()) {
    return;
  }
  const char* selection = kSelectionOfGame(game);
  const bool any = selection != nullptr && Field<std::int32_t>(selection, 0x08) > 0;
  const bool own = any && (OwnUnitSelected(game, selection) || PreviewSelected(game, selection));
  for (Named& gadget : g_gadgets) {
    const bool selected = gadget.ownOnly ? own : any;
    const std::int32_t handle = gadget.Resolve();
    if (handle == 0) {
      continue;
    }
    const int state = uhc::ui::ShownState(handle);
    if (!selected && state == 1) {
      uhc::ui::Show(handle, false);
      gadget.hiddenByKey = true;
    } else if (selected && gadget.hiddenByKey) {
      gadget.hiddenByKey = false;
      if (state == 0) {
        uhc::ui::Show(handle, true);
        // Stock updates a panel once a second, and only while it shows: until then this one would have no buttons.
        kUpdateGadget(uhc::ui::Manager(), handle);
      }
    } else {
      continue;
    }
    if (g_log && g_logLines < kMaxLogLines) {
      ++g_logLines;
      uhc::Log(L"minUILayout: %hs %ls", gadget.name.c_str(), selected ? L"shown: units selected"
                                                                      : L"hidden: no selection for it");
    }
  }
}

template <typename Fn>
Fn VirtualAt(void* object, std::uint32_t offset) {
  return *reinterpret_cast<Fn*>(*reinterpret_cast<char**>(object) + offset);
}

// Another picture in a drawable of the interface (vtable +7Ch): it keeps its texture coordinates.
void SetPicture(void* drawable, const wchar_t* path) {
  wchar_t* text = nullptr;
  kBStringFromWide(&text, path);
  VirtualAt<void(__thiscall*)(void*, wchar_t* const*, std::int32_t)>(drawable, 0x7C)(drawable, &text, -1);
  kBStringFree(&text);
}

// Another picture in a gadget's background drawable, as a picture of the unit panel. The gadget, or null.
void* SetBackground(std::int32_t handle, const wchar_t* path) {
  void* gadget = uhc::ui::Gadget(handle, uhc::ui::kAnyGadget);
  void* drawable = gadget == nullptr ? nullptr : Field<void*>(gadget, kGadgetBackground);
  if (drawable == nullptr) {
    return nullptr;
  }
  SetPicture(drawable, path);
  return gadget;
}

// A gadget of the main interface file while it has a picture of this layout, with what it had: that file is loaded once for both
// interfaces, so a switch in the match does not bring the stock picture back.
struct Lent {
  std::int32_t handle = 0;
  std::int32_t texture = 0;
  std::int32_t extra = 0;
  bool hasCoords = false;
  float coords[4] = {};

  // Keeps what the gadget has now, once per gadget. False when it is no gadget with the interface's own drawable.
  bool Keep(std::int32_t gadgetHandle) {
    if (gadgetHandle != 0 && gadgetHandle == handle) {
      return true;
    }
    const void* gadget = uhc::ui::Gadget(gadgetHandle, uhc::ui::kAnyGadget);
    const void* drawable = gadget == nullptr ? nullptr : Field<const void*>(gadget, kGadgetBackground);
    if (drawable == nullptr || Field<std::uint32_t>(drawable, 0) != kUiDrawable) {
      return false;
    }
    handle = gadgetHandle;
    texture = Field<std::int32_t>(drawable, kDrawableTexture);
    extra = Field<std::int32_t>(drawable, kDrawableTexture + 4);
    const float* now = Field<const float*>(drawable, kDrawableCoords);
    hasCoords = now != nullptr;
    if (hasCoords) {
      std::copy(now, now + 4, coords);
    }
    return true;
  }

  // Puts it back, unless the gadget is gone (another match).
  void GiveBack() {
    void* gadget = handle == 0 ? nullptr : uhc::ui::Gadget(handle, uhc::ui::kAnyGadget);
    void* drawable = gadget == nullptr ? nullptr : Field<void*>(gadget, kGadgetBackground);
    handle = 0;
    if (drawable == nullptr || Field<std::uint32_t>(drawable, 0) != kUiDrawable) {
      return;
    }
    VirtualAt<void(__thiscall*)(void*, std::int32_t, std::int32_t)>(drawable, 0x78)(drawable, texture, extra);
    if (hasCoords) {
      VirtualAt<void(__thiscall*)(void*, float, float, float, float)>(gadget, 0xD8)(gadget, coords[0], coords[1],
                                                                                    coords[2], coords[3]);
    }
  }
};
Lent g_ageBarLent, g_ageBoxLent;

// The picture of the shown player's age in the age-up bar, once per age and per bar: its drawable gets another texture
// and the bar its whole height (+0D8h: left, top, right, bottom; stock
// writes the left and the right again on its next update).
void ApplyAge(const char* player) {
  if (g_ageMark.Resolve() == 0) {
    return;
  }
  const std::int32_t handle = g_ageBar.Resolve();
  const std::int32_t age = (std::min)((std::max)(Field<std::int32_t>(player, kPlayerAge), 0), kAges - 1);
  if (handle == 0 || (handle == g_ageBarLent.handle && age == g_ageShown) || !g_ageBarLent.Keep(handle)) {
    return;
  }
  wchar_t path[32];
  swprintf_s(path, L"ui\\uhc\\age_%d", age + 1);
  void* bar = SetBackground(handle, path);
  if (bar == nullptr) {
    return;
  }
  VirtualAt<void(__thiscall*)(void*, float, float, float, float)>(bar, 0xD8)(bar, 0.0f, 0.0f, 0.0f, 1.0f);
  g_ageShown = age;
  uhc::Log(L"minUILayout: the age bar shows %ls", path);
}

// No picture in the age-up bar's stock container when the layout draws its own.
void ApplyAgeBoard() {
  const std::int32_t handle = g_ageBoard.Resolve() == 0 ? 0 : g_ageBox.Resolve();
  if (handle != 0 && handle != g_ageBoxLent.handle && g_ageBoxLent.Keep(handle)) {
    SetBackground(handle, kNoPicture);
  }
}

// The powers' row moved so that the buttons that show are centred. In pixels: [gadget+30h] left, [gadget+40h] right.
void CentrePowers() {
  const void* middle = uhc::ui::Gadget(g_powersMiddle.Resolve(), uhc::ui::kAnyGadget);
  void* row = middle == nullptr ? nullptr : uhc::ui::Gadget(g_powers.Resolve(), uhc::ui::kAnyGadget);
  if (row == nullptr) {
    return;
  }
  std::int32_t left = INT32_MAX;
  std::int32_t right = INT32_MIN;
  for (Named& power : g_power) {
    const std::int32_t handle = power.Resolve();
    if (uhc::ui::ShownState(handle) == 1) {
      const void* button = uhc::ui::Gadget(handle, uhc::ui::kAnyGadget);
      left = (std::min)(left, Field<std::int32_t>(button, 0x30));
      right = (std::max)(right, Field<std::int32_t>(button, 0x40));
    }
  }
  if (left >= right) {
    return;
  }
  const std::int32_t off = Field<std::int32_t>(middle, 0x30) + Field<std::int32_t>(middle, 0x40) - left - right;
  if (off >= -1 && off <= 1) {
    return;
  }
  struct { float fx, fy; std::int32_t x, y; } step{0.0f, 0.0f, off / 2, 0};
  VirtualAt<void(__thiscall*)(void*, const void*)>(row, 0x3C)(row, &step);
}

struct Step {
  float fx, fy;
  std::int32_t x, y;
};

// Moves a gadget and its children sideways, in pixels.
void MoveBy(std::int32_t handle, std::int32_t dx) {
  if (void* gadget = uhc::ui::Gadget(handle, uhc::ui::kAnyGadget)) {
    const Step step{0.0f, 0.0f, dx, 0};
    VirtualAt<void(__thiscall*)(void*, const void*)>(gadget, 0x3C)(gadget, &step);
  }
}

// The match screen, or null outside a match.
const char* Screen() {
  const char* ui = *reinterpret_cast<const char* const*>(kUiGlobal);
  const char* owner = ui == nullptr ? nullptr : Field<const char*>(ui, 0x920);
  const char* all = *reinterpret_cast<const char* const*>(kScreens);
  const char* screens = all == nullptr ? nullptr : Field<const char*>(all, 0x64);
  if (owner == nullptr || screens == nullptr) {
    return nullptr;
  }
  const std::int32_t index = Field<std::int32_t>(owner, 0x234);
  if (index < 0 || index >= Field<std::int32_t>(screens, 0x08)) {
    return nullptr;
  }
  const char* screen = Field<const char* const*>(screens, 0x04)[index];
  return screen == nullptr || Field<std::uint32_t>(screen, 0) != kMatchScreen ? nullptr : screen;
}

// Its chat text: [+8] the text's box, [+0Ch] and [+10h] the box's two places, [+70h] the lines that show (handles,
// count [+74h]). Null before the game has found them.
const char* Chat() {
  const char* screen = Screen();
  return screen == nullptr || Field<std::uint8_t>(screen, kChat) == 0 ? nullptr : screen + kChat;
}

// How far right the chat stands from its place in the layout, and the gadget that was moved: a layout loaded again has
// them back in place, under new handles.
struct Aside {
  std::int32_t handle = 0;
  std::int32_t by = 0;
};
Aside g_chatPlace, g_chatBeside, g_chatBox;

// The chat's text beside the column while it shows a unit (beside), else in its own place.
void PlaceChat(bool beside) {
  const char* chat = Chat();
  if (chat == nullptr) {
    return;
  }
  const std::int32_t place = Field<std::int32_t>(chat, 0x0C);
  const void* home = uhc::ui::Gadget(place, uhc::ui::kAnyGadget);
  if (home == nullptr) {
    return;
  }
  if (g_chatPlace.handle != place) {
    g_chatPlace = {place, 0};
  }
  const std::int32_t left = Field<std::int32_t>(home, 0x30) - g_chatPlace.by;
  std::int32_t by = 0;
  const std::int32_t first = beside ? g_columnFirst.Resolve() : 0;
  if (first != 0 && uhc::ui::ShownState(g_column.Resolve()) == 1 && uhc::ui::ShownState(first) == 1) {
    // as far from the column as from the edge of the screen
    const std::int32_t right = Field<std::int32_t>(uhc::ui::Gadget(first, uhc::ui::kAnyGadget), 0x40);
    by = right > left ? (std::max)(right, 0) : 0;
  }
  const std::int32_t step = by - g_chatPlace.by;
  const auto move = [by](Aside& what, std::int32_t handle) {
    if (what.handle != handle) {
      what = {handle, 0};
    }
    if (handle != 0 && what.by != by) {
      MoveBy(handle, by - what.by);
      what.by = by;
    }
  };
  move(g_chatPlace, place);
  move(g_chatBeside, Field<std::int32_t>(chat, 0x10));
  move(g_chatBox, g_chatInput.Resolve());
  if (step == 0) {
    return;
  }
  MoveBy(Field<std::int32_t>(chat, 0x08), step);  // the history's frame: the game moves it only with the next line
  const std::int32_t* lines = Field<const std::int32_t*>(chat, 0x70);
  const std::int32_t count = Field<std::int32_t>(chat, 0x74);
  for (std::int32_t i = 0; lines != nullptr && i < count && i < kMaxChatLines; ++i) {
    MoveBy(lines[i], step);
  }
  static int logged = 0;
  if (g_log || logged < 2) {
    ++logged;
    uhc::Log(L"minUILayout: the chat stands %d px from its place (%d lines moved; the queue's column %ls)", by, count,
             by != 0 ? L"shows" : L"is empty");
  }
}

// The next shipment's bar on the flag's edge: five pieces, clockwise from the middle of the top, that together go round
// it once, each as long as the share reaches into it. One with nothing to show stands outside the screen.
void PlaceBar(const void* ring, float share) {
  std::int32_t left = Field<std::int32_t>(ring, 0x30), top = Field<std::int32_t>(ring, 0x34);
  std::int32_t right = Field<std::int32_t>(ring, 0x40), bottom = Field<std::int32_t>(ring, 0x44);
  // The picture ring is 48 pixels tall: a brass line of 2, the green's groove, a dark line of 1; 8 in all.
  const std::int32_t rim = (std::max)((bottom - top + 12) / 24, 1);
  const std::int32_t edge = (std::max)((8 * (bottom - top) + 24) / 48 - rim - 1, 2);
  left += rim;
  top += rim;
  right -= rim;
  bottom -= rim;
  const std::int32_t middle = (left + right) / 2;
  const std::int32_t across = right - left - edge, down = bottom - top - edge;
  const std::int32_t length[kBarPieces] = {right - middle, down, across, down, middle - left - edge};
  std::int32_t rest = 0;
  for (const std::int32_t piece : length) {
    rest += piece;
  }
  rest = static_cast<std::int32_t>(std::lround((std::min)((std::max)(share, 0.0f), 1.0f) * static_cast<float>(rest)));
  for (std::size_t i = 0; i < kBarPieces; ++i) {
    const std::int32_t done = (std::min)(rest, length[i]);
    rest -= done;
    if (done <= 0) {
      SetRect(g_bar[i].Resolve(), -64, -64, -60, -60);
    } else if (i == 0) {
      SetRect(g_bar[i].Resolve(), middle, top, middle + done, top + edge);
    } else if (i == 1) {
      SetRect(g_bar[i].Resolve(), right - edge, top + edge, right, top + edge + done);
    } else if (i == 2) {
      SetRect(g_bar[i].Resolve(), right - edge - done, bottom - edge, right - edge, bottom);
    } else if (i == 3) {
      SetRect(g_bar[i].Resolve(), left, bottom - edge - done, left + edge, bottom - edge);
    } else {
      SetRect(g_bar[i].Resolve(), left + edge, top, left + edge + done, top + edge);
    }
  }
}

// The same bar as one picture with all its steps, in a gadget uhcShipsDial: 1024 x 512 with 130 of 75 x 48, each in a cell of 76 x
// 49, 13 in a row from the top left; the first one empty and the last one full.
void ShowBarStep(std::int32_t handle, float share) {
  constexpr std::int32_t kSteps = 130, kInRow = 13;
  static std::int32_t lastHandle = 0, lastStep = -1;
  const std::int32_t step = share >= 1.0f ? kSteps - 1
                                          : (std::min)(static_cast<std::int32_t>(std::lround((std::max)(share, 0.0f) * (kSteps - 1))),
                                                       kSteps - 2);
  void* gadget = uhc::ui::Gadget(handle, uhc::ui::kAnyGadget);
  if (gadget == nullptr || (handle == lastHandle && step == lastStep)) {
    return;
  }
  lastHandle = handle;
  lastStep = step;
  const float left = static_cast<float>(step % kInRow * 76), top = static_cast<float>(step / kInRow * 49);
  VirtualAt<void(__thiscall*)(void*, float, float, float, float)>(gadget, 0xD8)(gadget, left / 1024.0f, top / 512.0f,
                                                                                (left + 75.0f) / 1024.0f, (top + 48.0f) / 512.0f);
}

// The bar for the shown player. Its gadgets are the stock bar's own, so the game hides and deletes them with it.
void ApplyShipments(const char* player, std::int32_t playerId) {
  const std::int32_t dial = g_dial.Resolve();
  const void* ring = dial != 0 ? nullptr : uhc::ui::Gadget(g_ring.Resolve(), uhc::ui::kAnyGadget);
  if (dial == 0 && ring == nullptr) {
    return;
  }
  const float share = kShipmentShare(player);
  static bool logged = false;
  if (!logged) {
    logged = true;
    uhc::Log(L"minUILayout: the shipments' bar runs (player %d, %.0f%% of the next one)", playerId, share * 100.0f);
  }
  if (dial != 0) {
    ShowBarStep(dial, share);
  } else {
    PlaceBar(ring, share);
  }
}

// legacyMinUI: the layout's other arrangement (off: the one the files show).
bool g_legacy = false;
struct Pair {
  Named now, old;
};
struct Moved {
  Named gadget, place;    // place: the hidden gadget uhcLegacy-<name>
  std::int32_t home = 0;  // the handle whose own place x, y is
  std::int32_t x = 0, y = 0, width = 0;
  bool wide = false;  // takes the place's width too, with what is inside kept in the middle
  bool city = false;  // of the flag and the shipments, which the home city's cards would cover
};
std::vector<Pair> g_legacyPairs;
std::vector<Moved> g_legacyMoved;
Named g_cityHeader{"homecitytransportpanel-header"};
Named g_cityPlace{"uhcLegacy-uhcPopulationOld"}, g_cityOpen{"uhcLegacy-cityOpen"};  // their box, and with the city open
std::vector<Named> g_legacyHolders;  // the resource panels, two per pair: as large as the arrangement that shows

void NameLegacy() {
  g_legacyPairs.push_back({{"uhcPopulation"}, {"uhcPopulationOld"}});
  g_legacyPairs.push_back({{"uhcAgeBoard"}, {"uhcAgeBoardOld"}});
  for (const char* kind : {"default", "advanced"}) {
    for (const char* culture : {"Eur", "Asi", "Nat"}) {
      const std::string panel = std::string("SettlerCountDialog-") + kind + "Panel" + culture + "Min";
      for (const char* war : {"preGW", "postGW"}) {
        const std::string end = std::string(1, kind[0]) + culture + war;
        g_legacyPairs.push_back({{"uhcBarNew" + end}, {"uhcBarOld" + end}});
        g_legacyHolders.push_back({panel + "-" + war});
        g_legacyHolders.push_back({panel});
      }
    }
  }
  std::vector<std::string> names = {"unitselectionpanel", "uhcPowersMiddle", "uimain-homeCityToggle", "shipsTimerFG",
                                    "shipsTimerBG", "shipsDisplay", "uimain-Score", "titleBarPanel-text2",
                                    "uimain-AgeAdvBG", "uimain-AgeAdvFG", "idleVillagerBanner",
                                    "objectivesDialogButton"};
  for (int k = 0; k < 9; ++k) {
    names.push_back("armyBanner-unfurled" + std::to_string(k));
  }
  names.push_back("uhcPopulationOld");
  for (const std::string& name : names) {
    Moved moved{{name}, {"uhcLegacy-" + name}};
    moved.city = name == "uimain-homeCityToggle" || name.compare(0, 5, "ships") == 0 || name == "uhcPopulationOld";
    g_legacyMoved.push_back(moved);
  }
  // The home city's header stands over the age, which is wider there.
  Moved header{{"homecitytransportpanel-header"}, {"uhcLegacy-homecitytransportpanel-header"}};
  header.wide = true;
  g_legacyMoved.push_back(header);
}

// A gadget and its children, by pixels.
void MoveTo(void* gadget, std::int32_t x, std::int32_t y) {
  const Step step{0.0f, 0.0f, x - Field<std::int32_t>(gadget, 0x30), y - Field<std::int32_t>(gadget, 0x34)};
  if (step.x != 0 || step.y != 0) {
    VirtualAt<void(__thiscall*)(void*, const void*)>(gadget, 0x3C)(gadget, &step);
  }
}

void SetWidth(std::int32_t handle, const void* gadget, std::int32_t left, std::int32_t right) {
  SetRect(handle, left, Field<std::int32_t>(gadget, 0x34), right, Field<std::int32_t>(gadget, 0x44));
}

// How far the flag and the shipments stand from their place: while the home city is open, at the gadget uhcLegacy-cityOpen.
POINT CityOpenShift() {
  const void* from = uhc::ui::Gadget(g_cityPlace.Resolve(), uhc::ui::kAnyGadget);
  const void* to = uhc::ui::Gadget(g_cityOpen.Resolve(), uhc::ui::kAnyGadget);
  if (from == nullptr || to == nullptr || uhc::ui::ShownState(g_cityHeader.Resolve()) != 1) {
    return {0, 0};
  }
  return {Field<std::int32_t>(to, 0x30) - Field<std::int32_t>(from, 0x30),
          Field<std::int32_t>(to, 0x34) - Field<std::int32_t>(from, 0x34)};
}

void ApplyLegacy() {
  if (g_legacyMoved.empty()) {
    return;
  }
  const bool layout = UhcMinLayoutOn();
  const bool on = g_legacy && layout;
  static bool used = false;
  if (!on && !used) {
    return;
  }
  used = on;
  // Their own places first, all of them: some are inside another, and move with it.
  for (Moved& moved : g_legacyMoved) {
    const std::int32_t handle = moved.gadget.Resolve();
    const void* gadget = uhc::ui::Gadget(handle, uhc::ui::kAnyGadget);
    if (on && gadget != nullptr && moved.home != handle) {
      moved.home = handle;
      moved.x = Field<std::int32_t>(gadget, 0x30);
      moved.y = Field<std::int32_t>(gadget, 0x34);
      moved.width = Field<std::int32_t>(gadget, 0x40) - moved.x;
    }
  }
  const POINT open = on ? CityOpenShift() : POINT{0, 0};
  for (Moved& moved : g_legacyMoved) {
    const std::int32_t handle = moved.gadget.Resolve();
    void* gadget = uhc::ui::Gadget(handle, uhc::ui::kAnyGadget);
    if (gadget == nullptr || moved.home != handle) {
      continue;  // one made after the last move is in its own place
    }
    const void* place = on ? uhc::ui::Gadget(moved.place.Resolve(), uhc::ui::kAnyGadget) : nullptr;
    if (moved.wide) {
      const std::int32_t left = Field<std::int32_t>(gadget, 0x30), right = Field<std::int32_t>(gadget, 0x40);
      const std::int32_t to = place != nullptr ? Field<std::int32_t>(place, 0x30) : moved.x;
      const std::int32_t end = place != nullptr ? Field<std::int32_t>(place, 0x40) : moved.x + moved.width;
      if (left != to || right != end) {
        const std::int32_t inner = (left + right - moved.width) / 2;  // its own width again, then the move, then the new one
        SetWidth(handle, gadget, inner, inner + moved.width);
        MoveTo(gadget, (to + end - moved.width) / 2, moved.y);
        SetWidth(handle, gadget, to, end);
      }
    } else if (place != nullptr) {
      MoveTo(gadget, Field<std::int32_t>(place, 0x30) + (moved.city ? open.x : 0),
             Field<std::int32_t>(place, 0x34) + (moved.city ? open.y : 0));
    } else {
      MoveTo(gadget, moved.x, moved.y);
    }
  }
  if (!layout) {
    return;  // the rest belongs to the minimized interface, and went with it
  }
  for (std::size_t i = 0; i < g_legacyPairs.size(); ++i) {
    Pair& pair = g_legacyPairs[i];
    const std::int32_t show = (on ? pair.old : pair.now).Resolve(), hide = (on ? pair.now : pair.old).Resolve();
    if (show == 0 || hide == 0) {
      continue;
    }
    uhc::ui::Show(hide, false);
    uhc::ui::Show(show, true);
    const std::size_t holder = 2 * (i - 2);  // the first two pairs have none
    const void* size = uhc::ui::Gadget(show, uhc::ui::kAnyGadget);
    for (std::size_t k = holder; i >= 2 && size != nullptr && k < holder + 2; ++k) {
      SetRect(g_legacyHolders[k].Resolve(), Field<std::int32_t>(size, 0x30), Field<std::int32_t>(size, 0x34),
              Field<std::int32_t>(size, 0x40), Field<std::int32_t>(size, 0x44));
    }
  }
}

void OnLegacySwitch(bool on) {
  g_legacy = on;
  uhc::Log(L"legacyMinUI: %ls from the options menu", on ? L"on" : L"off");
}

// The filter button's pictures, again each time the game gives it another button set (0x5BE665 makes new drawables).
void ApplyFilterButton() {
  static std::int32_t doneHandle = 0, doneFilter = -1;
  static const void* doneState = nullptr;
  const char* screen = g_mapButtons.Resolve() == 0 ? nullptr : Screen();
  if (screen == nullptr) {
    return;
  }
  const std::int32_t handle = Field<std::int32_t>(screen, kScreenFilter);
  const std::int32_t filter = Field<std::int32_t>(screen, kScreenFilterNow);
  const char* button = static_cast<const char*>(uhc::ui::Gadget(handle, uhc::ui::kAnyGadget));
  if (button == nullptr || filter < 0 || filter > 2 ||
      Field<std::uint32_t>(button, 0) != kStateButton) {
    return;
  }
  void* const* states = Field<void* const*>(button, kStates);
  const std::int32_t count = Field<std::int32_t>(button, kStateCount);
  if (states == nullptr || count <= 0 || (handle == doneHandle && filter == doneFilter && states[0] == doneState)) {
    return;
  }
  constexpr const wchar_t* kFilters[] = {L"all", L"military", L"econ"};
  constexpr const wchar_t* kStateNames[] = {L"normal", L"depressed", L"active", L"active"};  // +18h to +24h of the set
  for (std::int32_t i = 0; i < count && i < 4; ++i) {
    if (states[i] != nullptr && Field<std::uint32_t>(states[i], 0) == kUiDrawable) {
      wchar_t path[48];
      swprintf_s(path, L"ui\\ingame\\uhc_map_%ls_%ls", kFilters[filter], kStateNames[i]);
      SetPicture(states[i], path);
    }
  }
  doneHandle = handle;
  doneFilter = filter;
  doneState = states[0];
  static int logged = 0;
  if (g_log || logged < 3) {
    ++logged;
    uhc::Log(L"minUILayout: the minimap's filter button shows uhc_map_%ls (%d states)", kFilters[filter], count);
  }
}

// What follows the shown player ([game+3C0h]): the shipments' bar, the age bar; and the filter button, the powers' row
// and the chat's place.
void ApplyBars() {
  const char* game = Game();
  if (!g_bars || World(game) == nullptr) {
    return;
  }
  const bool on = UhcMinLayoutOn();
  if (on) {
    ApplyFilterButton();
  }
  const DWORD now = GetTickCount();
  if (now - g_lastBars < kBarsMs) {
    return;
  }
  g_lastBars = now;
  static bool used = false;
  if (!on) {
    if (used) {
      g_ageBarLent.GiveBack();
      g_ageBoxLent.GiveBack();
      PlaceChat(false);
    }
    return;
  }
  used = true;
  const std::int32_t playerId = Field<std::int32_t>(game, 0x3C0);
  const char* player = playerId < 0 ? nullptr : kPlayerById(World(game), playerId);
  if (player == nullptr) {
    return;
  }
  ApplyShipments(player, playerId);
  ApplyAge(player);
  ApplyAgeBoard();
  CentrePowers();
  PlaceChat(true);
}

uhc::ui::SecondPlaces g_narrow("uhcSeventhLegacy", "unitselectionpanel");

// What the grid's seventh column (commandPages) changes around it. The row of the building's queue that lies on the grid makes the
// grid's round corner a square one; with the column that corner is one cell further left, and the piece would stand on the wood. And
// with legacyMinUI the unit panel, which stands against the grid, gives up that width: the layout has the places of its pieces.
void ApplySeventhColumn(bool column, bool narrowed) {
  static Named corners[] = {{"uhcFrame-Queue0UnderLeft"}, {"uhcFrame-Queue1UnderLeft"}, {"uhcFrame-Queue2UnderLeft"}};
  static Named rows[] = {{"trainsandcontains-row0"}, {"trainsandcontains-row1"}, {"trainsandcontains-row2"}};
  static Named grid{kCommandPanel}, unit{"unitselectionpanel"};
  static bool used = false;
  if (!column && !used) {
    return;
  }
  used = column;
  const void* board = uhc::ui::Gadget(grid.Resolve(), uhc::ui::kAnyGadget);
  for (std::size_t i = 0; i < std::size(rows); ++i) {
    const void* row = uhc::ui::Gadget(rows[i].Resolve(), uhc::ui::kAnyGadget);
    if (board != nullptr && row != nullptr) {
      uhc::ui::Show(corners[i].Resolve(), !column || Field<std::int32_t>(row, 0x44) + 2 < Field<std::int32_t>(board, 0x34));
    }
  }
  if (narrowed || g_narrow.Apply(column && g_legacy)) {
    kUpdateGadget(uhc::ui::Manager(), unit.Resolve());  // it puts the portraits in the middle of the new width
  }
}

void BeforePresent() {
  if (g_bars && World(Game()) != nullptr && uhc::ui::Manager() != nullptr) {
    const bool column = uhc::SeventhColumnShown() && UhcMinLayoutOn();
    // The unit panel is as wide as it was before legacyMinUI may move it, and gets narrower only after that.
    const bool narrowed = !(column && g_legacy) && g_narrow.Apply(false);
    ApplyLegacy();
    ApplySeventhColumn(column, narrowed);
  }
  ApplySelection();
  ApplyBars();
}

using ShowFn = void(__fastcall*)(void* manager, void* edx, std::int32_t handle);
const auto kShow = reinterpret_cast<ShowFn>(0x00447F7B);

// The screen's own call that shows the command panel: left out while the key keeps that gadget hidden.
void __fastcall ShowCommandPanel(void* manager, void* edx, std::int32_t handle) {
  static bool reached = false;
  if (!reached) {
    reached = true;
    uhc::Log(L"hook reached: minUILayout command panel show (0x4543A1)");
  }
  for (const Named& gadget : g_gadgets) {
    if (gadget.hiddenByKey && gadget.handle == handle) {
      return;
    }
  }
  kShow(manager, edx, handle);
}

// The game's calls that show the selection panel. It shows it each time the selection is marked as changed, which a unit's
// death anywhere does: with nothing selected the panel would be there until the next Present, one frame per death.
void __fastcall ShowSelectionPanel(void* manager, void* edx, std::int32_t handle) {
  static bool reached = false;
  if (!reached) {
    reached = true;
    uhc::Log(L"hook reached: minUILayout selection panel show (0x4D6EE7)");
  }
  const char* game = Game();
  if (World(game) != nullptr && UhcMinLayoutOn()) {
    const char* selection = kSelectionOfGame(game);
    for (Named& gadget : g_gadgets) {
      if (!gadget.ownOnly && gadget.Resolve() == handle && (selection == nullptr || Field<std::int32_t>(selection, 0x08) <= 0)) {
        gadget.hiddenByKey = true;
        uhc::ui::Show(handle, false);
        return;
      }
    }
  }
  kShow(manager, edx, handle);
}

// The populations of the shown player: the units of its list ([player+0F8h], count +0FCh) that live (state byte
// [unit+88h] from 8), garrisoned ones too, each by its player proto's PopulationCount [proto+0D8h].
void Tick(char* world, std::int32_t deltaMs) {
  const char* game = Game();
  if (game == nullptr || world == nullptr) {
    return;
  }
  const std::int32_t playerId = Field<std::int32_t>(game, 0x3C0);
  const bool fresh = world != g_world || playerId != g_player;
  g_elapsed += deltaMs;
  if (!fresh && g_elapsed < kTickMs) {
    return;
  }
  g_elapsed = 0;
  g_world = world;
  g_player = playerId;
  g_villagers = g_military = 0;
  const char* player = playerId < 0 ? nullptr : kPlayerById(world, playerId);
  const std::int32_t* ids = player == nullptr ? nullptr : Field<const std::int32_t*>(player, 0xF8);
  const std::int32_t count = player == nullptr ? 0 : Field<std::int32_t>(player, 0xFC);
  if (ids != nullptr && count > 0 && count <= kMaxUnits) {
    for (std::int32_t i = 0; i < count; ++i) {
      const char* unit = ids[i] < 0 ? nullptr : kUnitById(world, ids[i]);
      const char* proto = unit == nullptr || Field<std::uint8_t>(unit, 0x88) < 8 ? nullptr
                                                                                : Field<const char*>(unit, 0x5C);
      const std::int32_t population = proto == nullptr ? 0 : Field<std::int32_t>(proto, 0xD8);
      if (population <= 0) {
        continue;
      }
      if (g_villagerType >= 0 && kProtoIsType(proto, g_villagerType)) {
        g_villagers += population;
      } else if (g_militaryType >= 0 && kProtoIsType(proto, g_militaryType)) {
        g_military += population;
      }
    }
  }
  if (fresh) {
    uhc::Log(L"minUILayout: player %d: population %d of villagers, %d military (stored x%d)", playerId, g_villagers,
             g_military, uhc::unitinfo::PopulationScale());
  }
  if (!g_present) {
    ApplySelection();
    ApplyBars();
  }
}

bool PopulationRef(uhc::DataRefValue* value, std::int32_t population) {
  if (value == nullptr || value->type != uhc::kDataRefString) {
    return false;
  }
  const double real = static_cast<double>(population) / uhc::unitinfo::PopulationScale();
  wchar_t text[32];
  swprintf_s(text, L"%.2f", real);
  for (size_t n = wcslen(text); n > 0 && (text[n - 1] == L'0' || text[n - 1] == L'.'); --n) {
    const bool point = text[n - 1] == L'.';
    text[n - 1] = L'\0';
    if (point) {
      break;
    }
  }
  const wchar_t* source = text;
  kBStringAssign(&value->text, &source, -1, -1);
  return true;
}
bool __stdcall VillagerPopRef(uhc::DataRefValue* value) { return PopulationRef(value, g_villagers); }
bool __stdcall MilitaryPopRef(uhc::DataRefValue* value) { return PopulationRef(value, g_military); }

}  // namespace

extern "C" {

bool __stdcall UhcMinLayoutOn() { return g_marker.Resolve() != 0; }

// The bottoms of the notice, with and without a selection (+34h, +38h), in pixels.
void __stdcall UhcPlaceNotice(char* notice) {
  const void* line = uhc::ui::Gadget(g_noticeBottom.Resolve(), uhc::ui::kAnyGadget);
  if (line != nullptr) {
    *reinterpret_cast<std::int32_t*>(notice + 0x34) = *reinterpret_cast<std::int32_t*>(notice + 0x38) =
        Field<std::int32_t>(line, 0x34);
  }
}

}  // extern "C"

namespace uhc {

Outcome ApplyMinUiLayout(const Config& config) {
  const Config::Args* args = config.First("minUILayout");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (std::size_t i = 0; i < args->size(); ++i) {
    const std::string& arg = (*args)[i];
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else if (_stricmp(arg.c_str(), "selection") == 0 && i + 1 < args->size()) {
      g_gadgets.push_back(Named{(*args)[++i]});
    } else {
      Log(L"minUILayout: bad argument %hs (expected [selection <gadget>]... [log]); not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (g_gadgets.empty()) {
    g_gadgets.push_back(Named{"unitselectionpanel"});
    g_gadgets.push_back(Named{kCommandPanel});
  }
  for (Named& gadget : g_gadgets) {
    gadget.ownOnly = _stricmp(gadget.name.c_str(), kCommandPanel) == 0;
  }
  if (!ui::VerifyUiGadgets("minUILayout") || !ui::VerifyUiShow("minUILayout") ||
      !VerifyAll("minUILayout", {&sites::kMapViewInset, &sites::kCommandPanelShow, &sites::kGadgetUpdate, &sites::kUiFindAnywhere,
                                 &sites::kSelectionOfGame, &sites::kUnitById, &sites::kPlayerById, &sites::kIsA,
                                 &sites::kBStringAssign})) {
    return Outcome::kFailed;
  }
  if (!RequestAbstractUnitType("AbstractVillager", &g_villagerType) ||
      !RequestAbstractUnitType("Military", &g_militaryType)) {
    return Outcome::kFailed;
  }
  if (!AddDataRef(L"uhcVillagerPop", kDataRefString, &VillagerPopRef) ||
      !AddDataRef(L"uhcMilitaryPop", kDataRefString, &MilitaryPopRef) || !AddWorldTick(&Tick) ||
      !WriteJmp(sites::kMapViewInset.va + 0x28, reinterpret_cast<const void*>(&UhcMapViewInset), 8) ||
      !WriteCall(sites::kCommandPanelShow.va + 0x0D, reinterpret_cast<const void*>(&ShowCommandPanel))) {
    return Outcome::kFailed;
  }
  if (!VerifyAll("minUILayout", {&sites::kSelectionPanelShow, &sites::kSelectionPanelShowReplay,
                                 &sites::kSelectionPanelShowScreen}) ||
      !WriteCall(sites::kSelectionPanelShow.va + 0x0D, reinterpret_cast<const void*>(&ShowSelectionPanel)) ||
      !WriteCall(sites::kSelectionPanelShowReplay.va + 0x0D, reinterpret_cast<const void*>(&ShowSelectionPanel)) ||
      !WriteCall(sites::kSelectionPanelShowScreen.va + 0x0D, reinterpret_cast<const void*>(&ShowSelectionPanel))) {
    Log(L"minUILayout: the unit panel flashes when a unit dies with nothing selected");
  }
  if (!VerifyAll("minUILayout", {&sites::kNoticePlace}) ||
      !WriteJmp(sites::kNoticePlace.va + 0x38, reinterpret_cast<const void*>(&UhcNoticePlace), 9)) {
    Log(L"minUILayout: the game's notice stays over the flag");
  }
  // Checked apart: without them the layout works, with no shipments' bar, the stock age bar and the stock filter button.
  g_bars = VerifyAll("minUILayout", {&sites::kShipmentShare, &sites::kBStringFromWide, &sites::kBStringFree,
                                     &sites::kDrawableSetPath, &sites::kDrawableSetTexture, &sites::kAgeBarCut,
                                     &sites::kGadgetMove, &sites::kGadgetSetRect, &sites::kButtonSetStates});
  if (!g_bars) {
    Log(L"minUILayout: no shipments' bar, no pictures of the age bar and the filter button, no centred powers");
  }
  g_present = AddD3D9Observer({nullptr, nullptr, &BeforePresent, nullptr}, "minUILayout");
  if (!g_present) {
    Log(L"minUILayout: no Present observer; the gadgets are set from the world update (not while paused)");
  }
  std::string names;
  for (const Named& gadget : g_gadgets) {
    names += (names.empty() ? "" : ", ") + gadget.name;
  }
  Log(L"minUILayout: with a gadget %hs in the layout: the map view fills the screen, and "
      L"%hs show only with a selection; {uhcVillagerPop} and {uhcMilitaryPop} added (interface only)",
      kMarker, names.c_str());
  return Outcome::kApplied;
}

// legacyMinUI: minUILayout's other arrangement. It needs that key: with it off the choice does nothing.
Outcome ApplyLegacyMinUi(const Config& config) {
  if (config.First("legacyMinUI") == nullptr) {
    return Outcome::kNotConfigured;
  }
  if (!g_bars || !g_present) {
    Log(L"legacyMinUI: it needs minUILayout, which is not applied");
    return Outcome::kFailed;
  }
  NameLegacy();
  g_legacy = true;
  const bool follows = FollowMenuSwitch("legacyMinUI", &OnLegacySwitch, &g_legacy);
  Log(L"legacyMinUI: the resources beside the minimap, the population and the home city over them%ls",
      !follows   ? L""
      : g_legacy ? L"; on in the options menu"
                 : L"; off in the options menu");
  return Outcome::kApplied;
}

}  // namespace uhc
