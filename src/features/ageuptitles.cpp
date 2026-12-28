// ageUpTitles [log] [<file.xml>]: the title of the age-up windows by the player's civ or culture.
//
// The data file (data\uhc\ageuptitles.xml by default, engine-ext\ageuptitles.xml in the dinput8 build) has a line per
// title:
//   <Title age="1" civs="British Dutch" string="430200"/>
//   <Title age="2 3" cultures="Iroquois" string="430201" second="430202"/>
//   <Title age="revolution" cultures="Mediterranean" text="Choose who leads the revolution"/>
//   - age: 1 to 4, the age the player goes to (1 the Colonial Age, as in civs.xml's Age1), or revolution (the
//     European window only: the other two show the age's list and title for it); several fit;
//   - civs: <name> of civs.xml; cultures: <culture> of civs.xml. A line that names the player's civ wins over one that
//     names its culture; between two of the same kind, the first in the file;
//   - string: an ID of the string table, so the title follows the language; text: the words themselves;
//   - second, secondText: the second line, which only the Asian and the native window have.
// One line is taken whole: what it does not give stays as in the game, and so does a player no line names.
//
// Where the titles are made (REA, docs/engine-symbols.md "Age-up window titles"): each window class has its own list
// builder at vtable +ECh, which runs each time the window opens: FUN_0081A2B8 (European, revolutions included),
// FUN_0081807A (Asian), FUN_0081ABFC (native). Each sets the title gadget [dlg+180h] from a string ID through 0x58EA52,
// and the last two a second line [dlg+184h]. The hooks take those five calls. A fourth builder, FUN_00818EE5, is the base
// class's, whose three heirs all replace it: no window runs it.
//
// The civ is that of the player the window is for, [dlg+13Ch], whoever looks at it. UI text only: nothing of the
// simulation changes.
#include <windows.h>

#include <cctype>
#include <cstdint>
#include <cwchar>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "../config.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../namelists.h"
#include "../patch.h"
#include "../xmllist.h"

extern "C" {
void UhcAgeUpTitleEuropeanHook();
void UhcAgeUpTitleAsianHook();
void UhcAgeUpTitleNativeHook();
void UhcAgeUpTitleSecondHook();
}

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game: +13Ch world, +140h database

using TextByIdFn = void*(__thiscall*)(void* out, std::int32_t id);           // makes out, returns it
using TextFromWideFn = void*(__thiscall*)(void* out, const wchar_t* text);   // makes out, returns it
using TextFreeFn = void(__thiscall*)(void* text);
using PlayerByIdFn = char*(__thiscall*)(const char* world, std::int32_t id);  // 0 out of range
using CivByIdFn = const char*(__thiscall*)(const char* database, std::int32_t civ);  // 0 out of range
using CultureByNameFn = std::int32_t(__thiscall*)(const char* database, const char* name);  // any case; -1 if none

const auto kTextById = reinterpret_cast<TextByIdFn>(0x0058EA52);
const auto kTextFromWide = reinterpret_cast<TextFromWideFn>(0x00401A12);
const auto kTextFree = reinterpret_cast<TextFreeFn>(0x004010CA);
const auto kPlayerById = reinterpret_cast<PlayerByIdFn>(0x0044CB21);
const auto kCivById = reinterpret_cast<CivByIdFn>(0x00405C2E);
const auto kCultureByName = reinterpret_cast<CultureByNameFn>(0x00602BAA);

constexpr int kRevolution = 0;  // bit 0 of a line's ages; bits 1 to 4 are the ages
constexpr int kLastAge = 4;
constexpr std::size_t kMaxText = 200;  // characters of a text="...": far more than a title has room for

// What a gadget gets: a string ID, or the words, or neither (the game's own).
struct Text {
  std::int32_t id = -1;
  std::wstring words;
  bool empty() const { return id < 0 && words.empty(); }
};

struct Line {
  int number = 0;  // its line in the file, for the log
  unsigned ages = 0;
  uhc::CivIdList civs;
  std::vector<std::string> cultures;
  Text title;
  Text second;
};

std::vector<Line> g_lines;
std::wstring g_file;
bool g_log = false;
std::set<std::string> g_warned;  // cultures and string IDs already reported

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

// ---- The data file ----

std::string Lower(std::string text) {
  for (char& c : text) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return text;
}

bool Space(char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; }

std::vector<std::string> Words(const std::string& text) {
  std::vector<std::string> words;
  std::string word;
  for (char c : text + " ") {
    if (!Space(c) && c != ',') {
      word += c;
    } else if (!word.empty()) {
      words.push_back(std::move(word));
      word.clear();
    }
  }
  return words;
}

