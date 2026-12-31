// kothBaseProtection [radius] [seconds] [log]: in King of the Hill, players' damage does nothing near the enemy's base.
//
// The base is the player's first Town Center, the unit [player+4F0h] that the placement rules call FirstTC (written once,
// at 0x67ABD4, and kept in saved games). While that unit is alive, built and a Building, the units and buildings of its
// owner and of the owner's allies whose centre is within <radius> metres of its centre take no damage from the players
// that are enemies of their owner. The owner can still delete the Town Center, and the protection ends with it. With
// <seconds> above 0 it also ends at that game time.
//
// King of the Hill is a match with the hill in it, a unit of the proto [db+5F88h] (ypKingsHill): maps place it only in
// that mode. Not the byte [0xCF07BD] that the game start copies from game setting 27h: a saved game does not bring it
// back, so after a load it holds what the last match left, which can differ between the machines of one game.
//
// The test is a guard of TakeDamageStock (takedamage.h), so it sees every hit: the game's, the shares of
// damagePropagation and the ticks of damageOverTime. A guarded hit deals 0. It reads game state only and keeps nothing,
// so every machine decides the same and a saved game needs nothing.
#include <windows.h>

#include <charconv>
#include <cstdint>
#include <string>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../takedamage.h"
#include "../worldref.h"

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +140h database
constexpr std::uint32_t kFirstTc = 0x4F0;     // player: the unit ID of the first Town Center, -1 until set
constexpr std::uint32_t kAliveSlot = 0xA4;    // unit vtable: bool thiscall(unit)
constexpr std::uint32_t kProtoTable = 0x54;   // in the database: the proto array (new for each data load)
constexpr std::uint32_t kHillProto = 0x5F88;  // in the database: the proto ID of ypKingsHill
constexpr std::uint32_t kTypeNames = 0x190;   // in the database: the unit type name table
constexpr std::int32_t kMaxRadius = 1000;
constexpr std::int32_t kMaxSeconds = 86400;
constexpr int kMaxLogLines = 200;

using UnitByIdFn = char*(__thiscall*)(const char* world, std::int32_t id);
using IsBuiltFn = bool(__thiscall*)(const char* unit);
using IsEnemyFn = bool(__thiscall*)(const char* player, std::int32_t id);
using AliveFn = bool(__thiscall*)(const char* unit);
using ProtoIsTypeFn = bool(__thiscall*)(const char* proto, std::int32_t typeId);
using NameBucketFn = std::int32_t(__thiscall*)(const void* table, const char* name);
using NameFindFn = bool(__thiscall*)(const void* table, const char* name, std::int32_t bucket, std::int32_t* id);

const auto kUnitById = reinterpret_cast<UnitByIdFn>(0x0044CC6D);
const auto kIsBuilt = reinterpret_cast<IsBuiltFn>(0x0044DDB4);
const auto kIsEnemy = reinterpret_cast<IsEnemyFn>(0x00484D2D);
const auto kProtoIsType = reinterpret_cast<ProtoIsTypeFn>(0x0044D7FA);
const auto kNameBucket = reinterpret_cast<NameBucketFn>(0x0058E685);
const auto kNameFind = reinterpret_cast<NameFindFn>(0x0040295B);

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

float g_radius = 50.0f;
float g_radiusSquared = 2500.0f;
std::uint32_t g_endMs = 0;  // 0: the whole match
bool g_log = false;
int g_logged = 0;
uhc::WorldRef g_loggedWorld;
const char* g_typesTable = nullptr;
std::int32_t g_building = -1;
uhc::WorldRef g_hillWorld;
std::uint32_t g_hillSecond = 0;
bool g_hill = false;

const char* ProtoName(const char* unit) {
  const char* proto = Field<const char*>(unit, 0x5C);
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name == nullptr ? "?" : name;
}

// The player's first Town Center, or nullptr when it protects nothing: gone, not built yet, or packed into a unit that
// can move.
const char* Base(const char* world, const char* player) {
  const std::int32_t id = Field<std::int32_t>(player, kFirstTc);
  const char* town = id < 0 ? nullptr : kUnitById(world, id);
  if (town == nullptr || g_building < 0 || !kProtoIsType(Field<const char*>(town, 0x5C), g_building)) {
    return nullptr;
  }
  const auto alive = reinterpret_cast<AliveFn>((*reinterpret_cast<void* const* const*>(town))[kAliveSlot / 4]);
  return alive(town) && kIsBuilt(town) ? town : nullptr;
}

bool Near(const char* unit, const char* town) {
  const float x = Field<float>(unit, 0x14) - Field<float>(town, 0x14);
  const float z = Field<float>(unit, 0x1C) - Field<float>(town, 0x1C);
  return x * x + z * z <= g_radiusSquared;
}

