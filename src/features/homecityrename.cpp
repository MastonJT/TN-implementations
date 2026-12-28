// homeCityRename: rename a home city and its heroes from the single player home city screen.
//
// Stock asks for a home city's name and its hero's (two for some civs) when the city is created, and has no screen
// to change them. This key adds a "Rename" button to the screen's options panel, which opens a dialog with the names
// of the current home city, a "Use Random" button per hero, OK and Cancel.
//
// - The gadgets come from two layouts that a pack adds: uiHomeCityRenameButton.xml, loaded into the options panel
//   (SkirmHCOptions_Background), and uiHomeCityRename.xml, the dialog, loaded into the options dialog itself
//   (UISkirmHCOptionsDlg), hidden. Both load the first time the screen enables its options (0x9B5507, after the
//   dialog's init and at each change of home city). Without the files nothing is added.
// - Rename makes five buttons in the panel, or four where stock hides Customize and leaves its place empty. After each
//   enable, which shows or hides Customize, the ones that show are set out again, centred in the rows of the gadget
//   HomeCityRename-Column.
// - Their messages reach the options dialog's handler 0x9B50D1: 2 a click, 0 Enter in an edit box, 13h a
//   character typed, 15h with 0C9h Tab and with 1Bh Escape. With no field focused the keys reach its key handler
//   0x9B5B98. While the dialog is open its z is above the screen's other panels, so
//   its full screen backdrop takes every other click.
// - The names: the city [hc+14h], the hero [hc+18h], and the first of the further heroes' names [hc+20h] (count +24h),
//   which is what a unit of a second hero shows (FUN_004702DC). The second field shows when the civ starts with
//   such a hero: a stock second monk, or an explorerUnits proto of Type 2; without explorerUnits, also when the city
//   has a second name stored.
// - OK saves through the game's own 0x859B8E, what the deck builder's OK runs: to the file the city was read from
//   ([hc+38h]), so the file keeps its name and the profile still finds it. The writer escapes the text.
// - Use Random reads the table of randomnamesy.xml that the game's generator 0x90F462 uses, without calling it: the
//   generator draws from the synced random numbers, repeats the name shown and does not say when a pool is empty.
//
// The names are display data: every player's home city file travels to the others at a game's start as it does in
// stock, and nothing in the simulation reads them.
#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cwchar>
#include <random>
#include <string>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../uigadgets.h"

extern "C" std::int32_t __stdcall UhcExplorerType(std::int32_t proto);  // unitlists.cpp: -1 when not listed