std::wstring Widen(const std::string& text) {
  const int size = static_cast<int>(text.size());
  const int length = size == 0 ? 0 : MultiByteToWideChar(CP_UTF8, 0, text.data(), size, nullptr, 0);
  std::wstring out(static_cast<std::size_t>(length), L'\0');
  if (length > 0) {
    MultiByteToWideChar(CP_UTF8, 0, text.data(), size, out.data(), length);
  }
  return out;
}

// The file as UTF-8, from UTF-16 or UTF-8 with or without its mark.
std::string AsUtf8(const std::string& raw) {
  if (raw.size() >= 2 && raw[0] == '\xFF' && raw[1] == '\xFE') {
    std::wstring wide((raw.size() - 2) / 2, L'\0');
    memcpy(wide.data(), raw.data() + 2, wide.size() * 2);
    const int size = static_cast<int>(wide.size());
    const int length = size == 0 ? 0 : WideCharToMultiByte(CP_UTF8, 0, wide.data(), size, nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<std::size_t>(length), '\0');
    if (length > 0) {
      WideCharToMultiByte(CP_UTF8, 0, wide.data(), size, out.data(), length, nullptr, nullptr);
    }
    return out;
  }
  return raw.compare(0, 3, "\xEF\xBB\xBF") == 0 ? raw.substr(3) : raw;
}

// &amp; &lt; &gt; &quot; &apos; in an attribute's value; any other & stays.
std::string Unescape(const std::string& text) {
  static const std::pair<const char*, char> kEntities[] = {
      {"&amp;", '&'}, {"&lt;", '<'}, {"&gt;", '>'}, {"&quot;", '"'}, {"&apos;", '\''}};
  std::string out;
  for (std::size_t i = 0; i < text.size();) {
    bool found = false;
    for (const auto& [name, letter] : kEntities) {
      const std::size_t length = strlen(name);
      if (text.compare(i, length, name) == 0) {
        out += letter;
        i += length;
        found = true;
        break;
      }
    }
    if (!found) {
      out += text[i++];
    }
  }
  return out;
}

using Attributes = std::vector<std::pair<std::string, std::string>>;  // the name in lowercase, the value

// The attributes of a tag's text after its name. False when it is not name="value" all along.
bool ReadAttributes(const std::string& tag, std::size_t at, Attributes* out) {
  while (true) {
    while (at < tag.size() && (Space(tag[at]) || tag[at] == '/')) {
      ++at;
    }
    if (at >= tag.size()) {
      return true;
    }
    const std::size_t name = at;
    while (at < tag.size() && std::isalnum(static_cast<unsigned char>(tag[at]))) {
      ++at;
    }
    const std::size_t nameEnd = at;
    while (at < tag.size() && Space(tag[at])) {
      ++at;
    }
    if (nameEnd == name || at >= tag.size() || tag[at] != '=') {
      return false;
    }
    ++at;
    while (at < tag.size() && Space(tag[at])) {
      ++at;
    }
    if (at >= tag.size() || (tag[at] != '"' && tag[at] != '\'')) {
      return false;
    }
    const std::size_t close = tag.find(tag[at], at + 1);
    if (close == std::string::npos) {
      return false;
    }
    out->push_back({Lower(tag.substr(name, nameEnd - name)), Unescape(tag.substr(at + 1, close - at - 1))});
    at = close + 1;
  }
}

bool ReadAges(const std::string& value, unsigned* ages, std::string* wrong) {
  for (const std::string& word : Words(Lower(value))) {
    const std::string digits = word.rfind("age", 0) == 0 ? word.substr(3) : word;
    if (word == "revolution") {
      *ages |= 1u << kRevolution;
    } else if (digits.size() == 1 && digits[0] >= '1' && digits[0] <= '0' + kLastAge) {
      *ages |= 1u << (digits[0] - '0');
    } else {
      *wrong = "age \"" + word + "\" (1 to 4, or revolution)";
      return false;
    }
  }
  if (*ages == 0) {
    *wrong = "no age";
  }
  return *ages != 0;
}

bool ReadStringId(const std::string& value, std::int32_t* id) {
  const std::vector<std::string> words = Words(value);
  if (words.size() != 1 || words[0].size() > 9 ||
      words[0].find_first_not_of("0123456789") != std::string::npos) {
    return false;
  }
  *id = std::stoi(words[0]);
  return true;
}

