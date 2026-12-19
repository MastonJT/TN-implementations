// timedTechs [notext] [log]: a tech whose effect ends by itself, and the tech is for research again.
//
//   <EffectDuration>60</EffectDuration>         game seconds the effect lasts, counted from the end of the research
//   <BuildingPopulation>10</BuildingPopulation> population room only the building that researched it gives meanwhile
//
// Both are children of the <Tech>. Stock has no time limit for a tech, and its PopulationCapAddition effect changes
// every unit of a proto.
//
// The building's room. A research ends in the Research action's state 0Ah, whose call 0x9E637B activates the tech with
// the unit: the one place that still knows the building. The key wraps that call. The room goes through the stock
// function 0x506A5F(player, delta), which every building uses when it starts and stops counting. A marker on the unit
// (savedmarkers.h, stat 73h) keeps the tech, the end in game time and the room, one marker per tech, so it goes
// through a saved game. The player's raw room [player+74h] is saved too, so a load adds nothing. After each world
// update the key takes the room back when the time is over, when the building is gone, or when it lost its marker (a
// transform in place); a converted building takes its room to the new owner. While a building has the marker of a
// tech, the can-research test refuses that tech there (canresearch.h), and only there; a research already queued there
// starts the time again when it ends, without a second room.
//
// The tech's other effects. For a tech that can be researched once, the player's status entry keeps the time of the
// activation ([entry+1Ch], saved by stock). When the duration is over the key undoes it with stock's own functions:
// removeEffects 0x94DCB2, set unobtainable 0x94CDB3 and set obtainable 0x94C33A, which put the tech back in its
// building. It works however the tech became active (a research, a TechStatus effect, a trigger). A tech with
// YPInfiniteTech stays available to the other buildings, and its effects pile up at each research, so only its
// building's room ends.
// Everything runs on game time and in the order of the unit and player IDs: the same on every machine. This is a rule
// of the match: every player needs the key and the same data.
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cwchar>
#include <map>
#include <string>
#include <utility>

#include "../canresearch.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../savedmarkers.h"
#include "../techrollover.h"
#include "../techtags.h"
#include "../unitpanel.h"
#include "../unittypes.h"
#include "../worldtick.h"

extern "C" std::int32_t g_uhcPopScale;  // features/limits.cpp: decimalPopulation's K, 1 without it

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // +13Ch world, +140h database
constexpr std::uint32_t kActivateCall = 0x009E637B;
constexpr std::uint32_t kPopKey = 0x00C6F894;      // what the population fields of a player are encoded with
constexpr std::int32_t kStat = 0x73;               // savedmarkers.h: no other key uses it
constexpr std::uint32_t kWord = 0x54540001;        // word 0: 'TT' << 16 | 1; then the tech, the end (ms), the room
constexpr int kPlayers = 16;
constexpr int kMaxLogLines = 400;

constexpr std::uint32_t kActive = 1;
constexpr std::uint32_t kHomeCity = 18;
constexpr std::uint32_t kTeam = 19;
constexpr std::uint32_t kInfinite = 29;
constexpr std::uint32_t kForceUnapply = 41;  // set unobtainable 0x94CDB3 removes the effects itself

using ActivateFn = bool(__thiscall*)(char* entry, char* player, char* unit, std::int32_t, std::uint8_t* ok,
                                     std::int32_t flags);
using AddRoomFn = void(__thiscall*)(char* player, std::int32_t delta);
using RoomFn = std::int32_t(__thiscall*)(const char* player);
using EntryFn = char*(__thiscall*)(const char* techs, std::int32_t player, std::int32_t tech);
using PlayerByIdFn = char*(__thiscall*)(const char* world, std::int32_t id);
using RemoveEffectsFn = bool(__thiscall*)(char* definition, char* player, char* unit, std::int32_t team);
using SetStatusFn = bool(__thiscall*)(char* entry, char* player, char* unit);
using TechByNameFn = std::int32_t(__thiscall*)(const char* database, const char* name);
using IsAliveFn = bool(__thiscall*)(const char* unit);
const auto kActivate = reinterpret_cast<ActivateFn>(0x0094CF27);
const auto kAddRoom = reinterpret_cast<AddRoomFn>(0x00506A5F);
const auto kRoom = reinterpret_cast<RoomFn>(0x004581A1);
const auto kEntry = reinterpret_cast<EntryFn>(0x0094ADAA);
const auto kPlayerById = reinterpret_cast<PlayerByIdFn>(0x0044CB21);
const auto kRemoveEffects = reinterpret_cast<RemoveEffectsFn>(0x0094DCB2);
const auto kSetUnobtainable = reinterpret_cast<SetStatusFn>(0x0094CDB3);
const auto kSetObtainable = reinterpret_cast<SetStatusFn>(0x0094C33A);
const auto kTechByName = reinterpret_cast<TechByNameFn>(0x00600BE1);

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

