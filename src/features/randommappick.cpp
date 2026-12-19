// randomMapPick [recent]: a map set (Normal Maps, Land Maps, ...) does not give a map again before <recent> others.
//
// At the start of a match FUN_00833AC4(stream, set, out name, mask) takes a map from the set: it counts the maps whose
// flags, [0xDCB4AC][i], have a bit of the mask (the map allows this number of players), draws 0..count-1 from stream 2
// of the generator 0xC66588 (0x833BA6, 0x4228DF) and walks the set to that map. In a single player game the stream
// still has the clock's milliseconds the game started with, moved by one draw per AI with a random personality, so the
// draw is even; but nothing remembers the maps already played, and a set of 72 repeats one within 10 games half of
// the time.
//
// The key replaces that one draw. It leaves out the last <recent> maps taken (by name, at most half of the maps that
// fit), counts a map the set lists twice once, and draws among the rest with the same stock function and stream. The
// names are kept in kRecentMapsFile, so the next start of the game knows them.
//
// In a multiplayer game every player makes this draw by itself, as the first one after all streams take the seed the
// host shares (game setting 13h), so the draw stays stock there. The host chooses the seed instead: when everyone is
// ready, 0xA2AEBF sends all the settings again and then the launch. Just before that, the key works out which map the
// seed gives and, when it is a recent one, sets another seed through the lobby's own setter. Only the host needs the key.
#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <string>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../hostfiles.h"
#include "../log.h"
#include "../patch.h"
#include "../startup.h"

