// lobbyDecks: build and change the decks of the chosen home city in the LAN game setup lobby.
//
// Stock offers the deck builder only on the home city screens (the ESO page AMPHCPage, the skirmish home city
// screen): a player who wants another deck must leave the lobby. This key opens the same deck builder over the lobby,
// for the home city the local player chose, from a "Decks" button in the player's own slot.
//
// - The buttons: a pack adds one hidden button per slot to the lobby's layout, mpsetup-player<N>-Decks. At each slot
//   refresh (0x77539F, run when a slot's settings change) the local player's slot shows its button, enabled while
//   the player is not Ready (setting 61h + 18h*slot); the other slots hide theirs.
// - The click: the lobby page's message handler (0x8B9846) gets the click (type 2) on the button. The helper loads
//   the slot's home city file (the setting HCFilename, 64h + 18h*slot) as AMPHCPage's loadHomeCity 0x778FB8 does: a
//   new BHomeCity with the slot's civ (56h + 18h*slot), the load 0x62D844 from the home city directory and its
//   finish 0x633C91. It makes a HomeCityUI (the factory 0x86834C) on the lobby page, gives it the home city
//   (setHomeCity 0x867F80) and opens it in the deck builder's mode (2) as AMPHCPage's 0x778F62 does: the snapshot
//   0x8681E2 for Cancel, the mode [ui+1B4h], the show (vtable +54h). Its z (kUiZ) puts it above the lobby's
//   gadgets, and the lobby's own panel is hidden while it is open, so the lobby (Ready among it) takes no click.
// - The deck builder finds its home city through FUN_0040319F, the home city of the top mode (0x40750F), which is 0
//   for the lobby's mode (type 5). While the builder is open the hook at the last case of 0x40750F returns this home
//   city for a type 5 mode.
// - OK saves the file to disk (0x868860 -> 0x868559 -> BHomeCity::save 0x859B8E: outside ESO the save is local and
//   at once), Cancel puts the decks back from the snapshot; both set the mode back to 0 and lay out the panels
//   (0x867525), where the helper hides the HomeCityUI. The game start reads the player's home city file again
//   (FUN_0070904B), and the lobby sends that file to the other machines then, so the new decks are the ones played.
//
// Nothing reaches the simulation but the decks of the home city file, which the player could change on the home
// city screen anyway.
#include <windows.h>

#include <cstdint>
#include <string>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../uigadgets.h"