struct Timed {
  std::wstring name;
  float seconds = 0.0f;
  float room = 0.0f;
};
std::map<std::wstring, Timed> g_read;   // by lowercase tech name; the data load fills it
std::map<std::int32_t, Timed> g_techs;  // the same by tech ID, from the first use after a load
bool g_resolved = false;

struct Room {
  std::int32_t player;  // who has the room now
  std::int32_t room;    // in the unit of [player+74h]
};
std::map<std::pair<std::int32_t, std::int32_t>, Room> g_rooms;  // (unit ID, tech ID): the markers in the world

const char* g_world = nullptr;
std::uint32_t g_lastTime = 0;
std::uint32_t g_lastStep = 0;

bool g_text = true;
bool g_log = false;
int g_logLines = 0;

bool LogOk() { return g_log && g_logLines < kMaxLogLines && ++g_logLines != 0; }

const char* Game() { return *reinterpret_cast<const char* const*>(kGameGlobal); }

char* MainWorld() { return Game() == nullptr ? nullptr : Field<char*>(Game(), 0x13C); }

std::uint32_t Now(const char* world) { return Field<std::uint32_t>(world, 0x108); }

char* UnitById(const char* world, std::int32_t id) {
  if (id < 0 || (id & 0x3FFFF) >= Field<std::int32_t>(world, 0x10)) {
    return nullptr;
  }
  char* unit = Field<char* const*>(world, 0x0C)[id & 0x3FFFF];
  return unit != nullptr && Field<std::int32_t>(unit, 0x10) == id ? unit : nullptr;
}

bool IsAlive(const char* unit) { return (*reinterpret_cast<IsAliveFn const* const*>(unit))[0xA4 / 4](unit); }

bool HasBit(const char* entry, std::uint32_t bit) {
  return bit < Field<std::uint32_t>(entry, 8) &&
         (Field<const std::uint8_t*>(entry, 4)[bit / 8] >> (bit % 8) & 1) != 0;
}

std::int32_t TechIdOf(const char* entry) {
  const char* definition = entry == nullptr ? nullptr : Field<const char*>(entry, 0);
  return definition == nullptr ? -1 : Field<std::int32_t>(definition, 0);
}

std::uint32_t DurationMs(const Timed& tech) {
  return static_cast<std::uint32_t>(std::lround(static_cast<double>(tech.seconds) * 1000.0));
}

std::int32_t RoomOf(const Timed& tech) {
  return static_cast<std::int32_t>(std::lround(static_cast<double>(tech.room) * g_uhcPopScale));
}

// The player's room before the cap of the match, as 0x506A5F keeps it. For the log.
std::int32_t RawRoom(const char* player) {
  const std::uint32_t key = *reinterpret_cast<const std::uint32_t*>(kPopKey);
  return static_cast<std::int32_t>(Field<std::uint32_t>(player, 0x74) ^ _rotl(key, 2 * Field<std::int32_t>(player, 0)));
}

// --- Data -----------------------------------------------------------------------------------------------------

Timed& ReadSlot(const wchar_t* techName) {
  std::wstring key = techName;
  for (wchar_t& c : key) {
    c = static_cast<wchar_t>(towlower(c));
  }
  Timed& tech = g_read[key];
  tech.name = techName;
  return tech;
}

void ReadNumber(const wchar_t* tag, const wchar_t* techName, const wchar_t* text, float low, float high,
                float Timed::*field) {
  wchar_t* end = nullptr;
  const double value = text == nullptr ? 0.0 : std::wcstod(text, &end);
  if (text == nullptr || end == text || !(value >= low) || !(value <= high)) {
    uhc::Log(L"timedTechs: tech %ls: <%ls> needs a number from %g to %g, not \"%ls\"; ignored", techName, tag,
             static_cast<double>(low), static_cast<double>(high), text == nullptr ? L"" : text);
    return;
  }
  ReadSlot(techName).*field = static_cast<float>(value);
}

void ReadDuration(const char*, const wchar_t* techName, const wchar_t* text) {
  ReadNumber(L"EffectDuration", techName, text, 1.0f, 36000.0f, &Timed::seconds);
}

void ReadRoom(const char*, const wchar_t* techName, const wchar_t* text) {
  ReadNumber(L"BuildingPopulation", techName, text, -1000.0f, 1000.0f, &Timed::room);
}

