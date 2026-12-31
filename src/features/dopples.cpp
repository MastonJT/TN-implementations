// noCorpseDopples [UnitType] [expire=<seconds>] [keepFog] [log]: a dead unit of the marker type leaves no
// dopple, and is not drawn under the fog of war.
//
// A dopple is the copy of a unit that a player keeps seeing under the fog of war after the unit
// left his view. The per-unit visibility update FUN_0048679A creates one when a unit leaves a
// player's view (0x49520B) and its proto is Doppled, the unit is in the world (state bit 8) and
// state bit 1Dh is clear; a DoppleOnlyWhenDead proto only while gaia owns it. The creation call
// 0x4DB3D0 makes the dopple for that player and for the players who share his vision. Nothing
// asks whether the unit is alive: a hunt's carcass that still holds food gets a dopple in its
// death pose, and the dopple stays until the player sees the spot again, long after the carcass
// was eaten (by other players' hunters, or allies') or abandoned. A depleted carcass is never
// doppled, because the game takes it out of the world (bit 8) before it decays. Stock hunts use
// VisibleUnderFogOnlyAfterSeen instead and are never doppled; a mod that makes its hunts Doppled
// keeps a live herd stays where it was last seen.
//
// The hook runs just before the creation call: a unit whose proto is of the marker type (default
// AbstractNoCorpseDopple; "Huntable" covers every hunt with no data change) and that is not alive
// (unit vtable slot A4h, the stock test) gets no dopple, for any player. It simply disappears
// into the fog. A live marked unit is still doppled. The hook is in hooks/dopple_hooks.asm.
//
// A dopple made while the unit lived stays when it dies out of sight. expire= ends every dopple of a marked
// proto that many seconds after it was made, live or dead, so its going says nothing about the unit. The
// world update's manager update 0x491961 asks 0x49192B of each dopple whether it ends (true: 0x5038E0 takes it
// out); the call at 0x49198B goes to a wrapper that also says true past that age. [dopple+0] is the game time
// it was made and [dopple+12Ch] its proto ID. Simulation time and data only, in the simulation update, so
// every machine ends the same dopples.
//
// The carcass itself: a hunt is usually not Doppled but VisibleUnderFogOnlyAfterSeen (some mods' boars also
// VisibleUnderFogIfGaia), so the unit (not a copy) stays drawn under the fog once seen, dead or alive. The
// visibility update computes the unit's masks in FUN_00486B1A (thiscall(proto, ...), ret 38h), which gets the
// isAlive result as its argument 3 and the unit's "seen by" mask &[[unit+B4h]+B4h] as its argument 8. It
// turns VisibleUnderFog (flag 8), a live gaia DoppleOnlyWhenDead (55h) unit and a gaia VisibleUnderFogIfGaia
// (9) unit into "kept under the fog" (0x486B51..0x486BF6), and keeps a VisibleUnderFogOnlyAfterSeen (79h)
// unit for every player in the "seen by" mask (0x486D59, 0x486DBC, 0x49329C, each reading no mask when the
// argument is 0). The fog flags hook at 0x486B51, for a dead unit of the marker type called from the unit
// update (return address 0x48691E; the dopples' own caller 0x4A9D7F is left alone), zeroes argument 8 and
// skips to "not kept" (0x486BF6): the carcass then counts as in view only where a player sees it now, like
// any unit without those flags. The engine updates a carcass's visibility when sight around it changes
// (checked in game: its "in view" bit for the player goes when he leaves, comes back when he returns). A live
// one keeps the stock flags.
//
// FUN_0048A9EF (bool thiscall(unit, player)) asks the same question for some callers from the stored masks:
// true when the unit is in his view, else the rules at 0x55F5B2 (VisibleUnderFog, IfGaia, and for a player
// who saw it OnlyAfterSeen or Doppled). The rules hook there returns false for a dead unit of the marker type,
// so those callers agree. It was not reached in the tests (the render does not ask it). keepFog leaves both
// hooks out (the dopple skip only). Both read simulation data only (the proto, the stock alive result, vtable
// slot A4h), so every machine computes the same masks.
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../unittypes.h"

namespace {

// One line per skipped dopple; a long game with many hunts stops logging after this many.
constexpr unsigned kMaxLogLines = 1000;
unsigned g_logged = 0;

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +140h database
constexpr float kMaxExpireSeconds = 3600.0f;

using DoppleUpdateFn = bool(__thiscall*)(char* dopple, std::int32_t a, std::int32_t b, std::int32_t c);
using ProtoByIdFn = const char*(__thiscall*)(const char* database, std::int32_t id);
using ProtoIsTypeFn = bool(__thiscall*)(const char* proto, std::int32_t typeId);
const auto kDoppleUpdate = reinterpret_cast<DoppleUpdateFn>(0x0049192B);
const auto kProtoById = reinterpret_cast<ProtoByIdFn>(0x0045316E);
const auto kProtoIsType = reinterpret_cast<ProtoIsTypeFn>(0x0044D7FA);

std::uint32_t g_expireMs = 0;
bool g_fogLog = false;
// Units already logged by the fog hook, which asks every frame.
std::vector<std::int32_t> g_fogLogged;
std::vector<std::int32_t> g_fogLoggedProtos;
// By proto ID: 0 not asked yet, 1 marked, 2 not. Cleared on each database load.
std::vector<std::uint8_t> g_marked;

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

// A unit's proto is at [unit+5Ch]; its name, for the log, at [proto+10h].
const char* ProtoName(const char* unit) {
  const char* proto = Field<const char*>(unit, 0x5C);
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name == nullptr ? "?" : name;
}

}  // namespace