namespace uhc {
namespace {

struct GameString {
  wchar_t* text = nullptr;
};

using StringCtorFn = GameString*(__thiscall*)(GameString*, const wchar_t*);
using StringDtorFn = void(__thiscall*)(GameString*);
using StringAssignFn = void(__thiscall*)(GameString*, const GameString*);
using StringAppendFn = int(__thiscall*)(void* array, const GameString*);
using LoadLayoutFn = int*(__thiscall*)(void* loader, int* out, const char* file, int parent, int flag);
using FocusFn = void(__cdecl*)(int handle, int flag);
using CurrentHcFn = std::uint8_t*(__thiscall*)(void* game);
using SaveFn = bool(__thiscall*)(void* hc);
using UiMethodFn = void(__thiscall*)(void* ui);
using EnableFn = void(__thiscall*)(void* gadget, bool enabled);
using SetZFn = void(__thiscall*)(void* gadget, int z);
using SetTextFn = void(__thiscall*)(void* edit, const GameString*);
using CivByIdFn = std::uint8_t*(__thiscall*)(void* database, int civ);
using ProtoByNameFn = int(__thiscall*)(void* database, const char* name);

const auto kStringCtor = reinterpret_cast<StringCtorFn>(0x00401A12);
const auto kStringDtor = reinterpret_cast<StringDtorFn>(0x004010CA);
const auto kStringAssign = reinterpret_cast<StringAssignFn>(0x0040196F);
const auto kStringAppend = reinterpret_cast<StringAppendFn>(0x00467722);
const auto kLoadLayout = reinterpret_cast<LoadLayoutFn>(0x005BE14F);
const auto kFocus = reinterpret_cast<FocusFn>(0x00510F81);
const auto kCurrentHc = reinterpret_cast<CurrentHcFn>(0x0040319F);
const auto kSave = reinterpret_cast<SaveFn>(0x00859B8E);
const auto kUiRefresh = reinterpret_cast<UiMethodFn>(0x00867D3F);
const auto kEnable = reinterpret_cast<EnableFn>(0x00AB5B91);
const auto kSetZ = reinterpret_cast<SetZFn>(0x00593954);
const auto kCivById = reinterpret_cast<CivByIdFn>(0x00405C2E);
const auto kProtoByName = reinterpret_cast<ProtoByNameFn>(0x005A2346);

constexpr std::uint32_t kGame = 0x00C66234;      // [game+140h] the database, [game+0BBCh] the name generator
constexpr std::uint32_t kNoGadget = 0x00C672C0;  // [..] the handle of "no gadget"

constexpr const char* kPanel = "SkirmHCOptions_Background";
constexpr const char* kSubmenu = "SkirmManageHCSubMenu";  // the three buttons beside Manage Home Cities
constexpr const char* kColumn[] = {"SkirmHCOptions_SelectButton", "SkirmHCOptions_UpgradeButton",
                                   "SkirmHCOptions_DeckButton", "SkirmHCOptions_CustomizeButton"};
constexpr int kStockButtons = 4;
constexpr const char* kButtonFile = "uiHomeCityRenameButton.xml";
constexpr const char* kDialogFile = "uiHomeCityRename.xml";

constexpr int kHeroes = 2;
constexpr int kDialogZ = 60;           // the options dialog's z while the rename dialog is open (the create dialog's is 50)
constexpr std::size_t kMaxChars = 20;  // the create dialog's limit, for a random name (the edit boxes have their own)

// Message types of a dialog's handler.
constexpr int kEnter = 0;
constexpr int kClick = 2;
constexpr int kTyped = 0x13;    // arg: the character
constexpr int kEditKey = 0x15;  // arg: the virtual key, but 0C9h for Tab
constexpr int kTabArg = 0xC9;
constexpr int kKeyDown = 0x16;  // the key handler's; [event+18h] the virtual key

template <typename T>
T& At(void* base, std::uint32_t offset) {
  return *reinterpret_cast<T*>(static_cast<std::uint8_t*>(base) + offset);
}

bool g_explorerUnits = false;   // this DLL applies explorerUnits, so it knows every second hero
int g_dlg = 0;                  // the options dialog the gadgets were loaded into (its handle)
int g_button = 0;               // the Rename button
int g_root = 0;                 // the rename dialog's root gadget
int g_edits[1 + kHeroes] = {};  // the city's edit box, then the heroes'
int g_random[kHeroes] = {};
int g_second = 0;  // what shows only for a city with a second hero
int g_message = 0;     // a name is empty
int g_characters = 0;  // a name has a character it cannot have
int g_ok = 0;
int g_cancel = 0;
int g_column[kStockButtons + 1] = {};  // the options panel's buttons from top to bottom, the Rename button last
int g_submenu = 0;
int g_pitch = 0;   // pixels from one stock button to the next
int g_top = 0;     // the rows the column is centred in, in pixels; both 0 when the layout does not give them
int g_bottom = 0;
bool g_open = false;
bool g_hasSecond = false;
int g_oldZ = 0;
bool g_noFiles = false;  // logged once

std::uint8_t* Game() { return *reinterpret_cast<std::uint8_t**>(kGame); }

std::uint8_t* Database() {
  std::uint8_t* const game = Game();
  return game == nullptr ? nullptr : At<std::uint8_t*>(game, 0x140);
}

std::wstring Text(const GameString& string) { return string.text == nullptr ? std::wstring() : string.text; }

void Assign(GameString* target, const std::wstring& text) {
  GameString value;
  kStringCtor(&value, text.c_str());
  kStringAssign(target, &value);
  kStringDtor(&value);
}

// The game's XML reader drops the spaces right after an escaped character ("d' Or" is read back as "d'Or").
// A no-break space there is kept, and looks the same.
std::wstring KeepSpaces(std::wstring text) {
  for (std::size_t i = 1; i < text.size(); ++i) {
    if (text[i] == L' ' && std::wcschr(L"'\x00A0", text[i - 1]) != nullptr) {
      text[i] = L'\x00A0';
    }
  }
  return text;
}

// The text without control characters and without spaces at its ends.
std::wstring Clean(const std::wstring& text) {
  std::wstring out;
  for (const wchar_t c : text) {
    if (c >= 0x20 && c != 0x7F) {
      out.push_back(c);
    }
  }
  const std::size_t first = out.find_first_not_of(L" \x00A0\x3000");
  if (first == std::wstring::npos) {
    return std::wstring();
  }
  return out.substr(first, out.find_last_not_of(L" \x00A0\x3000") - first + 1);
}

// The game writes the home city's name into the player's profile with no escaping (the setting gameplayer1homecityname,
// at Play), so an & or a < makes a profile it cannot read: the next start makes a new one and every option is lost.
// A name takes letters and digits of any script, and what names have between them.
bool Forbidden(wchar_t c) {
  if (c == L' ' || c == L'\x00A0' || c == L'-' || c == L'\'' || c == L'\x2019' || c == L'.') {
    return false;
  }
  WORD type1 = 0;
  WORD type3 = 0;
  GetStringTypeW(CT_CTYPE1, &c, 1, &type1);
  GetStringTypeW(CT_CTYPE3, &c, 1, &type3);
  const bool mark = c >= 0x0300 && (type3 & C3_NONSPACING) != 0;  // a combining accent
  return (type1 & (C1_ALPHA | C1_DIGIT)) == 0 && !mark;
}

bool HasForbidden(const std::wstring& text) { return std::any_of(text.begin(), text.end(), Forbidden); }

std::wstring EditText(int handle) {
  void* const edit = ui::Gadget(handle, ui::kEditBox);
  return edit == nullptr ? std::wstring() : Clean(Text(At<GameString>(edit, 0x170)));
}

void SetEditText(int handle, const std::wstring& text) {
  if (void* const edit = ui::Gadget(handle, ui::kEditBox)) {
    GameString value;
    kStringCtor(&value, text.c_str());
    (*reinterpret_cast<SetTextFn**>(edit))[0x80 / 4](edit, &value);
    kStringDtor(&value);
  }
}

// --- The heroes and their names ---

// The civ starts with a hero that shows the home city's first further hero name (FUN_004702DC).
bool StartsWithSecondHero(std::uint8_t* civ) {
  std::uint8_t* const db = Database();
  const int count = At<int>(civ, 0xE8);
  const int* const units = At<int*>(civ, 0xE4);
  for (int i = 0; units != nullptr && i < count; ++i) {
    const int proto = units[2 * i];
    if (proto < 0) {
      continue;
    }
    if (proto == At<int>(db, 0x5E80) || proto == At<int>(db, 0x5E8C) || proto == At<int>(db, 0x5E98) ||
        UhcExplorerType(proto) == 2) {
      return true;
    }
  }
  return false;
}

std::uint8_t* CivOf(void* hc) {
  std::uint8_t* const db = Database();
  const int civ = At<int>(hc, 0x30);
  return db == nullptr || civ < 0 ? nullptr : kCivById(db, civ);
}

bool HasSecondHero(void* hc) {
  std::uint8_t* const civ = CivOf(hc);
  if (civ != nullptr && StartsWithSecondHero(civ)) {
    return true;
  }
  return !g_explorerUnits && At<int>(hc, 0x24) > 0;
}

struct NameArray {
  const GameString* data;
  int count;
  int capacity;
};

struct NameEntry {   // one <civ> of a <protounit> in randomnamesy.xml
  int civ;           // -1: Default
  NameArray parts[4];  // title, firstname, lastname and a fourth: a name is one of each that has any
};
static_assert(sizeof(NameEntry) == 0x34, "the generator's entry");

struct NameProto {
  int proto;
  const NameEntry* entries;
  int count;
  int capacity;
};

const NameEntry* FindPool(int proto, int civ) {
  std::uint8_t* const game = Game();
  std::uint8_t* const generator = game == nullptr ? nullptr : At<std::uint8_t*>(game, 0xBBC);
  if (generator == nullptr || proto < 0) {
    return nullptr;
  }
  const NameProto* const table = At<const NameProto*>(generator, 0x08);
  const int count = At<int>(generator, 0x0C);
  for (int i = 0; table != nullptr && i < count; ++i) {
    if (table[i].proto != proto) {
      continue;
    }
    for (int e = 0; e < table[i].count; ++e) {
      const NameEntry& entry = table[i].entries[e];
      if (entry.civ != civ) {
        continue;
      }
      for (const NameArray& part : entry.parts) {
        if (part.count > 0) {
          return &entry;
        }
      }
    }
    return nullptr;  // the generator reads the first record of a proto only
  }
  return nullptr;
}

// The civ's names: its own under Explorer, as the create dialog uses for every hero; else its own or the default ones
// of a hero it starts with; else those of another listed hero that names this civ; last, Explorer's default ones, which
// the create dialog gives to a civ with none.
const NameEntry* PoolOf(void* hc) {
  std::uint8_t* const db = Database();
  std::uint8_t* const civ = CivOf(hc);
  if (db == nullptr || civ == nullptr) {
    return nullptr;
  }
  const int civId = At<int>(hc, 0x30);
  const int explorer = kProtoByName(db, "Explorer");
  if (const NameEntry* const own = FindPool(explorer, civId)) {
    return own;
  }
  const int* const units = At<int*>(civ, 0xE4);
  for (const int wanted : {civId, -1}) {
    for (int i = 0; units != nullptr && i < At<int>(civ, 0xE8); ++i) {
      const NameEntry* const pool = units[2 * i] == explorer ? nullptr : FindPool(units[2 * i], wanted);
      if (pool != nullptr) {
        return pool;
      }
    }
  }
  std::uint8_t* const generator = At<std::uint8_t*>(Game(), 0xBBC);
  const NameProto* const table = generator == nullptr ? nullptr : At<const NameProto*>(generator, 0x08);
  for (int i = 0; table != nullptr && i < At<int>(generator, 0x0C); ++i) {
    const int type = UhcExplorerType(table[i].proto);
    const NameEntry* const pool = type == 1 || type == 2 ? FindPool(table[i].proto, civId) : nullptr;
    if (pool != nullptr) {
      return pool;
    }
  }
  return FindPool(explorer, -1);
}

std::vector<std::wstring> Names(const NameEntry* pool) {
  std::vector<std::wstring> names;
  if (pool == nullptr) {
    return names;
  }
  names.emplace_back();
  for (const NameArray& part : pool->parts) {
    if (part.data == nullptr || part.count <= 0) {
      continue;
    }
    std::vector<std::wstring> next;
    for (const std::wstring& head : names) {
      for (int i = 0; i < part.count; ++i) {
        next.push_back(head + Text(part.data[i]));
      }
    }
    names.swap(next);
  }
  std::vector<std::wstring> out;
  for (const std::wstring& name : names) {
    std::wstring clean = Clean(name);
    if (!clean.empty() && !HasForbidden(clean)) {
      out.push_back(std::move(clean));
    }
  }
  return out;
}

// A name of the pool that is neither the one shown nor the other hero's. One that fits the field is preferred; a pool of
// longer names gives one cut to it, as the create dialog does. Empty when the pool has no other name.
std::wstring RandomName(const std::vector<std::wstring>& pool, const std::wstring& shown, const std::wstring& other) {
  std::vector<std::wstring> fitting;
  std::vector<std::wstring> cut;
  for (const std::wstring& name : pool) {
    const bool fits = name.size() <= kMaxChars;
    std::wstring usable = fits ? name : Clean(name.substr(0, kMaxChars));
    if (usable != shown && usable != other) {
      (fits ? fitting : cut).push_back(std::move(usable));
    }
  }
  const std::vector<std::wstring>& from = fitting.empty() ? cut : fitting;
  if (from.empty()) {
    return std::wstring();
  }
  static std::mt19937 random{std::random_device{}()};  // not the game's: its numbers are part of the simulation
  return from[std::uniform_int_distribution<std::size_t>(0, from.size() - 1)(random)];
}

// --- The column of buttons ---

// A gadget's rectangle on the screen, in pixels.
int Top(void* gadget) { return At<int>(gadget, 0x34); }
int Bottom(void* gadget) { return At<int>(gadget, 0x44); }

void MoveDown(int handle, int pixels) {
  struct {
    float fx, fy;
    int x, y;
  } const step = {0.0f, 0.0f, 0, pixels};
  if (void* const gadget = pixels == 0 ? nullptr : ui::Gadget(handle, ui::kAnyGadget)) {
    using MoveFn = void(__thiscall*)(void* gadget, const void* step);
    (*reinterpret_cast<MoveFn**>(gadget))[0x3C / 4](gadget, &step);  // its children too
  }
}

void LoadColumn(void* dlg, void* dialogRoot) {
  g_top = g_bottom = g_pitch = 0;
  for (int i = 0; i < kStockButtons; ++i) {
    g_column[i] = ui::FindChild(dlg, kColumn[i]);
  }
  g_column[kStockButtons] = g_button;
  g_submenu = ui::FindChild(dlg, kSubmenu);
  void* const area = ui::Gadget(ui::FindChild(dialogRoot, "HomeCityRename-Column"), ui::kAnyGadget);
  void* const first = ui::Gadget(g_column[0], ui::kAnyGadget);
  void* const second = ui::Gadget(g_column[1], ui::kAnyGadget);
  if (area != nullptr && first != nullptr && second != nullptr && Top(second) > Top(first)) {
    g_top = Top(area);
    g_bottom = Bottom(area);
    g_pitch = Top(second) - Top(first);
  }
}

// Puts the buttons that show one under the other, centred in the panel: no gap where Customize is hidden (a civ
// whose home city has nothing to customize), and the stock distance between them, or less when they would not fit.
void PlaceColumn() {
  void* shown[kStockButtons + 1];
  int handles[kStockButtons + 1];
  int count = 0;
  int heights = 0;
  for (const int handle : g_column) {
    void* const button = ui::Gadget(handle, ui::kAnyGadget);
    if (button != nullptr && ui::ShownState(handle) != 0) {
      heights += Bottom(button) - Top(button);
      handles[count] = handle;
      shown[count++] = button;
    }
  }
  if (g_pitch == 0 || count < 2) {
    return;
  }
  const int stockGap = g_pitch - (Bottom(shown[0]) - Top(shown[0]));
  const int fits = (std::max)((g_bottom - g_top - heights) / (count + 1), 0);
  const int gap = (std::min)(stockGap, fits);
  int y = g_top + (g_bottom - g_top - heights - gap * (count - 1)) / 2;
  for (int i = 0; i < count; ++i) {
    const int height = Bottom(shown[i]) - Top(shown[i]);
    const int by = y - Top(shown[i]);
    MoveDown(handles[i], by);
    if (handles[i] == g_column[0]) {
      MoveDown(g_submenu, by);
    }
    y += height + gap;
  }
}

// --- The dialog ---

int LoadLayout(const char* file, int parent) {
  void* const manager = ui::Manager();
  void* const loader = manager == nullptr ? nullptr : At<void*>(manager, 0xC4);
  if (loader == nullptr || parent == 0) {
    return 0;
  }
  int handle = 0;
  kLoadLayout(loader, &handle, file, parent, 1);
  return ui::Gadget(handle, ui::kAnyGadget) == nullptr ? 0 : handle;
}

void Load(void* dlg) {
  g_dlg = ui::HandleOf(dlg);
  g_open = false;
  g_button = g_root = 0;
  const int panel = ui::FindChild(dlg, kPanel);
  const int root = LoadLayout(kDialogFile, g_dlg);
  void* const gadget = ui::Gadget(root, ui::kAnyGadget);
  if (gadget == nullptr) {
    if (!g_noFiles) {
      g_noFiles = true;
      Log(L"homeCityRename: no data\\%hs (the pack homecity-rename adds it); no Rename button", kDialogFile);
    }
    return;
  }
  ui::Show(root, false);
  g_edits[0] = ui::FindChild(gadget, "HomeCityRename-CityText");
  g_edits[1] = ui::FindChild(gadget, "HomeCityRename-HeroText");
  g_edits[2] = ui::FindChild(gadget, "HomeCityRename-Hero2Text");
  g_random[0] = ui::FindChild(gadget, "HomeCityRename-HeroRandom");
  g_random[1] = ui::FindChild(gadget, "HomeCityRename-Hero2Random");
  g_second = ui::FindChild(gadget, "HomeCityRename-Second");
  g_message = ui::FindChild(gadget, "HomeCityRename-Message");
  g_characters = ui::FindChild(gadget, "HomeCityRename-Characters");
  g_ok = ui::FindChild(gadget, "HomeCityRename-OK");
  g_cancel = ui::FindChild(gadget, "HomeCityRename-Cancel");
  if (g_edits[0] == 0 || g_edits[1] == 0 || g_edits[2] == 0 || g_second == 0 || g_ok == 0 || g_cancel == 0) {
    Log(L"homeCityRename: data\\%hs lacks one of its fields or buttons; no Rename button", kDialogFile);
    return;
  }
  const int holder = LoadLayout(kButtonFile, panel);
  void* const holderGadget = ui::Gadget(holder, ui::kAnyGadget);
  g_button = holderGadget == nullptr ? 0 : ui::FindChild(holderGadget, "HomeCityRename-Open");
  if (g_button == 0) {
    g_button = holder;  // the layout's root is the button itself
  }
  if (g_button == 0) {
    Log(L"homeCityRename: data\\%hs is missing or has no button; no Rename button", kButtonFile);
    return;
  }
  g_root = root;
  LoadColumn(dlg, gadget);
}

void EnableButton(int handle, bool enabled) {
  if (void* const button = ui::Gadget(handle, ui::kAnyGadget)) {
    kEnable(button, enabled);
  }
}

std::uint8_t* HomeCity() {
  std::uint8_t* const game = Game();
  return game == nullptr ? nullptr : kCurrentHc(game);
}

std::wstring SecondName(void* hc) {
  const GameString* const names = At<const GameString*>(hc, 0x20);
  return names != nullptr && At<int>(hc, 0x24) > 0 ? Text(names[0]) : std::wstring();
}

void SetSecondName(void* hc, const std::wstring& name) {
  if (At<int>(hc, 0x24) > 0) {
    Assign(At<GameString*>(hc, 0x20), name);
  } else {
    GameString value;
    kStringCtor(&value, name.c_str());
    kStringAppend(&At<int>(hc, 0x20), &value);
    kStringDtor(&value);
  }
}

// Shows one of the dialog's two messages, or none.
void ShowMessage(int message) {
  ui::Show(g_message, message != 0 && message == g_message);
  ui::Show(g_characters, message != 0 && message == g_characters);
}

void Open(void* dlg) {
  std::uint8_t* const hc = HomeCity();
  if (g_open || hc == nullptr) {
    return;
  }
  g_hasSecond = HasSecondHero(hc);
  SetEditText(g_edits[0], Text(At<GameString>(hc, 0x14)));
  SetEditText(g_edits[1], Text(At<GameString>(hc, 0x18)));
  SetEditText(g_edits[2], g_hasSecond ? SecondName(hc) : std::wstring());
  const std::vector<std::wstring> names = Names(PoolOf(hc));
  EnableButton(g_random[0], !names.empty());
  EnableButton(g_random[1], !names.empty());
  if (names.empty()) {
    Log(L"homeCityRename: randomnamesy.xml has no names for civ %d; Use Random is off", At<int>(hc, 0x30));
  }
  g_oldZ = At<int>(dlg, 0x60);
  kSetZ(dlg, kDialogZ);
  ui::Show(g_root, true);
  ui::Show(g_second, g_hasSecond);
  ShowMessage(0);
  g_open = true;
  kFocus(g_edits[0], 1);
}

void Close(void* dlg) {
  if (!g_open) {
    return;
  }
  g_open = false;
  ui::Show(g_root, false);
  kSetZ(dlg, g_oldZ);
}

void Accept(void* dlg) {
  std::uint8_t* const hc = HomeCity();
  if (hc == nullptr) {
    Close(dlg);
    return;
  }
  const std::wstring old[] = {Text(At<GameString>(hc, 0x14)), Text(At<GameString>(hc, 0x18)), SecondName(hc)};
  std::wstring now[] = {KeepSpaces(EditText(g_edits[0])), KeepSpaces(EditText(g_edits[1])),
                        KeepSpaces(EditText(g_edits[2]))};
  if (!g_hasSecond) {
    now[2] = old[2];
  }
  for (int i = 0; i < (g_hasSecond ? 3 : 2); ++i) {  // pasted; an old name left as it is stays
    if (now[i] != old[i] && HasForbidden(now[i])) {
      now[i].erase(std::remove_if(now[i].begin(), now[i].end(), Forbidden), now[i].end());
      SetEditText(g_edits[i], now[i]);
      ShowMessage(g_characters);
      kFocus(g_edits[i], 1);
      return;
    }
  }
  for (int i = 0; i < 1 + kHeroes; ++i) {
    // A name may stay empty only where the city has none (a second hero whose city was made without one).
    if (now[i].empty() && (i < 2 || !old[i].empty())) {
      ShowMessage(g_message);
      kFocus(g_edits[i], 1);
      return;
    }
  }
  if (now[0] == old[0] && now[1] == old[1] && now[2] == old[2]) {
    Close(dlg);
    return;
  }
  const int secondCount = At<int>(hc, 0x24);
  Assign(&At<GameString>(hc, 0x14), now[0]);
  Assign(&At<GameString>(hc, 0x18), now[1]);
  if (now[2] != old[2]) {
    SetSecondName(hc, now[2]);
  }
  const bool saved = kSave(hc);
  const std::wstring file = Text(At<GameString>(hc, 0x38));
  if (saved) {
    Log(L"homeCityRename: \"%ls\" / \"%ls\" / \"%ls\" -> \"%ls\" / \"%ls\" / \"%ls\", saved to %ls", old[0].c_str(),
        old[1].c_str(), old[2].c_str(), now[0].c_str(), now[1].c_str(), now[2].c_str(), file.c_str());
  } else {
    Assign(&At<GameString>(hc, 0x14), old[0]);
    Assign(&At<GameString>(hc, 0x18), old[1]);
    if (secondCount > 0) {
      SetSecondName(hc, old[2]);
    } else {
      At<int>(hc, 0x24) = secondCount;
    }
    Log(L"homeCityRename: the game could not save %ls; the names stay as they were", file.c_str());
  }
  Close(dlg);
  if (void* const screen = At<void*>(hc, 0x514)) {
    kUiRefresh(screen);
  }
}

void Randomize(int hero) {
  std::uint8_t* const hc = HomeCity();
  if (hc == nullptr) {
    return;
  }
  const int field = g_edits[1 + hero];
  const std::wstring other = g_hasSecond ? EditText(g_edits[2 - hero]) : std::wstring();
  const std::wstring name = RandomName(Names(PoolOf(hc)), EditText(field), other);
  if (!name.empty()) {
    SetEditText(field, name);
    ShowMessage(0);
  }
  kFocus(field, 1);  // so that Enter, Tab and Escape go on working
}

int FieldOf(int gadget) {
  for (int i = 0; i < 1 + kHeroes; ++i) {
    if (gadget == g_edits[i]) {
      return i;
    }
  }
  return -1;
}

}  // namespace

extern "C" {

void __stdcall UhcHcRenameEnable(void* dlg, int enabled) {
  if (At<int>(dlg, 0x170) != 0) {
    return;  // the campaign's home city screen
  }
  if (ui::HandleOf(dlg) != g_dlg) {
    Load(dlg);
  }
  if (g_root != 0) {
    EnableButton(g_button, (enabled & 0xFF) != 0);
    PlaceColumn();
  }
}

// The result for the caller, or -1 to run the stock handler.
int __stdcall UhcHcRenameMessage(void* dlg, int type, int gadget, int arg) {
  if (g_root == 0 || ui::HandleOf(dlg) != g_dlg) {
    return -1;
  }
  if (!g_open) {
    if (type != kClick || gadget != g_button) {
      return -1;
    }
    Open(dlg);
    return 1;
  }
  const int field = FieldOf(gadget);
  if (type == kClick) {
    if (gadget == g_ok) {
      Accept(dlg);
    } else if (gadget == g_cancel) {
      Close(dlg);
    } else if (gadget != 0 && gadget == g_random[0]) {
      Randomize(0);
    } else if (gadget != 0 && gadget == g_random[1]) {
      Randomize(1);
    }
    return 1;
  }
  if (type == kEnter && field >= 0) {
    Accept(dlg);
    return 1;
  }
  if (type == kEditKey && arg == VK_ESCAPE) {
    Close(dlg);
    return 1;
  }
  if (type == kEditKey && arg == kTabArg && field >= 0) {
    kFocus(g_edits[(field + 1) % (g_hasSecond ? 3 : 2)], 1);
    return 1;
  }
  if (type == kTyped && field >= 0 && arg >= L' ') {  // Enter, Tab and Backspace come this way too
    const bool forbidden = Forbidden(static_cast<wchar_t>(arg));
    ShowMessage(forbidden ? g_characters : 0);
    return forbidden ? 1 : -1;  // 1: the edit box does not add it
  }
  return -1;
}

int __stdcall UhcHcRenameKey(void* dlg, int type, const std::uint8_t* event) {
  if (!g_open || type != kKeyDown || event == nullptr || ui::HandleOf(dlg) != g_dlg) {
    return -1;
  }
  const int key = *reinterpret_cast<const int*>(event + 0x18);
  if (key == VK_ESCAPE) {
    Close(dlg);
    return 1;
  }
  return key == VK_TAB ? 0 : -1;  // stock's Tab goes through the options panel's buttons
}

void UhcHcRenameMessageHook();
void UhcHcRenameKeyHook();
void UhcHcRenameEnableHook();

}  // extern "C"

Outcome ApplyHomeCityRename(const Config& config) {
  const auto* args = config.First("homeCityRename");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  if (!args->empty()) {
    Log(L"homeCityRename: takes no arguments");
    return Outcome::kFailed;
  }
  if (!ui::VerifyUiGadgets("homeCityRename") || !ui::VerifyUiShow("homeCityRename")) {
    return Outcome::kFailed;
  }
  if (!VerifyAll("homeCityRename",
                 {&sites::kHcRenameMessage, &sites::kHcRenameKey, &sites::kHcRenameEnable, &sites::kHcRenameLoadLayout,
                  &sites::kHcRenameFocus, &sites::kHcRenameCurrentHc, &sites::kHcRenameSave,
                  &sites::kHcRenameUiRefresh, &sites::kHcRenameArrayAppend, &sites::kHcRenameDlgType,
                  &sites::kHcRenameHeroName, &sites::kHcRenameSecondHeroes, &sites::kHcRenameStartingUnit,
                  &sites::kHcRenameNamePool, &sites::kHcRenameNamePoolEntry, &sites::kPlayerIconStringCtor,
                  &sites::kPlayerIconStringDtor, &sites::kRandomCivStringAssign, &sites::kLobbyDecksGadgetEnable,
                  &sites::kLobbyDecksSetZ, &sites::kGadgetMove, &sites::kCivById, &sites::kProtoByName})) {
    return Outcome::kFailed;
  }
  if (!WriteJmp(sites::kHcRenameMessage.va, reinterpret_cast<const void*>(&UhcHcRenameMessageHook), 6) ||
      !WriteJmp(sites::kHcRenameKey.va, reinterpret_cast<const void*>(&UhcHcRenameKeyHook), 5) ||
      !WriteJmp(sites::kHcRenameEnable.va, reinterpret_cast<const void*>(&UhcHcRenameEnableHook), 6)) {
    return Outcome::kFailed;
  }
  g_explorerUnits = config.Has("explorerUnits");
  Log(L"homeCityRename: a Rename button on the single player home city screen changes the names of the home city and "
      L"its heroes");
  return Outcome::kApplied;
}

}  // namespace uhc