// A saved game loaded from a match reads the protos again but not the techtree, so the tags stay; only the IDs are
// looked up again.
void ForgetOnDataLoad(char*) {
  g_techs.clear();
  g_rooms.clear();
  g_resolved = false;
  g_world = nullptr;
}

void Resolve() {
  const char* database = Game() == nullptr ? nullptr : Field<const char*>(Game(), 0x140);
  if (g_resolved || database == nullptr) {
    return;
  }
  g_resolved = true;
  for (const auto& [key, tech] : g_read) {
    if (tech.seconds <= 0.0f) {
      uhc::Log(L"timedTechs: tech %ls has <BuildingPopulation> but no <EffectDuration>; ignored", tech.name.c_str());
      continue;
    }
    std::string name;
    for (const wchar_t c : tech.name) {
      name.push_back(c < 0x80 ? static_cast<char>(c) : '?');
    }
    const std::int32_t id = kTechByName(database, name.c_str());
    if (id < 0) {
      uhc::Log(L"timedTechs: tech %ls not found by its name; ignored", tech.name.c_str());
      continue;
    }
    g_techs[id] = tech;
    uhc::Log(L"timedTechs: tech %d (%ls) lasts %g s, building population %g", id, tech.name.c_str(),
             static_cast<double>(tech.seconds), static_cast<double>(tech.room));
  }
}

const Timed* TimedTech(std::int32_t id) {
  Resolve();
  const auto found = g_techs.find(id);
  return found == g_techs.end() ? nullptr : &found->second;
}

// --- The room of a building -----------------------------------------------------------------------------------

char* Marker(const char* unit, std::int32_t tech) {
  char* found = nullptr;
  uhc::markers::ForEach(unit, kStat, [&](char* marker) {
    if (uhc::markers::Word(marker, 0) != kWord || static_cast<std::int32_t>(uhc::markers::Word(marker, 1)) != tech) {
      return true;
    }
    found = marker;
    return false;
  });
  return found;
}

void AddRoom(const char* world, std::int32_t playerId, std::int32_t room, std::int32_t unit, std::int32_t tech,
             const wchar_t* why) {
  char* player = kPlayerById(world, playerId);
  if (player == nullptr || room == 0) {
    return;
  }
  kAddRoom(player, room);
  if (LogOk()) {
    uhc::Log(L"timedTechs: player %d, unit %d, tech %d: room %+d (%ls); now %d, %d with the limits (game time %u ms)",
             playerId, unit, tech, room, why, RawRoom(player), kRoom(player), Now(world));
  }
}

// A game that just started or loaded: the markers of its units. Their room is in the saved [player+74h] already.
void Rebuild(const char* world) {
  g_rooms.clear();
  const std::int32_t count = Field<std::int32_t>(world, 0x10);
  char* const* table = Field<char* const*>(world, 0x0C);
  for (std::int32_t i = 0; table != nullptr && i < count; ++i) {
    const char* unit = table[i];
    const char* owner = unit == nullptr ? nullptr : Field<const char*>(unit, 0x44);
    if (owner == nullptr) {
      continue;
    }
    const std::int32_t id = Field<std::int32_t>(unit, 0x10);
    const std::int32_t playerId = Field<std::int32_t>(owner, 0);
    uhc::markers::ForEach(unit, kStat, [&](char* marker) {
      if (uhc::markers::Word(marker, 0) == kWord) {
        g_rooms[{id, static_cast<std::int32_t>(uhc::markers::Word(marker, 1))}] =
            Room{playerId, static_cast<std::int32_t>(uhc::markers::Word(marker, 3))};
      }
      return true;
    });
  }
  for (const auto& [key, room] : g_rooms) {
    const char* player = kPlayerById(world, room.player);
    uhc::Log(L"timedTechs: the game has unit %d of player %d with room %+d from tech %d; the player's room is %d",
             key.first, room.player, room.room, key.second, player == nullptr ? 0 : RawRoom(player));
  }
}

void Sync(const char* world) {
  const std::uint32_t now = Now(world);
  const std::uint32_t step = Field<std::uint32_t>(world, 0xF8);
  if (world != g_world || now < g_lastTime || step - g_lastStep > 1) {
    g_world = world;
    Rebuild(world);
  }
  g_lastTime = now;
  g_lastStep = step;
}