extern "C" {
extern std::int32_t g_uhcNoCorpseDoppleType;
extern std::int32_t g_uhcNoCorpseDoppleLog;
}

namespace {

void NewDatabase(char*) {
  g_marked.clear();
  g_fogLogged.clear();
  g_fogLoggedProtos.clear();
}

bool IsMarked(const char* database, std::int32_t protoId) {
  if (protoId < 0 || g_uhcNoCorpseDoppleType < 0) {
    return false;
  }
  if (static_cast<std::size_t>(protoId) >= g_marked.size()) {
    g_marked.resize(static_cast<std::size_t>(protoId) + 1, 0);
  }
  std::uint8_t& known = g_marked[protoId];
  if (known == 0) {
    const char* proto = kProtoById(database, protoId);
    known = proto != nullptr && kProtoIsType(proto, g_uhcNoCorpseDoppleType) ? 1 : 2;
  }
  return known == 1;
}

// In place of the call at 0x49198B. Runs the stock update, and ends a marked dopple past its age.
bool __fastcall DoppleUpdate(char* dopple, void*, std::int32_t a, std::int32_t b, std::int32_t c) {
  if (kDoppleUpdate(dopple, a, b, c)) {
    return true;
  }
  const char* game = *reinterpret_cast<char* const*>(kGameGlobal);
  const char* world = game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
  const char* database = game == nullptr ? nullptr : Field<const char*>(game, 0x140);
  if (world == nullptr || database == nullptr) {
    return false;
  }
  const std::uint32_t now = Field<std::uint32_t>(world, 0x108);
  const std::uint32_t made = Field<std::uint32_t>(dopple, 0x00);
  if (static_cast<std::int32_t>(now - made) < static_cast<std::int32_t>(g_expireMs) ||
      !IsMarked(database, Field<std::int32_t>(dopple, 0x12C))) {
    return false;
  }
  if (g_uhcNoCorpseDoppleLog != 0 && g_logged < kMaxLogLines) {
    ++g_logged;
    uhc::Log(L"noCorpseDopples: the dopple of unit %d, made at %.1f s, ends at %.1f s (player %d)",
             Field<std::int32_t>(dopple, 0x0C), made / 1000.0, now / 1000.0, b);
  }
  return true;
}

}  // namespace

extern "C" {
std::int32_t g_uhcNoCorpseDoppleType = -1;  // marker unittype ID, set on each database load
std::int32_t g_uhcNoCorpseDoppleLog = 0;    // 1 with "noCorpseDopples ... log"

void UhcNoCorpseDoppleHook();
void UhcNoCorpseFogHook();
void UhcNoCorpseFogFlagsHook();

using IsAliveFn = bool(__thiscall*)(const char* unit);

// Called by the fog hook for a unit no longer in a player's view: nonzero hides it.
std::int32_t __stdcall UhcNoCorpseFogHidden(const char* unit) {
  const char* proto = Field<const char*>(unit, 0x5C);
  const char* game = *reinterpret_cast<char* const*>(kGameGlobal);
  const char* database = game == nullptr ? nullptr : Field<const char*>(game, 0x140);
  if (proto == nullptr || database == nullptr || !IsMarked(database, Field<std::int32_t>(proto, 0x04))) {
    return 0;
  }
  const auto isAlive = reinterpret_cast<IsAliveFn>(Field<const void*>(Field<const char*>(unit, 0x00), 0xA4));
  if (isAlive(unit)) {
    return 0;
  }
  if (g_fogLog && g_logged < kMaxLogLines) {
    const std::int32_t id = Field<std::int32_t>(unit, 0x10);
    bool seen = false;
    for (std::int32_t logged : g_fogLogged) {
      seen = seen || logged == id;
    }
    if (!seen) {
      g_fogLogged.push_back(id);
      ++g_logged;
      uhc::Log(L"noCorpseDopples: unit %d (%hs) is dead and out of view; not drawn under the fog", id,
               ProtoName(unit));
    }
  }
  return 1;
}

// Called by the fog flags hook for a dead unit: nonzero when its proto is of the marker type.
std::int32_t __stdcall UhcNoCorpseFogMarked(const char* proto) {
  const char* game = *reinterpret_cast<char* const*>(kGameGlobal);
  const char* database = game == nullptr ? nullptr : Field<const char*>(game, 0x140);
  if (proto == nullptr || database == nullptr) {
    return 0;
  }
  const std::int32_t protoId = Field<std::int32_t>(proto, 0x04);
  if (!IsMarked(database, protoId)) {
    return 0;
  }
  if (g_fogLog && g_logged < kMaxLogLines) {
    bool seen = false;
    for (std::int32_t logged : g_fogLoggedProtos) {
      seen = seen || logged == protoId;
    }
    if (!seen) {
      g_fogLoggedProtos.push_back(protoId);
      ++g_logged;
      const char* name = Field<const char*>(proto, 0x10);
      uhc::Log(L"noCorpseDopples: a dead %hs is not kept under the fog (first one; the next ones are not logged)",
               name == nullptr ? "?" : name);
    }
  }
  return 1;
}

// Called by the hook for every dopple it skips (only with "log"). `player` lost sight of `unit`.
void __stdcall UhcNoCorpseDoppleLog(const char* unit, std::int32_t player) {
  if (g_logged >= kMaxLogLines) {
    return;
  }
  ++g_logged;
  uhc::Log(L"noCorpseDopples: unit %d (%hs, hp %.1f) left player %d's view dead; no dopple",
           Field<std::int32_t>(unit, 0x10), ProtoName(unit), static_cast<double>(Field<float>(unit, 0x64)), player);
  if (g_logged == kMaxLogLines) {
    uhc::Log(L"noCorpseDopples: %u dopples logged; the next ones are skipped without a log line", kMaxLogLines);
  }
}
}

