// showButtonHotkeys: the hotkey of each train, build and unit mode button, in its top-left corner.
//
// The key is the one the button's tooltip shows: the game caches one key text per proto (FUN_007EF89E, filled by
// FUN_008F8F5E from the applied keymap, so the mod's DefaultKeyMapY.xml and the player's remaps, and reset when the
// keymap is applied again) and the train and build rollovers read it with 0x7F0224. The tooltip lookup searches a
// fixed list of contexts; the context "game" joins that list here (hotkeys.cpp, AddTooltipKeyContext), so
// a Settler key bound only there is found too, in the tooltip as on the button.
//
// Case: the lookup 0xAB481D finds a proto's tis("X") in a keymap command with the substring test 0x58F8EE, which
// compares UTF-16 units exactly, while the command itself finds its proto without case (0x5A2346). So a keymap that
// spells tis("HouseBrazil") for the proto Housebrazil had a working key that no tooltip named. The lookup's one call of
// that test (0xAB490B) calls UhcHotkeyCaseBlindFind instead; the test's other callers keep the exact compare.
//
// Which buttons and the drawing: the shared button corner texts (buttoncorners.h): a train button's click is
// trainInSelectedByID(<proto>, 1), a build button's uiBuildMode(<proto>); that proto's key is the text. A unit mode's
// (limber, bombard) is squadMode(<mode>, ...), and its key comes from the cache its tooltip reads (0x7F0277, filled by
// 0x93F80E from the keymap's setSquadMode("<name>")); the mode in use keeps its key. Anything else has none. UI only.
#include <windows.h>

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <string>
#include <unordered_map>

#include "../buttoncorners.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game: +140h database

using KeyTextFn = void**(__fastcall*)(char* database, void* unusedEdx, std::int32_t protoId);
const auto kKeyText = reinterpret_cast<KeyTextFn>(0x007F0224);
const auto kModeKeyText = reinterpret_cast<KeyTextFn>(0x007F0277);  // the same, by unit mode ID

template <typename T>
T Field(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

// A BString: its first field is the UTF-16 text.
const wchar_t* Text(const void* string) {
  return string == nullptr ? nullptr : *static_cast<const wchar_t* const*>(string);
}

wchar_t Fold(wchar_t c) {
  return static_cast<wchar_t>(std::towlower(c));
}

}  // namespace

// Called instead of the substring test 0x58F8EE at 0xAB490B: the position of needle in haystack at or after start (a
// negative start is 0), without case; -1 if none or if either is empty, as the stock test. Same frame as the stock
// thiscall (ret 8).
extern "C" std::int32_t __fastcall UhcHotkeyCaseBlindFind(const void* haystack, void*, const void* needle,
                                                          std::int32_t start) {
  static bool traced = false;
  if (!traced) {
    traced = true;
    uhc::Log(L"hook reached: showButtonHotkeys case-blind key lookup (0xAB490B)");
  }
  const wchar_t* text = Text(haystack);
  const wchar_t* sought = Text(needle);
  if (text == nullptr || *text == L'\0' || sought == nullptr || *sought == L'\0') {
    return -1;
  }
  const std::size_t length = std::wcslen(text);
  const std::size_t soughtLength = std::wcslen(sought);
  const std::size_t from = start < 0 ? 0 : static_cast<std::size_t>(start);
  if (from > length || soughtLength > length - from) {
    return -1;
  }
  for (std::size_t at = from; at + soughtLength <= length; ++at) {
    std::size_t i = 0;
    while (i < soughtLength && Fold(text[at + i]) == Fold(sought[i])) {
      ++i;
    }
    if (i == soughtLength) {
      return static_cast<std::int32_t>(at);
    }
  }
  return -1;
}