void EndRooms(const char* world) {
  const std::uint32_t now = Now(world);
  for (auto it = g_rooms.begin(); it != g_rooms.end();) {
    const auto [unitId, tech] = it->first;
    Room& room = it->second;
    char* unit = UnitById(world, unitId);
    const char* owner = unit == nullptr ? nullptr : Field<const char*>(unit, 0x44);
    char* marker = owner == nullptr || !IsAlive(unit) ? nullptr : Marker(unit, tech);
    const bool over = marker != nullptr && now >= uhc::markers::Word(marker, 2);
    if (marker == nullptr || over) {
      AddRoom(world, room.player, -room.room, unitId, tech, over ? L"time over" : L"the building is gone");
      if (marker != nullptr) {
        uhc::markers::Free(marker);
      }
      it = g_rooms.erase(it);
      continue;
    }
    const std::int32_t playerId = Field<std::int32_t>(owner, 0);
    if (playerId != room.player) {
      AddRoom(world, room.player, -room.room, unitId, tech, L"new owner");
      AddRoom(world, playerId, room.room, unitId, tech, L"new owner");
      room.player = playerId;
    }
    ++it;
  }
}

void StartRoom(const char* world, char* unit, std::int32_t tech, const Timed& timed) {
  const std::int32_t unitId = Field<std::int32_t>(unit, 0x10);
  const std::uint32_t end = Now(world) + DurationMs(timed);
  if (char* marker = Marker(unit, tech)) {
    uhc::markers::Word(marker, 2) = end;
    if (LogOk()) {
      uhc::Log(L"timedTechs: unit %d researched tech %d again: its time starts again, to %u ms", unitId, tech, end);
    }
    return;
  }
  char* marker = uhc::markers::Take(unit, kStat);
  const char* owner = Field<const char*>(unit, 0x44);
  if (marker == nullptr || owner == nullptr) {
    uhc::Log(L"timedTechs: unit %d cannot keep the room of tech %d; not given", unitId, tech);
    return;
  }
  const std::int32_t room = RoomOf(timed);
  uhc::markers::Word(marker, 0) = kWord;
  uhc::markers::Word(marker, 1) = static_cast<std::uint32_t>(tech);
  uhc::markers::Word(marker, 2) = end;
  uhc::markers::Word(marker, 3) = static_cast<std::uint32_t>(room);
  const std::int32_t playerId = Field<std::int32_t>(owner, 0);
  g_rooms[{unitId, tech}] = Room{playerId, room};
  AddRoom(world, playerId, room, unitId, tech, L"researched");
}

// --- A tech researched once ----------------------------------------------------------------------------------

// The time left of a tech that ends for the whole player, 0 when it does not or is not active.
std::uint32_t PlayerTimeLeft(const char* world, const char* entry, const Timed& timed) {
  if (!HasBit(entry, kActive) || HasBit(entry, kInfinite) || HasBit(entry, kHomeCity)) {
    return 0;
  }
  const std::uint32_t end = Field<std::uint32_t>(entry, 0x1C) + DurationMs(timed);
  return end > Now(world) ? end - Now(world) : 0;
}

void EndPlayerTechs(const char* world) {
  const char* techs = Field<const char*>(world, 0x7C);
  if (techs == nullptr) {
    return;
  }
  for (const auto& [id, timed] : g_techs) {
    for (std::int32_t playerId = 1; playerId < kPlayers; ++playerId) {
      char* player = kPlayerById(world, playerId);
      char* entry = player == nullptr ? nullptr : kEntry(techs, playerId, id);
      if (entry == nullptr || !HasBit(entry, kActive) || HasBit(entry, kInfinite) || HasBit(entry, kHomeCity) ||
          PlayerTimeLeft(world, entry, timed) != 0) {
        continue;
      }
      if (!HasBit(entry, kForceUnapply)) {
        kRemoveEffects(Field<char*>(entry, 0), player, nullptr, HasBit(entry, kTeam) ? 1 : 0);
      }
      kSetUnobtainable(entry, player, nullptr);
      kSetObtainable(entry, player, nullptr);
      if (LogOk()) {
        uhc::Log(L"timedTechs: player %d: tech %d (%ls) is over, its effects removed (game time %u ms)", playerId, id,
                 timed.name.c_str(), Now(world));
      }
    }
  }
}

void Tick(char* world, std::int32_t) {
  if (world != MainWorld()) {
    return;
  }
  Resolve();
  if (g_techs.empty()) {
    return;
  }
  Sync(world);
  EndRooms(world);
  EndPlayerTechs(world);
}