namespace uhc {

Outcome ApplyNoCorpseDopples(const Config& config) {
  const Config::Args* args = config.First("noCorpseDopples");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }

  std::string typeName = "AbstractNoCorpseDopple";
  bool typeGiven = false;
  bool log = false;
  bool fog = true;
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      log = true;
    } else if (_stricmp(arg.c_str(), "keepFog") == 0) {
      fog = false;
    } else if (_strnicmp(arg.c_str(), "expire=", 7) == 0) {
      const float seconds = static_cast<float>(std::atof(arg.c_str() + 7));
      if (!(seconds > 0.0f) || seconds > kMaxExpireSeconds) {
        Log(L"noCorpseDopples: %hs: expected seconds above 0 and at most %.0f; feature not applied", arg.c_str(),
            static_cast<double>(kMaxExpireSeconds));
        return Outcome::kFailed;
      }
      g_expireMs = static_cast<std::uint32_t>(seconds * 1000.0f);
    } else if (!typeGiven) {
      typeName = arg;
      typeGiven = true;
    } else {
      Log(L"noCorpseDopples: unexpected argument %hs (expected: [UnitType] [expire=<seconds>] [keepFog] [log]); feature not applied",
          arg.c_str());
      return Outcome::kFailed;
    }
  }

  if (!VerifyAll("noCorpseDopples", {&sites::kNoCorpseDoppleCreate, &sites::kNoCorpseDoppleGaiaCheck,
                                     &sites::kNoCorpseDoppleSkip, &sites::kNoCorpseDoppleAliveCall})) {
    return Outcome::kFailed;
  }
  if (g_expireMs != 0 && !VerifyAll("noCorpseDopples expire", {&sites::kDoppleUpdateCall, &sites::kDoppleInitProto})) {
    return Outcome::kFailed;
  }
  if (fog && !VerifyAll("noCorpseDopples fog", {&sites::kNoCorpseFogTest, &sites::kNoCorpseFogRules,
                                                 &sites::kNoCorpseFogFalse, &sites::kNoCorpseFogFlags,
                                                 &sites::kNoCorpseFogKeepNone})) {
    return Outcome::kFailed;
  }
  if (!RequestAbstractUnitType(typeName.c_str(), &g_uhcNoCorpseDoppleType)) {
    return Outcome::kFailed;
  }
  g_uhcNoCorpseDoppleLog = log ? 1 : 0;
  g_fogLog = log;
  // Replaces mov eax,[esp+2Ch] / mov ecx,[esp+54h] at 0x49534D; the hook re-executes them.
  if (!WriteJmp(sites::kNoCorpseDoppleCreate.va, reinterpret_cast<const void*>(&UhcNoCorpseDoppleHook), 8)) {
    return Outcome::kFailed;
  }
  if ((g_expireMs != 0 || fog) && !OnDatabaseLoad(&NewDatabase)) {
    return Outcome::kFailed;
  }
  if (g_expireMs != 0 && !WriteCall(sites::kDoppleUpdateCall.va, reinterpret_cast<const void*>(&DoppleUpdate))) {
    return Outcome::kFailed;
  }
  // Replaces cmp ecx,20h / jge 55F6DDh at 0x55F5B2; the hook continues after them (the jge never jumps).
  // Replaces cmp dword [edi+54h],8 / jbe at 0x486B51; the hook re-executes them.
  if (fog && (!WriteJmp(sites::kNoCorpseFogRules.va, reinterpret_cast<const void*>(&UhcNoCorpseFogHook), 9) ||
              !WriteJmp(sites::kNoCorpseFogFlags.va + 0x37, reinterpret_cast<const void*>(&UhcNoCorpseFogFlagsHook), 6))) {
    return Outcome::kFailed;
  }
  Log(L"noCorpseDopples: dead units of unittype %hs leave no dopple%ls in the fog of war%ls (every player needs the same line)",
      typeName.c_str(), fog ? L" and are not drawn" : L"", log ? L", every skipped dopple logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