namespace uhc {
namespace {

using DrawFn = int(__thiscall*)(void* rng, int stream, int low, int high);
using SessionFn = void*(__cdecl*)();
using IsMultiplayerFn = bool(__thiscall*)(void* session);
const auto kDraw = reinterpret_cast<DrawFn>(0x004228DF);
const auto kSession = reinterpret_cast<SessionFn>(0x00404E8B);

// The lobby's settings and the map sets, called as FUN_0070904B does before the draw.
using GetIntFn = bool(__thiscall*)(void* settings, int id, std::int32_t* value);
using SendFn = bool(__thiscall*)(void* session, int id, const void* value, int size);
using GetTextFn = bool(__thiscall*)(void* settings, int id, wchar_t* text, int size);
using StringInitFn = void(__thiscall*)(const wchar_t** string, const wchar_t* text);
using StringFreeFn = void(__thiscall*)(const wchar_t** string);
using FindSetFn = void*(__thiscall*)(void* game, const wchar_t* const* name);
using PickFn = bool(__thiscall*)(void* game, int stream, void* set, const wchar_t** name, std::uint32_t mask);
const auto kGetInt = reinterpret_cast<GetIntFn>(0x00402E6A);
const auto kSend = reinterpret_cast<SendFn>(0x00A2B475);
const auto kGetText = reinterpret_cast<GetTextFn>(0x0051850C);
const auto kStringInit = reinterpret_cast<StringInitFn>(0x00401A12);
const auto kStringFree = reinterpret_cast<StringFreeFn>(0x004010CA);
const auto kFindSet = reinterpret_cast<FindSetFn>(0x00831673);
const auto kPick = reinterpret_cast<PickFn>(0x00833AC4);

constexpr int kSettingMapFile = 0x0A;
constexpr int kSettingSeed = 0x13;
constexpr int kSettingMask = 0x29;
constexpr int kMapStream = 2;
constexpr int kSeeds = 0x8000;  // the lobby's own seed is 0..7FFFh

constexpr int kMaxRecent = 50;

// The set's list of names, as FUN_00833AC4 walks it.
struct MapNames {
  int unknown;
  const wchar_t* const* names;
  int count;
};

int g_recent = 5;
std::vector<std::wstring> g_taken;  // the maps taken, oldest first

std::wstring RecentPath() { return ExeFolder() + kRecentMapsFile; }

void LoadTaken() {
  std::FILE* file = nullptr;
  if (_wfopen_s(&file, RecentPath().c_str(), L"r, ccs=UTF-8") != 0 || file == nullptr) {
    return;
  }
  wchar_t line[260];
  while (std::fgetws(line, 260, file) != nullptr) {
    std::wstring name = line;
    while (!name.empty() && (name.back() == L'\n' || name.back() == L'\r')) {
      name.pop_back();
    }
    if (!name.empty()) {
      g_taken.push_back(name);
    }
  }
  std::fclose(file);
}

void SaveTaken() {
  std::FILE* file = nullptr;
  if (_wfopen_s(&file, RecentPath().c_str(), L"w, ccs=UTF-8") != 0 || file == nullptr) {
    Log(L"randomMapPick: cannot write %ls", RecentPath().c_str());
    return;
  }
  for (const std::wstring& name : g_taken) {
    std::fputws((name + L"\n").c_str(), file);
  }
  std::fclose(file);
}

bool SameName(const std::wstring& a, const std::wstring& b) { return _wcsicmp(a.c_str(), b.c_str()) == 0; }

bool IsMultiplayer() {
  void* const session = kSession();
  return (*reinterpret_cast<IsMultiplayerFn**>(session))[0x6C / 4](session);
}

struct Choice {
  std::wstring name;
  int place;  // its place among the maps that fit, which is what the stock draw answers
};

// The maps of `set` that fit the mask, each name once; `places` takes how many places the stock draw has.
std::vector<Choice> MapsThatFit(const MapNames* set, std::uint32_t mask, int* places) {
  const auto* const flags = *reinterpret_cast<const std::uint32_t* const*>(0x00DCB4AC);
  std::vector<Choice> maps;
  int place = 0;
  for (int i = 0; i < set->count; ++i) {
    if ((flags[i] & mask) == 0) {
      continue;
    }
    const std::wstring name = set->names[i] != nullptr ? set->names[i] : L"";
    if (std::none_of(maps.begin(), maps.end(), [&](const Choice& c) { return SameName(c.name, name); })) {
      maps.push_back({name, place});
    }
    ++place;
  }
  *places = place;
  return maps;
}

// Takes the recent maps out of `maps`, never more than half of them; answers how many.
int LeaveOutRecent(std::vector<Choice>* maps) {
  const int most = (std::min)(g_recent, static_cast<int>(maps->size()) / 2);
  int left = 0;
  for (auto it = g_taken.rbegin(); it != g_taken.rend() && left < most; ++it) {
    const auto found = std::find_if(maps->begin(), maps->end(), [&](const Choice& c) { return SameName(c.name, *it); });
    if (found != maps->end()) {
      maps->erase(found);
      ++left;
    }
  }
  return left;
}

void Remember(const std::wstring& taken) {
  g_taken.erase(std::remove_if(g_taken.begin(), g_taken.end(),
                               [&](const std::wstring& name) { return SameName(name, taken); }),
                g_taken.end());
  g_taken.push_back(taken);
  if (g_taken.size() > kMaxRecent) {
    g_taken.erase(g_taken.begin(), g_taken.end() - kMaxRecent);
  }
  SaveTaken();
}

// While set, the hook of the draw only lists the maps: nothing is drawn and no stream moves.
struct Peek {
  std::vector<Choice> maps;
  int places = 0;
};
Peek* g_peek = nullptr;

// The first draw of a stream that starts at `seed`, as 0x4228DF makes it for 0..places-1.
int PlaceOfSeed(std::int32_t seed, int places) {
  const std::uint32_t next = static_cast<std::uint32_t>(seed) * 0x343FDu + 0x269EC3u;
  return static_cast<int>((next >> 16) & 0x7FFFu) % places;
}

}  // namespace

extern "C" {

// In place of draw(stream, 0, high): the place, among the maps of `set` whose flags have a bit of `mask`.
int __stdcall UhcRandomMapPick(void* rng, int stream, const MapNames* set, std::uint32_t mask, int high) {
  int places = 0;
  std::vector<Choice> maps = MapsThatFit(set, mask, &places);
  if (g_peek != nullptr) {
    g_peek->maps = std::move(maps);
    g_peek->places = places;
    return 0;
  }
  if (maps.empty()) {
    return kDraw(rng, stream, 0, high);
  }
  const int total = static_cast<int>(maps.size());
  if (IsMultiplayer()) {
    const int place = kDraw(rng, stream, 0, high);
    const auto* const flags = *reinterpret_cast<const std::uint32_t* const*>(0x00DCB4AC);
    for (int i = 0, at = 0; i < set->count; ++i) {
      if ((flags[i] & mask) != 0 && at++ == place && set->names[i] != nullptr) {
        Log(L"randomMapPick: %ls, from %d maps that fit, the stock draw of a multiplayer game", set->names[i], total);
        Remember(set->names[i]);
        break;
      }
    }
    return place;
  }
  const int left = LeaveOutRecent(&maps);
  const Choice& choice = maps[kDraw(rng, stream, 0, static_cast<int>(maps.size()) - 1)];
  Log(L"randomMapPick: %ls, from %d maps that fit, %d recent ones left out", choice.name.c_str(), total, left);
  Remember(choice.name);
  return choice.place;
}

// On the host, when everyone is ready and before the settings and the launch go out: another seed when the shared one
// gives a recent map, or the second entry of a map the set lists twice.
void __stdcall UhcRandomMapHostLaunch(void* session) {
  void* const game = *reinterpret_cast<void**>(0x00C66234);
  void* const settings = *reinterpret_cast<void**>(static_cast<char*>(session) + 0x5C);
  if (game == nullptr || settings == nullptr) {
    return;
  }
  wchar_t file[0x104] = L"";
  std::int32_t seed = -1;
  if (!kGetText(settings, kSettingMapFile, file, 0x104) || !kGetInt(settings, kSettingSeed, &seed)) {
    return;
  }
  const wchar_t* name = nullptr;
  kStringInit(&name, file);
  void* const set = kFindSet(game, &name);
  kStringFree(&name);
  if (set == nullptr) {
    return;  // one map, not a set
  }
  auto mask = *reinterpret_cast<std::int32_t*>(static_cast<char*>(game) + 0xC48);
  kGetInt(settings, kSettingMask, &mask);
  Peek peek;
  const wchar_t* first = nullptr;
  g_peek = &peek;
  kPick(game, kMapStream, set, &first, static_cast<std::uint32_t>(mask));
  g_peek = nullptr;
  kStringFree(&first);
  if (peek.places < 2) {
    return;
  }
  const int total = static_cast<int>(peek.maps.size());
  const int left = LeaveOutRecent(&peek.maps);
  std::int32_t chosen = seed;
  for (int i = 0; i < kSeeds; ++i) {
    const int place = PlaceOfSeed(chosen, peek.places);
    const auto found =
        std::find_if(peek.maps.begin(), peek.maps.end(), [&](const Choice& c) { return c.place == place; });
    if (found != peek.maps.end()) {
      const bool sent = chosen == seed || kSend(session, kSettingSeed, &chosen, sizeof(chosen));
      Log(L"randomMapPick: host: seed %d%ls gives %ls, from %d maps that fit, %d recent ones left out%ls", chosen,
          chosen == seed ? L" (the lobby's own)" : L"", found->name.c_str(), total, left,
          sent ? L"" : L"; the lobby refused it");
      return;
    }
    chosen = (chosen + 0x2F3D) & (kSeeds - 1);  // an odd step goes through every seed once
  }
}

void UhcRandomMapPickHook();
void UhcRandomMapHostLaunchHook();

}  // extern "C"

Outcome ApplyRandomMapPick(const Config& config) {
  const auto* args = config.First("randomMapPick");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  if (!args->empty()) {
    char* end = nullptr;
    const long recent = std::strtol((*args)[0].c_str(), &end, 10);
    if (args->size() != 1 || *end != '\0' || recent < 0 || recent > kMaxRecent) {
      Log(L"randomMapPick: the number of recent maps to leave out must be 0 to %d", kMaxRecent);
      return Outcome::kFailed;
    }
    g_recent = static_cast<int>(recent);
  }
  if (!VerifyAll("randomMapPick", {&sites::kRandomMapPick, &sites::kRandomMapWalk, &sites::kRandomMapDraw,
                                   &sites::kRandomMapSession, &sites::kRandomMapIsMultiplayer, &sites::kRandomMapLaunch,
                                   &sites::kRandomMapStart, &sites::kRandomMapSeedAll, &sites::kRandomMapFindSet,
                                   &sites::kRandomMapGetInt, &sites::kRandomMapSend,
                                   &sites::kRandomMapGetText, &sites::kRandomMapStringInit,
                                   &sites::kRandomMapStringFree})) {
    return Outcome::kFailed;
  }
  LoadTaken();
  if (!WriteCall(0x00833BA6, reinterpret_cast<const void*>(&UhcRandomMapPickHook)) ||
      !WriteJmp(0x00A2AF58, reinterpret_cast<const void*>(&UhcRandomMapHostLaunchHook), 6)) {
    return Outcome::kFailed;
  }
  Log(L"randomMapPick: the last %d maps taken are left out, %d known", g_recent, static_cast<int>(g_taken.size()));
  return Outcome::kApplied;
}

}  // namespace uhc