namespace uhc {
namespace {

struct GameString {
  wchar_t* text = nullptr;
};

using StringCtorFn = GameString*(__thiscall*)(GameString*, const wchar_t*);
using StringDtorFn = void(__thiscall*)(GameString*);
using SettingGetIntFn = bool(__thiscall*)(void* settings, int id, int* out);
using SettingGetBoolFn = bool(__thiscall*)(void* settings, int id, bool* out);
using SettingGetStringFn = bool(__thiscall*)(void* settings, int id, GameString* out);
using AllocFn = void*(__cdecl*)(std::uint32_t size);
using HcCtorFn = void*(__thiscall*)(void* hc);
using HcLoadFn = bool(__thiscall*)(void* hc, int directory, const GameString* file);
using HcFinishFn = bool(__thiscall*)(void* hc, int flag);
using HcDeleteFn = void(__thiscall*)(void* hc, int flags);
using UiFactoryFn = int*(__cdecl*)(int* out, const char* name, int parent, const char* file, int line);
using HandleFn = void*(__cdecl*)(int handle);
using ReleaseFn = void(__cdecl*)(int handle);
using SetHomeCityFn = void(__thiscall*)(void* ui, void* hc);
using UiMethodFn = void(__thiscall*)(void* ui);
using EnableFn = void(__thiscall*)(void* gadget, bool enabled);
using SetZFn = void(__thiscall*)(void* gadget, int z);

const auto kStringCtor = reinterpret_cast<StringCtorFn>(0x00401A12);
const auto kStringDtor = reinterpret_cast<StringDtorFn>(0x004010CA);
const auto kSettingGetInt = reinterpret_cast<SettingGetIntFn>(0x00A2639F);
const auto kSettingGetBool = reinterpret_cast<SettingGetBoolFn>(0x00A263B3);
const auto kSettingGetString = reinterpret_cast<SettingGetStringFn>(0x00A263C7);
const auto kAlloc = reinterpret_cast<AllocFn>(0x00401398);
const auto kHcCtor = reinterpret_cast<HcCtorFn>(0x00632E10);
const auto kHcLoad = reinterpret_cast<HcLoadFn>(0x0062D844);
const auto kHcFinish = reinterpret_cast<HcFinishFn>(0x00633C91);
const auto kUiFactory = reinterpret_cast<UiFactoryFn>(0x0086834C);
const auto kDialogFromHandle = reinterpret_cast<HandleFn>(0x00449057);
const auto kRelease = reinterpret_cast<ReleaseFn>(0x0040431B);
const auto kSetHomeCity = reinterpret_cast<SetHomeCityFn>(0x00867F80);
const auto kSnapshot = reinterpret_cast<UiMethodFn>(0x008681E2);
const auto kEnable = reinterpret_cast<EnableFn>(0x00AB5B91);
const auto kSetZ = reinterpret_cast<SetZFn>(0x00593954);

constexpr std::uint32_t kGame = 0x00C66234;        // [game+140h] the database, [db+5D74h] the random civ
constexpr std::uint32_t kCivContext = 0x00C66240;  // [[+0C1A0h]+28h] the civ a home city loads with
constexpr std::uint32_t kHcDirectory = 0x00D6FD50;

constexpr int kSlots = 8;
constexpr int kModeLobby = 5;         // the LAN game setup's mode type [mode+0Ch]
constexpr int kOwnerSkirmish = 2;     // [ui+1B0h] as the skirmish home city screen sets it: no ESO
constexpr int kModeDeckBuilder = 2;   // [ui+1B4h]
// The HomeCityUI's z among the lobby page's gadgets ([gadget+60h], set by 0x593954). Its init puts its panels at
// z - 1 and z - 2, so it must come before the first setHomeCity: above the lobby's slots and settings (11) and its
// home city picker (25), under its launch countdown (51).
constexpr int kUiZ = 40;

// The lobby page: +0Ch its gadget, +538h the settings, +544h the local slot, slots at +154h + 7Ch*i.
// A slot: +0Ch the settings, +18h its index. Settings of slot s: Civ 56h, Ready 61h, HCFilename 64h (+ 18h*s).
template <typename T>
T& At(void* base, std::uint32_t offset) {
  return *reinterpret_cast<T*>(static_cast<std::uint8_t*>(base) + offset);
}

bool ReadInt(const void* address, int* out) {
  __try {
    *out = *static_cast<const volatile int*>(address);
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

std::uint8_t* g_page = nullptr;  // the lobby page last seen by the message hook
int g_buttons[kSlots] = {};      // the Decks buttons' handles (0: not looked up, or none)
bool g_noButtons = false;        // logged once: the layout has no Decks button
int g_uiHandle = 0;              // the lobby's HomeCityUI
std::uint8_t* g_uiPage = nullptr;
void* g_hc = nullptr;            // the home city the deck builder edits (kept until the next one)
bool g_open = false;             // the deck builder is open over the lobby
bool g_closing = false;          // closed: g_open ends at the page's next message
int g_panelHidden = 0;           // the lobby's own panel, hidden while the builder is open

// The lobby layout's panel with the slots, the chat, the settings and Leave Game. The deck builder's top bar lets it
// show through (and take clicks there), so it is hidden while the builder is open and shown again when it closes.
// A layout without it keeps the lobby visible behind the builder.
constexpr const char* kLobbyPanel = "mpsetup-page-gamesetup";

void* Settings(std::uint8_t* page) {
  int value = 0;
  return ReadInt(page + 0x538, &value) ? reinterpret_cast<void*>(value) : nullptr;
}

int LocalSlot(std::uint8_t* page) {
  int value = -1;
  return ReadInt(page + 0x544, &value) ? value : -1;
}

bool Ready(void* settings, int slot) {
  bool ready = false;
  return kSettingGetBool(settings, 0x61 + 0x18 * slot, &ready) && ready;
}

int Button(int slot) {
  if (slot < 0 || slot >= kSlots) {
    return 0;
  }
  if (g_buttons[slot] == 0 || ui::Gadget(g_buttons[slot], ui::kAnyGadget) == nullptr) {
    char name[40];
    wsprintfA(name, "mpsetup-player%d-Decks", slot + 1);
    g_buttons[slot] = ui::FindAnywhere(name);
    if (g_buttons[slot] == 0 && !g_noButtons) {
      g_noButtons = true;
      Log(L"lobbyDecks: the lobby's layout has no %hs button (the pack lobby-decks adds them); nothing shown", name);
    }
  }
  return g_buttons[slot];
}

void* UiObject() {
  if (g_uiHandle == 0) {
    return nullptr;
  }
  void* const ui = kDialogFromHandle(g_uiHandle);
  if (ui != nullptr) {
    kRelease(g_uiHandle);
  }
  return ui;
}

std::wstring SettingString(void* settings, int id) {
  GameString text;
  std::wstring out;
  if (kSettingGetString(settings, id, &text) && text.text != nullptr) {
    out = text.text;
  }
  kStringDtor(&text);
  return out;
}

int SettingInt(void* settings, int id) {
  int value = -1;
  return kSettingGetInt(settings, id, &value) ? value : -1;
}

void* LoadHomeCity(int civ, const std::wstring& file) {
  int* const context = reinterpret_cast<int*>(At<std::uint8_t*>(*reinterpret_cast<void**>(kCivContext), 0xC1A0) + 0x28);
  *context = civ;
  void* hc = kAlloc(0x594);
  if (hc != nullptr) {
    hc = kHcCtor(hc);
  }
  bool loaded = false;
  if (hc != nullptr) {
    At<int>(hc, 0x4C8) = civ;
    GameString name;
    kStringCtor(&name, file.c_str());
    loaded = kHcLoad(hc, *reinterpret_cast<int*>(kHcDirectory), &name) && kHcFinish(hc, 1);
    kStringDtor(&name);
  }
  *context = -1;
  if (hc != nullptr && !loaded) {
    (*reinterpret_cast<HcDeleteFn**>(hc))[0](hc, 1);
    hc = nullptr;
  }
  return hc;
}

void Open(std::uint8_t* page) {
  void* const settings = Settings(page);
  const int slot = LocalSlot(page);
  std::uint8_t* const game = *reinterpret_cast<std::uint8_t**>(kGame);
  std::uint8_t* const db = game != nullptr ? At<std::uint8_t*>(game, 0x140) : nullptr;
  if (settings == nullptr || slot < 0 || slot >= kSlots || db == nullptr || g_open) {
    return;
  }
  if (Ready(settings, slot)) {
    return;
  }
  const int civ = SettingInt(settings, 0x56 + 0x18 * slot);
  const std::wstring file = SettingString(settings, 0x64 + 0x18 * slot);
  if (civ <= 0 || civ == At<int>(db, 0x5D74) || file.empty()) {
    Log(L"lobbyDecks: player %d has no home city of its own (civ %d, file \"%ls\"); the deck builder stays closed",
        slot + 1, civ, file.c_str());
    return;
  }
  void* const hc = LoadHomeCity(civ, file);
  if (hc == nullptr) {
    Log(L"lobbyDecks: player %d's home city file \"%ls\" did not load; the deck builder stays closed", slot + 1,
        file.c_str());
    return;
  }
  void* ui = g_uiPage == page ? UiObject() : nullptr;
  if (ui == nullptr) {
    int handle = 0;
    kUiFactory(&handle, "LobbyDecksHomeCityUI", At<int>(page, 0x0C), "lobbydecks.cpp", 1);
    g_uiHandle = handle;
    g_uiPage = page;
    ui = UiObject();
    if (ui == nullptr) {
      Log(L"lobbyDecks: the HomeCityUI could not be made; the deck builder stays closed");
      (*reinterpret_cast<HcDeleteFn**>(hc))[0](hc, 1);
      g_uiHandle = 0;
      return;
    }
    At<int>(ui, 0x1B0) = kOwnerSkirmish;
    kSetZ(ui, kUiZ);
  }
  void* const old = g_hc;
  g_hc = hc;
  g_open = true;
  g_closing = false;
  kSetHomeCity(ui, hc);
  if (old != nullptr && old != hc) {
    (*reinterpret_cast<HcDeleteFn**>(old))[0](old, 1);
  }
  At<int>(ui, 0x1B0) = kOwnerSkirmish;
  At<int>(ui, 0x210) = 0;  // no listener: AMPHCPage's tells ESO the save is done
  const int panel = ui::FindAnywhere(kLobbyPanel);
  if (panel != 0 && ui::ShownState(panel) == 1) {
    ui::Show(panel, false);
    g_panelHidden = panel;
  }
  ui::Show(g_uiHandle, true);
  kSnapshot(ui);
  At<int>(ui, 0x1B4) = kModeDeckBuilder;
  (*reinterpret_cast<UiMethodFn**>(ui))[0x54 / 4](ui);
  Log(L"lobbyDecks: player %d opened the deck builder for \"%ls\" (civ %d)", slot + 1, file.c_str(), civ);
}

}  // namespace

extern "C" {

int __stdcall UhcLobbyDecksMessage(std::uint8_t* page, int type, int gadget) {
  if (Settings(page) == nullptr) {
    return 0;
  }
  g_page = page;
  if (g_closing) {
    g_open = false;
    g_closing = false;
  }
  if (g_open && (g_uiPage != page || UiObject() == nullptr)) {
    g_open = false;  // the lobby went away, and the builder with it
    g_panelHidden = 0;
  }
  if (type != 2 || gadget == 0) {
    return 0;
  }
  const int slot = LocalSlot(page);
  if (slot < 0 || slot >= kSlots || gadget != Button(slot)) {
    return 0;
  }
  Open(page);
  return 1;
}

void __stdcall UhcLobbyDecksSlotRefresh(std::uint8_t* slotObject) {
  std::uint8_t* const page = g_page;
  void* const settings = At<void*>(slotObject, 0x0C);
  if (page == nullptr || settings == nullptr || Settings(page) != settings) {
    return;
  }
  const int index = At<int>(slotObject, 0x18);
  const int handle = Button(index);
  if (handle == 0) {
    return;
  }
  const bool local = index == LocalSlot(page);
  ui::Show(handle, local);
  if (local) {
    if (void* const button = ui::Gadget(handle, ui::kAnyGadget)) {
      kEnable(button, !Ready(settings, index));
    }
  }
}

void* __stdcall UhcLobbyDecksModeHc(const std::uint8_t* mode) {
  if (!g_open || mode == nullptr || *reinterpret_cast<const int*>(mode + 0x0C) != kModeLobby) {
    return nullptr;
  }
  return g_hc;
}

void __stdcall UhcLobbyDecksLayout(void* ui) {
  if (!g_open || g_closing || ui == nullptr || ui != UiObject() || At<int>(ui, 0x1B4) != 0) {
    return;
  }
  g_closing = true;
  ui::Show(g_uiHandle, false);
  if (g_panelHidden != 0) {
    ui::Show(g_panelHidden, true);
    g_panelHidden = 0;
  }
  Log(L"lobbyDecks: the deck builder closed");
}

void UhcLobbyDecksMessageHook();
void UhcLobbyDecksSlotHook();
void UhcLobbyDecksModeHook();
void UhcLobbyDecksLayoutHook();

}  // extern "C"

Outcome ApplyLobbyDecks(const Config& config) {
  const auto* args = config.First("lobbyDecks");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  if (!args->empty()) {
    Log(L"lobbyDecks: takes no arguments");
    return Outcome::kFailed;
  }
  if (!ui::VerifyUiGadgets("lobbyDecks") || !ui::VerifyUiShow("lobbyDecks")) {
    return Outcome::kFailed;
  }
  if (!VerifyAll("lobbyDecks",
                 {&sites::kLobbyDecksPageMessage, &sites::kLobbyDecksSlotRefresh, &sites::kLobbyDecksModeHc,
                  &sites::kLobbyDecksLayout, &sites::kLobbyDecksHcLoad, &sites::kLobbyDecksHcLoadCall,
                  &sites::kLobbyDecksModeOpen, &sites::kLobbyDecksUiFactory, &sites::kLobbyDecksSetHomeCity,
                  &sites::kLobbyDecksSnapshot, &sites::kLobbyDecksAlloc, &sites::kLobbyDecksHcCtor,
                  &sites::kLobbyDecksGadgetEnable, &sites::kLobbyDecksSettingGetBool, &sites::kLobbyDecksSetZ,
                  &sites::kRandomCivSettingGetInt, &sites::kPlayerIconSettingGet, &sites::kPlayerIconStringCtor,
                  &sites::kPlayerIconStringDtor, &sites::kRandomCivDialogFromHandle,
                  &sites::kRandomCivGadgetRelease, &sites::kRandomCivRandomId})) {
    return Outcome::kFailed;
  }
  if (!WriteJmp(sites::kLobbyDecksPageMessage.va, reinterpret_cast<const void*>(&UhcLobbyDecksMessageHook), 7) ||
      !WriteJmp(sites::kLobbyDecksSlotRefresh.va, reinterpret_cast<const void*>(&UhcLobbyDecksSlotHook), 7) ||
      !WriteJmp(sites::kLobbyDecksModeHc.va + 0x38, reinterpret_cast<const void*>(&UhcLobbyDecksModeHook), 5) ||
      !WriteJmp(sites::kLobbyDecksLayout.va, reinterpret_cast<const void*>(&UhcLobbyDecksLayoutHook), 8)) {
    return Outcome::kFailed;
  }
  Log(L"lobbyDecks: a Decks button in the player's own slot of the LAN lobby opens the deck builder of the chosen "
      L"home city");
  return Outcome::kApplied;
}

}  // namespace uhc