namespace {

bool g_log = false;
bool g_loggedKey = false;
std::unordered_map<std::string, std::wstring> g_logged;  // with `log`: the last key logged per click command

// "shift-control-a" -> "S-C-A"; "q" -> "Q"; "f1" -> "F1"; "-" -> "-".
std::wstring Format(const wchar_t* event) {
  std::wstring text = event;
  std::wstring prefix;
  for (;;) {
    std::size_t dash = text.find(L'-');
    if (dash == std::wstring::npos || dash == 0 || dash + 1 >= text.size()) {
      break;
    }
    const std::wstring head = text.substr(0, dash);
    if (_wcsicmp(head.c_str(), L"shift") == 0) {
      prefix += L"S-";
    } else if (_wcsicmp(head.c_str(), L"control") == 0 || _wcsicmp(head.c_str(), L"ctrl") == 0) {
      prefix += L"C-";
    } else if (_wcsicmp(head.c_str(), L"alt") == 0) {
      prefix += L"A-";
    } else {
      break;
    }
    text = text.substr(dash + 1);
  }
  if (text.size() > 3) {
    text.resize(3);  // a named key (space, numpad1): its first three letters
  }
  for (wchar_t& c : text) {
    c = static_cast<wchar_t>(std::towupper(c));
  }
  return prefix + text;
}

// The ID that a click command of this kind names, or -1.
std::int32_t IdOf(const char* click, const char* command) {
  const std::size_t length = std::strlen(command);
  if (std::strncmp(click, command, length) != 0) {
    return -1;
  }
  char* end = nullptr;
  const long value = std::strtol(click + length, &end, 10);
  return end != click + length ? static_cast<std::int32_t>(value) : -1;
}

struct Command {
  const char* text;
  KeyTextFn key;
};
const Command kCommands[] = {
    {"trainInSelectedByID(", kKeyText},
    {"uiBuildMode(", kKeyText},
    {"squadMode(", kModeKeyText},
};

std::wstring KeyOf(KeyTextFn key, std::int32_t id) {
  char* game = *reinterpret_cast<char**>(kGameGlobal);
  char* database = game == nullptr ? nullptr : Field<char*>(game, 0x140);
  if (database == nullptr) {
    return {};
  }
  void** text = key(database, nullptr, id);
  const wchar_t* event = text == nullptr ? nullptr : static_cast<const wchar_t*>(*text);
  return event == nullptr || *event == L'\0' ? std::wstring() : Format(event);
}

// The button's text: the key of its train or build proto, or of its unit mode.
bool KeyText(const char* click, unsigned, bool refresh, std::wstring* text, float*) {
  std::int32_t id = -1;
  for (const Command& command : kCommands) {
    id = IdOf(click, command.text);
    if (id >= 0) {
      *text = KeyOf(command.key, id);
      break;
    }
  }
  if (id < 0) {
    return false;
  }
  if (refresh && g_log) {
    const auto last = g_logged.find(click);
    if (last == g_logged.end() || last->second != *text) {
      uhc::Log(L"showButtonHotkeys: %hs: %ls", click, text->empty() ? L"no key" : text->c_str());
      g_logged[click] = *text;
    }
  }
  if (!text->empty() && !g_loggedKey) {
    g_loggedKey = true;
    uhc::Log(L"showButtonHotkeys: first key: %hs -> %ls", click, text->c_str());
  }
  return !text->empty();
}

}  // namespace

namespace uhc {

Outcome ApplyShowButtonHotkeys(const Config& config) {
  const Config::Args* args = config.First("showButtonHotkeys");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else if (arg != "1") {
      Log(L"showButtonHotkeys: unexpected argument %hs (expected: [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll("showButtonHotkeys", {&sites::kHotkeyKeyText, &sites::kHotkeyModeKeyText, &sites::kHotkeyTipFindCall})) {
    return Outcome::kFailed;
  }
  if (!AddTooltipKeyContext("showButtonHotkeys", L"game")) {
    return Outcome::kFailed;
  }
  if (!AddButtonCornerText("showButtonHotkeys", &KeyText, false)) {
    return Outcome::kFailed;
  }
  if (!WriteCall(sites::kHotkeyTipFindCall.va, reinterpret_cast<const void*>(&UhcHotkeyCaseBlindFind))) {
    return Outcome::kFailed;
  }
  Log(L"showButtonHotkeys: train, build and unit mode buttons show their hotkey in the top-left corner%ls",
      g_log ? L", every key logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