// Is the hill in this world? Looked up at the first hit of each second of game time, so a loaded game is seen too.
bool HasHill(const char* world, const char* database, std::uint32_t time) {
  const std::uint32_t second = time / 1000;
  if (world == g_hillWorld && second == g_hillSecond) {
    return g_hill;
  }
  g_hillWorld = world;
  g_hillSecond = second;
  g_hill = false;
  const std::int32_t hill = Field<std::int32_t>(database, kHillProto);
  const std::int32_t count = Field<std::int32_t>(world, 0x10);
  const char* const* units = Field<const char* const*>(world, 0x0C);
  for (std::int32_t i = 0; hill >= 0 && units != nullptr && i < count && !g_hill; ++i) {
    const char* proto = units[i] == nullptr ? nullptr : Field<const char*>(units[i], 0x5C);
    g_hill = proto != nullptr && Field<std::int32_t>(proto, 4) == hill;
  }
  return g_hill;
}

// Runs at every hit: the mode first, so any other game pays a few compares.
bool Protected(const char* unit, const uhc::TakeDamageArgs& args) {
  if (args.player <= 0) {
    return false;
  }
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  const char* world = game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
  if (world == nullptr) {
    return false;
  }
  const char* database = Field<const char*>(game, 0x140);
  const std::uint32_t time = Field<std::uint32_t>(world, 0x108);
  if ((g_endMs != 0 && time >= g_endMs) || !HasHill(world, database, time)) {
    return false;
  }
  const char* owner = Field<const char*>(unit, 0x44);
  if (owner == nullptr || !kIsEnemy(owner, args.player)) {
    return false;
  }
  const std::int32_t ownerId = Field<std::int32_t>(owner, 0);
  const std::int32_t slots = Field<std::int32_t>(world, 0x5C);
  const char* const* players = Field<const char* const*>(world, 0x58);
  if (ownerId <= 0 || players == nullptr) {
    return false;  // Gaia's units have no base
  }
  if (g_typesTable != Field<const char*>(database, kProtoTable)) {
    g_typesTable = Field<const char*>(database, kProtoTable);
    const char* names = database + kTypeNames;
    g_building = -1;
    if (!kNameFind(names, "Building", kNameBucket(names, "Building"), &g_building)) {
      g_building = -1;
    }
  }
  for (std::int32_t id = 1; id < slots; ++id) {
    const char* player = players[id];
    if (player == nullptr || (id != ownerId && kIsEnemy(owner, id))) {
      continue;
    }
    const char* town = Base(world, player);
    if (town == nullptr || !Near(unit, town)) {
      continue;
    }
    if (g_log) {
      if (g_loggedWorld != world) {
        g_loggedWorld = world;
        g_logged = 0;
      }
      if (g_logged < kMaxLogLines) {
        ++g_logged;
        uhc::Log(L"kothBaseProtection: unit %d (%hs) of player %d takes nothing from player %d: it is near the first Town "
                 L"Center of player %d%ls",
                 Field<std::int32_t>(unit, 0x10), ProtoName(unit), ownerId, args.player, id,
                 g_logged == kMaxLogLines ? L" (last line of this match)" : L"");
      }
    }
    return true;
  }
  return false;
}

bool ParseInt(const std::string& text, int high, int* value) {
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), *value);
  return error == std::errc() && end == text.data() + text.size() && *value >= 0 && *value <= high;
}

}  // namespace

namespace uhc {

Outcome ApplyKothBaseProtection(const Config& config) {
  const Config::Args* args = config.First("kothBaseProtection");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  int radius = 50;
  int seconds = 0;
  int numbers = 0;
  for (const std::string& arg : *args) {
    if (!g_log && _stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else if (!g_log && numbers == 0 && ParseInt(arg, kMaxRadius, &radius) && radius > 0) {
      ++numbers;
    } else if (!g_log && numbers == 1 && ParseInt(arg, kMaxSeconds, &seconds)) {
      ++numbers;
    } else {
      Log(L"kothBaseProtection: unexpected argument %hs (expected: [radius, 1 to %d m] [seconds, 0 to %d, 0 for the whole "
          L"match] [log]); feature not applied",
          arg.c_str(), kMaxRadius, kMaxSeconds);
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll("kothBaseProtection", {&sites::kKothHillProto, &sites::kFirstTcSet,
                                        &sites::kUnitById, &sites::kIsBuilt, &sites::kIsA, &sites::kPlayerIsEnemy})) {
    return Outcome::kFailed;
  }
  g_radius = static_cast<float>(radius);
  g_radiusSquared = g_radius * g_radius;
  g_endMs = static_cast<std::uint32_t>(seconds) * 1000u;
  if (!AddTakeDamageGuard(&Protected)) {
    return Outcome::kFailed;
  }
  if (seconds > 0) {
    Log(L"kothBaseProtection: in King of the Hill, no enemy damage within %d m of a player's first Town Center for the "
        L"first %d s (every player needs the same line)",
        radius, seconds);
  } else {
    Log(L"kothBaseProtection: in King of the Hill, no enemy damage within %d m of a player's first Town Center "
        L"(every player needs the same line)",
        radius);
  }
  return Outcome::kApplied;
}

}  // namespace uhc