// The call 0x9E637B, where a Research action ends: the stock activation, then the building's room.
bool __fastcall ActivateInBuilding(char* entry, void*, char* player, char* unit, std::int32_t a3, std::uint8_t* ok,
                                   std::int32_t flags) {
  static bool reached = false;
  if (!reached) {
    reached = true;
    uhc::Log(L"hook reached: timedTechs research end (0x9E637B)");
  }
  const std::int32_t tech = TechIdOf(entry);
  const bool result = kActivate(entry, player, unit, a3, ok, flags);
  const char* world = MainWorld();
  const Timed* timed = world == nullptr || unit == nullptr ? nullptr : TimedTech(tech);
  if (timed != nullptr && timed->room != 0.0f) {
    Sync(world);  // a research that ends before the first tick of a loaded game
    StartRoom(world, unit, tech, *timed);
  }
  return result;
}

bool RefuseWhileActive(const char* status, const char* unit) {
  if (g_rooms.empty() || unit == nullptr) {
    return false;
  }
  return g_rooms.count({Field<std::int32_t>(unit, 0x10), TechIdOf(status)}) != 0;
}

// --- What the player sees ------------------------------------------------------------------------------------

std::uint32_t Seconds(std::uint32_t ms) { return (ms + 999) / 1000; }

void TimeLine(const char* entry, const char*, const char* unit, void* rollover, char*) {
  const char* world = MainWorld();
  const Timed* timed = world == nullptr || entry == nullptr ? nullptr : TimedTech(TechIdOf(entry));
  if (timed == nullptr || HasBit(entry, kHomeCity) || (HasBit(entry, kInfinite) && timed->room == 0.0f)) {
    return;  // no such tag, or one that ends nothing
  }
  std::uint32_t left = PlayerTimeLeft(world, entry, *timed);
  const char* marker = unit == nullptr ? nullptr : Marker(unit, TechIdOf(entry));
  if (marker != nullptr) {
    const std::uint32_t end = uhc::markers::Word(const_cast<char*>(marker), 2);
    left = end > Now(world) ? end - Now(world) : 0;
  }
  wchar_t line[96];
  if (left != 0) {
    swprintf_s(line, L"\n<color=0.4, 1, 0.4>Active: %u s left</color>", Seconds(left));
  } else {
    swprintf_s(line, L"\n<color=0.4, 1, 0.4>Lasts %g s</color>", static_cast<double>(timed->seconds));
  }
  uhc::AppendTechRollover(rollover, line);
}

bool __stdcall RoomRow(const char* panel, const char* unit) {
  const char* world = MainWorld();
  if (world == nullptr || g_rooms.empty()) {
    return false;
  }
  std::int32_t room = 0;
  std::uint32_t end = 0;  // the first to end
  uhc::markers::ForEach(unit, kStat, [&](char* marker) {
    if (uhc::markers::Word(marker, 0) == kWord) {
      room += static_cast<std::int32_t>(uhc::markers::Word(marker, 3));
      const std::uint32_t its = uhc::markers::Word(marker, 2);
      end = end == 0 || its < end ? its : end;
    }
    return true;
  });
  if (end == 0) {
    return false;
  }
  wchar_t value[64];
  swprintf_s(value, L"%+g, %u s", static_cast<double>(room) / g_uhcPopScale,
             Seconds(end > Now(world) ? end - Now(world) : 0));
  return uhc::SetUnitPanelRow(panel, L"Extra population", value);
}

}  // namespace

namespace uhc {

Outcome ApplyTimedTechs(const Config& config) {
  const Config::Args* args = config.First("timedTechs");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else if (_stricmp(arg.c_str(), "notext") == 0) {
      g_text = false;
    } else {
      Log(L"timedTechs: unknown option %hs (expected: [notext] [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll("timedTechs", {&sites::kTimedTechActivateCall, &sites::kTimedTechAddRoom, &sites::kTimedTechRoomKey,
                                &sites::kTimedTechRemoveCall}) ||
      !OnDatabaseLoad(&ForgetOnDataLoad) || !AddTechTagHandler("EffectDuration", &ReadDuration) ||
      !AddTechTagHandler("BuildingPopulation", &ReadRoom) || !AddCanResearchFilter("timedTechs", &RefuseWhileActive) ||
      !AddWorldTick(&Tick) ||
      (g_text && (!AddTechRolloverLine("timedTechs", &TimeLine) || !AddUnitPanelRow(&RoomRow))) ||
      !WriteCall(kActivateCall, reinterpret_cast<const void*>(&ActivateInBuilding))) {
    return Outcome::kFailed;
  }
  Log(L"timedTechs: a rule of the match: every player needs the key and the same techtree");
  return Outcome::kApplied;
}

}  // namespace uhc