// A <Title> into *line; false with the reason in *wrong.
bool ReadTitle(const Attributes& attributes, Line* line, std::string* wrong) {
  std::vector<std::string> civs;
  for (const auto& [name, value] : attributes) {
    if (name == "age" || name == "ages") {
      if (!ReadAges(value, &line->ages, wrong)) {
        return false;
      }
    } else if (name == "civ" || name == "civs") {
      civs = Words(value);
    } else if (name == "culture" || name == "cultures") {
      line->cultures = Words(value);
    } else if (name == "string" || name == "second") {
      if (!ReadStringId(value, name == "string" ? &line->title.id : &line->second.id)) {
        *wrong = name + " \"" + value + "\" is not a string ID; words go in " +
                 (name == "string" ? "text" : "secondText");
        return false;
      }
    } else if (name == "text" || name == "secondtext") {
      const std::wstring words = Widen(value);
      if (words.empty() || words.size() > kMaxText) {
        *wrong = name + " is empty or longer than 200 characters";
        return false;
      }
      (name == "text" ? line->title : line->second).words = words;
    } else {
      *wrong = "unknown attribute " + name;
      return false;
    }
  }
  if (line->ages == 0) {
    *wrong = "no age";
  } else if (civs.empty() && line->cultures.empty()) {
    *wrong = "no civs and no cultures";
  } else if (line->title.empty() && line->second.empty()) {
    *wrong = "no string and no text";
  } else if ((line->title.id >= 0 && !line->title.words.empty()) ||
             (line->second.id >= 0 && !line->second.words.empty())) {
    *wrong = "a string ID and a text for the same line of the title";
  } else {
    line->civs.Set("ageUpTitles", std::move(civs));
    return true;
  }
  return false;
}

// Reads every <Title> of the file. A bad one is logged with its line number and left out. The > that ends a tag is the
// first one outside quotes.
void ParseFile(const std::string& text) {
  int number = 1;
  std::size_t counted = 0;
  std::size_t at = 0;
  while ((at = text.find('<', at)) != std::string::npos) {
    for (; counted < at; ++counted) {
      number += text[counted] == '\n' ? 1 : 0;
    }
    if (text.compare(at, 4, "<!--") == 0) {
      const std::size_t end = text.find("-->", at + 4);
      if (end == std::string::npos) {
        uhc::Log(L"ageUpTitles: %ls line %d: a comment without its end; the rest of the file is ignored",
                 g_file.c_str(), number);
        return;
      }
      at = end + 3;
      continue;
    }
    char quote = 0;
    std::size_t end = at + 1;
    for (; end < text.size() && (quote != 0 || text[end] != '>'); ++end) {
      if (quote != 0) {
        quote = text[end] == quote ? 0 : quote;
      } else if (text[end] == '"' || text[end] == '\'') {
        quote = text[end];
      }
    }
    if (end >= text.size()) {
      uhc::Log(L"ageUpTitles: %ls line %d: a tag without its end; the rest of the file is ignored", g_file.c_str(),
               number);
      return;
    }
    const std::string tag = text.substr(at + 1, end - at - 1);
    at = end + 1;
    std::size_t nameEnd = 0;
    while (nameEnd < tag.size() && std::isalnum(static_cast<unsigned char>(tag[nameEnd]))) {
      ++nameEnd;
    }
    if (Lower(tag.substr(0, nameEnd)) != "title") {
      continue;
    }
    Line line;
    line.number = number;
    Attributes attributes;
    std::string wrong = "not written as name=\"value\"";
    if (ReadAttributes(tag, nameEnd, &attributes) && ReadTitle(attributes, &line, &wrong)) {
      g_lines.push_back(std::move(line));
    } else {
      uhc::Log(L"ageUpTitles: %ls line %d: %ls; ignored", g_file.c_str(), number, Widen(wrong).c_str());
    }
  }
}

// ---- The choice ----

bool HasCulture(const char* database, const Line& line, std::int32_t culture) {
  bool has = false;
  for (const std::string& name : line.cultures) {
    const std::int32_t id = kCultureByName(database, name.c_str());
    if (id < 0) {
      if (g_warned.insert(Lower(name)).second) {
        uhc::Log(L"ageUpTitles: %ls line %d: %hs is not a culture of the game's data; ignored", g_file.c_str(),
                 line.number, name.c_str());
      }
    } else if (id == culture) {
      has = true;
    }
  }
  return has;
}

// The line for this civ and age: the first that names the civ, else the first that names its culture.
const Line* Find(const char* database, std::int32_t civ, int age) {
  const char* data = kCivById(database, civ);
  if (data == nullptr) {
    return nullptr;
  }
  const std::int32_t culture = Field<std::int32_t>(data, 0x0C);
  const Line* byCulture = nullptr;
  for (Line& line : g_lines) {
    if ((line.ages & (1u << age)) == 0) {
      continue;
    }
    if (line.civs.IndexOf(civ) >= 0) {
      return &line;
    }
    if (byCulture == nullptr && HasCulture(database, line, culture)) {
      byCulture = &line;
    }
  }
  return byCulture;
}

// Makes `out` the text; false (with nothing made) for a string ID the string table does not have.
bool Make(void* out, const Text& text, const Line& line) {
  if (text.id < 0) {
    kTextFromWide(out, text.words.c_str());
    return true;
  }
  kTextById(out, text.id);
  const wchar_t* words = *static_cast<const wchar_t* const*>(out);
  if (words != nullptr && *words != L'\0') {
    return true;
  }
  kTextFree(out);
  if (g_warned.insert(std::to_string(text.id)).second) {
    uhc::Log(L"ageUpTitles: %ls line %d: the string table has no string %d, or it is empty; the game's title stays",
             g_file.c_str(), line.number, text.id);
  }
  return false;
}

}  // namespace

// From the hooks, instead of 0x58EA52(textOut, stringId). `which`: 0 the European window's title, 1 the first line and
// 2 the second line of the Asian and the native window.
extern "C" void* __stdcall UhcAgeUpTitle(void* textOut, std::int32_t stringId, const char* dialog, std::int32_t which) {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  const char* world = game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
  const char* database = game == nullptr ? nullptr : Field<const char*>(game, 0x140);
  const std::int32_t playerId = Field<std::int32_t>(dialog, 0x13C);
  const char* player = world == nullptr ? nullptr : kPlayerById(world, playerId);
  if (player == nullptr || database == nullptr) {
    return kTextById(textOut, stringId);
  }
  // The age as the builders take it: the player's plus one. Only the European one looks at the revolution flag.
  const bool revolution = which == 0 && Field<std::uint8_t>(dialog, 0x144) != 0;
  const int age = revolution ? kRevolution : Field<std::int32_t>(player, 0x50) + 1;
  const std::int32_t civ = uhc::FirstCivOfPlayer(player);
  const Line* line = revolution || (age >= 1 && age <= kLastAge) ? Find(database, civ, age) : nullptr;
  bool made = false;
  if (line != nullptr) {
    const Text& text = which == 2 ? line->second : line->title;
    made = !text.empty() && Make(textOut, text, *line);
  }
  if (!made) {
    kTextById(textOut, stringId);
  }
  if (g_log) {
    const char* data = kCivById(database, civ);
    const wchar_t* words = *static_cast<const wchar_t* const*>(textOut);
    uhc::Log(L"ageUpTitles: player %d, civ %d, culture %d, %ls, %ls: \"%.200ls\" (%ls)", playerId, civ,
             data == nullptr ? -1 : Field<std::int32_t>(data, 0x0C),
             revolution ? L"revolution" : (L"age " + std::to_wstring(age)).c_str(),
             which == 2 ? L"second line" : L"title", words == nullptr ? L"" : words,
             made ? (L"line " + std::to_wstring(line->number)).c_str() : L"the game's");
  }
  return textOut;
}

namespace uhc {

Outcome ApplyAgeUpTitles(const Config& config) {
  const Config::Args* args = config.First("ageUpTitles");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  std::string file;
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else if (file.empty()) {
      file = arg;
    } else {
      Log(L"ageUpTitles: unexpected argument %hs (expected: [log] [<file.xml>]); not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  std::string raw;
  if (!ReadDataListFile(file, L"ageuptitles.xml", &g_file, &raw)) {
    Log(L"ageUpTitles: cannot read %ls; not applied", g_file.c_str());
    return Outcome::kFailed;
  }
  ParseFile(AsUtf8(raw));
  if (g_lines.empty()) {
    Log(L"ageUpTitles: %ls has no usable <Title>; not applied", g_file.c_str());
    return Outcome::kFailed;
  }
  if (!VerifyAll("ageUpTitles",
                 {&sites::kAgeUpTitleEuropean, &sites::kAgeUpTitleAsian, &sites::kAgeUpTitleAsianSecond,
                  &sites::kAgeUpTitleNative, &sites::kAgeUpTitleNativeSecond, &sites::kBStringFromId,
                  &sites::kBStringFromWide, &sites::kBStringFree, &sites::kPlayerById, &sites::kCivById,
                  &sites::kCultureByName, &sites::kCivCultureStore})) {
    return Outcome::kFailed;
  }
  // Each site starts with the call itself.
  if (!WriteCall(sites::kAgeUpTitleEuropean.va, reinterpret_cast<const void*>(&UhcAgeUpTitleEuropeanHook)) ||
      !WriteCall(sites::kAgeUpTitleAsian.va, reinterpret_cast<const void*>(&UhcAgeUpTitleAsianHook)) ||
      !WriteCall(sites::kAgeUpTitleAsianSecond.va, reinterpret_cast<const void*>(&UhcAgeUpTitleSecondHook)) ||
      !WriteCall(sites::kAgeUpTitleNative.va, reinterpret_cast<const void*>(&UhcAgeUpTitleNativeHook)) ||
      !WriteCall(sites::kAgeUpTitleNativeSecond.va, reinterpret_cast<const void*>(&UhcAgeUpTitleSecondHook))) {
    return Outcome::kFailed;
  }
  Log(L"ageUpTitles: %u title(s) from %ls%ls", static_cast<unsigned>(g_lines.size()), g_file.c_str(),
      g_log ? L", every title logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
