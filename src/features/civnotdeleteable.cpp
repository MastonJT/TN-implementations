// civNotDeleteable [log]: buildings a civ lists cannot be deleted by their human owner once finished.
//
// Civ tag in civs.xml (read through civtags.h), as many as wanted:
//
//   <NotDeleteable>Barracks</NotDeleteable>       <!-- a proto name or an abstract type -->
//
// The game's own rule: the delete order (command type 7, its per-unit step FUN_007CCF7F, vtable 0xB87E30 slot 21)
// deletes a finished building only when its proto has flag 2Fh, which <Flag>NotDeleteable</Flag> clears, unless the
// order carries its force bit (bit 0 of byte 2 of [cmd+58h]); a foundation (0x44DDB4 false) is always deletable.
// The interface asks the same before it sends the order (0x82D4BC, the "can delete" test of uiDeleteSelectedUnit
// 0x7E5197 and of the direct delete 0x82F1E3), reading the flag byte itself. Every delete order is made by 0x82F923 or
// 0x82F1E3: the player's (no force), the AI's aiTaskUnitDelete 0x724F9E and its own foundation cleanup 0x73E547 (no
// force), and the trigger's trUnitDelete 0x982771 (force). So the key answers both tests as if the flag were off for
// a finished building of a listed proto, when the one deleting is human: the interface test (the local player) and
// the order's test at 0x7CD017, where the order's player is [cmd+20h] and a computer player has [player+4FCh] = 1
// (kbIsPlayerHuman 0x883AEC). The AI and triggers delete as before; foundations stay deletable.
//
// A tech can turn it on or off per player: <Effect type="Data" subtype="NotDeleteable" amount="1" unittype="X">
// <Target type="Player"/></Effect>, amount 1 on, 0 off, X a proto or an abstract type; the last effect for a unit wins
// over the civ's list. Those switches are kept in saved games as saved markers (savedmarkers.h, stat 70h).
#include <windows.h>

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cwchar>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "../civtags.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../savedmarkers.h"
#include "../techsubtypes.h"
#include "../worldref.h"
#include "../worldtick.h"

extern "C" {
void UhcNotDeleteableSimHook();
void UhcNotDeleteableUiHook();
}

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;
constexpr std::uint32_t kSimTest = 0x007CD017;
constexpr std::uint32_t kUiTest = 0x0082D4FB;
constexpr std::size_t kProtoTable = 0x54;
constexpr std::size_t kTypeNames = 0x190;
constexpr std::int32_t kDeleteableFlag = 0x2F;
constexpr int kPlayers = 16;
constexpr int kMaxLines = 300;
constexpr std::int32_t kStat = 0x70;
constexpr std::uint32_t kMagic = 0x4E440000;  // 'ND' << 16
constexpr std::uint32_t kMask = 0xFFFF0000;

using XmlAttributeFn = bool(__thiscall*)(const void* node, const char* name, const void** out);
using XmlTextFn = const char*(__thiscall*)(const void* text);
using NameBucketFn = std::int32_t(__thiscall*)(const void* table, const char* name);
using NameFindFn = bool(__thiscall*)(const void* table, const char* name, std::int32_t bucket, std::int32_t* id);
using ProtoIsTypeFn = bool(__thiscall*)(const char* proto, std::int32_t type);
using UnitFlagFn = bool(__thiscall*)(const char* unit, std::int32_t flag);
using IsBuiltFn = bool(__thiscall*)(const char* unit);
using PlayerByIdFn = char*(__thiscall*)(const char* world, std::int32_t id);
using UnitTestFn = bool(__thiscall*)(const char* unit);

const auto kXmlAttribute = reinterpret_cast<XmlAttributeFn>(0x00598F37);
const auto kXmlText = reinterpret_cast<XmlTextFn>(0x00402733);
const auto kNameBucket = reinterpret_cast<NameBucketFn>(0x0058E685);
const auto kNameFind = reinterpret_cast<NameFindFn>(0x0040295B);
const auto kProtoIsType = reinterpret_cast<ProtoIsTypeFn>(0x0044D7FA);
const auto kUnitFlag = reinterpret_cast<UnitFlagFn>(0x0044D063);
const auto kIsBuilt = reinterpret_cast<IsBuiltFn>(0x0044DDB4);
const auto kPlayerById = reinterpret_cast<PlayerByIdFn>(0x0044CB21);

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

const char* Game() { return *reinterpret_cast<const char* const*>(kGameGlobal); }
const char* World() {
  const char* game = Game();
  return game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
}
const char* Database() {
  const char* game = Game();
  return game == nullptr ? nullptr : Field<const char*>(game, 0x140);
}

bool IsAlive(const char* unit) { return (*reinterpret_cast<UnitTestFn const* const*>(unit))[0xA4 / 4](unit); }
bool IsDead(const char* unit) {
  const auto* bits = Field<const std::uint8_t*>(unit, 4);
  return bits != nullptr && Field<std::uint32_t>(unit, 8) > 11 && (bits[1] & 0x08) != 0;
}
std::int32_t UnitId(const char* unit) { return Field<std::int32_t>(unit, 0x10); }
std::int32_t OwnerId(const char* unit) {
  const char* owner = Field<const char*>(unit, 0x44);
  return owner == nullptr ? -1 : Field<std::int32_t>(owner, 0);
}
const char* ProtoName(const char* proto) {
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name == nullptr ? "?" : name;
}

bool g_log = false;
int g_lines = 0;

void Line(const wchar_t* format, ...) {
  if (!g_log || g_lines >= kMaxLines) {
    return;
  }
  wchar_t text[512];
  va_list args;
  va_start(args, format);
  _vsnwprintf_s(text, _TRUNCATE, format, args);
  va_end(args);
  ++g_lines;
  uhc::Log(L"%ls%ls", text, g_lines == kMaxLines ? L" (no more lines are logged)" : L"");
}

std::string Narrow(const wchar_t* text) {
  std::string out;
  for (; text != nullptr && *text != L'\0'; ++text) {
    out += *text < 0x80 ? static_cast<char>(*text) : '?';
  }
  const auto first = out.find_first_not_of(" \t\r\n");
  return first == std::string::npos ? std::string() : out.substr(first, out.find_last_not_of(" \t\r\n") - first + 1);
}

std::int32_t TypeId(const char* db, const std::string& name) {
  const char* table = db + kTypeNames;
  std::int32_t id = -1;
  if (name.empty() || !kNameFind(table, name.c_str(), kNameBucket(table, name.c_str()), &id)) {
    return -1;
  }
  return id;
}

bool Matches(const char* proto, std::int32_t type) {
  return proto != nullptr && type >= 0 &&
         (Field<std::int32_t>(proto, 4) == type || Field<std::int32_t>(proto, 8) == type || kProtoIsType(proto, type));
}

// --- The civs' lists ------------------------------------------------------------------------------------------------

struct CivEntry {
  const char* civPtr;
  std::int32_t civId;
  std::string name;
  std::int32_t type = -1;
};
std::vector<CivEntry> g_entries;
const char* g_resolved = nullptr;

void ReadTag(const char* civ, std::int32_t civId, const wchar_t* text) {
  // A data reload makes new civ objects: drop what an earlier one gave this civ.
  for (auto it = g_entries.begin(); it != g_entries.end();) {
    it = it->civId == civId && it->civPtr != civ ? g_entries.erase(it) : it + 1;
  }
  const std::string name = Narrow(text);
  if (name.empty()) {
    uhc::Log(L"civNotDeleteable: civ %d: an empty <NotDeleteable>; ignored", civId);
    return;
  }
  g_entries.push_back({civ, civId, name, -1});
  g_resolved = nullptr;
}

void Resolve() {
  const char* db = Database();
  const char* table = db == nullptr ? nullptr : Field<const char*>(db, kProtoTable);
  if (table == nullptr || table == g_resolved) {
    return;
  }
  g_resolved = table;
  for (CivEntry& entry : g_entries) {
    entry.type = TypeId(db, entry.name);
    if (entry.type < 0) {
      uhc::Log(L"civNotDeleteable: civ %d: <NotDeleteable>%hs</NotDeleteable> is no unit or unit type; ignored",
               entry.civId, entry.name.c_str());
    } else {
      Line(L"civNotDeleteable: civ %d: %hs (%d) cannot be deleted by its human owner", entry.civId,
           entry.name.c_str(), entry.type);
    }
  }
}

bool CivLists(const char* player, const char* proto) {
  const std::int32_t count = Field<std::int32_t>(player, 0x24);
  const std::int32_t* civs = Field<const std::int32_t*>(player, 0x20);
  for (const CivEntry& entry : g_entries) {
    for (std::int32_t i = 0; civs != nullptr && i < count; ++i) {
      if (civs[i] == entry.civId && Matches(proto, entry.type)) {
        return true;
      }
    }
  }
  return false;
}

// --- The tech switches, per player -----------------------------------------------------------------------------------

struct Switch {
  std::int32_t type;
  bool on;
  std::uint32_t seq;
};
std::vector<Switch> g_switches[kPlayers];
std::uint32_t g_nextSeq = 1;
std::vector<std::string> g_effectNames;  // the unittype of each effect read, by the effect's field +10h
std::vector<std::int32_t> g_effectTypes;
bool g_dirty = false;
uhc::WorldRef g_world;
std::uint32_t g_lastTime = 0;
std::uint32_t g_lastStep = 0;
std::int32_t g_carrier = -1;

// The switch for this proto that was set last, or none.
const Switch* SwitchFor(std::int32_t player, const char* proto) {
  if (player < 0 || player >= kPlayers) {
    return nullptr;
  }
  const Switch* best = nullptr;
  for (const Switch& s : g_switches[player]) {
    if (Matches(proto, s.type) && (best == nullptr || s.seq > best->seq)) {
      best = &s;
    }
  }
  return best;
}

char* UnitByIdFast(const char* world, std::int32_t id) {
  if (world == nullptr || id < 0 || (id & 0x3FFFF) >= Field<std::int32_t>(world, 0x10)) {
    return nullptr;
  }
  char* unit = Field<char* const*>(world, 0x0C)[id & 0x3FFFF];
  return unit != nullptr && Field<std::int32_t>(unit, 0x10) == id ? unit : nullptr;
}

void FreeOurs(char* unit) {
  uhc::markers::ForEach(unit, kStat, [](char* marker) {
    if ((uhc::markers::Word(marker, 0) & kMask) == kMagic) {
      uhc::markers::Free(marker);
    }
    return true;
  });
}

void WriteMarkers(const char* world) {
  char* carrier = UnitByIdFast(world, g_carrier);
  if (carrier != nullptr) {
    FreeOurs(carrier);
  }
  bool any = false;
  for (int p = 0; p < kPlayers; ++p) {
    any = any || !g_switches[p].empty();
  }
  if (!any) {
    g_carrier = -1;
    g_dirty = false;
    return;
  }
  if (carrier == nullptr || !IsAlive(carrier) || IsDead(carrier)) {
    carrier = nullptr;
    const std::int32_t count = Field<std::int32_t>(world, 0x10);
    char* const* table = Field<char* const*>(world, 0x0C);
    for (std::int32_t i = 0; table != nullptr && i < count && carrier == nullptr; ++i) {
      char* unit = table[i];
      if (unit != nullptr && OwnerId(unit) >= 1 && IsAlive(unit) && !IsDead(unit)) {
        carrier = unit;
      }
    }
    if (carrier == nullptr) {
      return;  // again at the next tick
    }
  }
  for (int p = 0; p < kPlayers; ++p) {
    for (const Switch& s : g_switches[p]) {
      char* marker = uhc::markers::Take(carrier, kStat);
      if (marker == nullptr) {
        return;
      }
      uhc::markers::Word(marker, 0) = kMagic | (static_cast<std::uint32_t>(p) << 8) | 1;
      uhc::markers::Word(marker, 1) = static_cast<std::uint32_t>(s.type);
      uhc::markers::Word(marker, 2) = s.on ? 1 : 0;
      uhc::markers::Word(marker, 3) = s.seq;
    }
  }
  g_carrier = UnitId(carrier);
  g_dirty = false;
}

void LoadMarkers(const char* world) {
  for (auto& list : g_switches) {
    list.clear();
  }
  g_nextSeq = 1;
  g_carrier = -1;
  g_dirty = false;
  int loaded = 0;
  const std::int32_t count = Field<std::int32_t>(world, 0x10);
  char* const* table = Field<char* const*>(world, 0x0C);
  for (std::int32_t i = 0; table != nullptr && i < count; ++i) {
    char* unit = table[i];
    if (unit == nullptr) {
      continue;
    }
    uhc::markers::ForEach(unit, kStat, [unit, &loaded](char* marker) {
      const std::uint32_t w0 = uhc::markers::Word(marker, 0);
      if ((w0 & kMask) != kMagic) {
        return true;
      }
      const int p = static_cast<int>((w0 >> 8) & 0xFF);
      if (p < kPlayers) {
        const std::uint32_t seq = uhc::markers::Word(marker, 3);
        g_switches[p].push_back({static_cast<std::int32_t>(uhc::markers::Word(marker, 1)),
                                 uhc::markers::Word(marker, 2) != 0, seq});
        if (seq >= g_nextSeq) {
          g_nextSeq = seq + 1;
        }
        g_carrier = UnitId(unit);
        ++loaded;
      }
      return true;
    });
  }
  if (loaded > 0) {
    Line(L"civNotDeleteable: %d tech switch(es) restored from saved markers", loaded);
  }
}

void SyncWorld(const char* world) {
  if (world == nullptr) {
    return;
  }
  const std::uint32_t time = Field<std::uint32_t>(world, 0x108);
  const std::uint32_t step = Field<std::uint32_t>(world, 0xF8);
  if (world != g_world || time < g_lastTime || step < g_lastStep) {
    g_world = world;
    g_lastTime = time;
    g_lastStep = step;
    LoadMarkers(world);
    return;
  }
  g_lastTime = time;
  g_lastStep = step;
}

void OnWorldTick(char* world, std::int32_t) {
  if (world == nullptr) {
    return;
  }
  SyncWorld(world);
  if (g_dirty) {
    WriteMarkers(world);
  }
}

bool ParseEffect(void* db, char* effect, const char* node) {
  const void* value = nullptr;
  std::string name;
  if (node != nullptr && kXmlAttribute(node, "unittype", &value) && value != nullptr) {
    const char* text = kXmlText(value);
    name = text == nullptr ? std::string() : std::string(text);
  }
  const std::int32_t type = TypeId(static_cast<const char*>(db), name);
  if (type < 0) {
    uhc::Log(L"civNotDeleteable: a NotDeleteable effect has unittype \"%hs\", no unit or unit type; effect dropped",
             name.c_str());
    return false;
  }
  *reinterpret_cast<std::int32_t*>(effect + 0x10) = static_cast<std::int32_t>(g_effectTypes.size());
  g_effectTypes.push_back(type);
  g_effectNames.push_back(name);
  return true;
}

std::int32_t RunEffect(char* player, std::int32_t* field, float* amount) {
  if (*field < 0 || static_cast<std::size_t>(*field) >= g_effectTypes.size()) {
    return uhc::kPlayerSubtypeFail;
  }
  const std::int32_t playerId = Field<std::int32_t>(player, 0);
  if (playerId < 0 || playerId >= kPlayers) {
    return uhc::kPlayerSubtypeFail;
  }
  if (const char* world = World()) {
    SyncWorld(world);
  }
  const std::int32_t type = g_effectTypes[static_cast<std::size_t>(*field)];
  const bool on = *amount >= 0.5f;
  auto& list = g_switches[playerId];
  bool found = false;
  for (Switch& s : list) {
    if (s.type == type) {
      s.on = on;
      s.seq = g_nextSeq++;
      found = true;
    }
  }
  if (!found) {
    list.push_back({type, on, g_nextSeq++});
  }
  g_dirty = true;
  Line(L"civNotDeleteable: p%d: %hs %ls by a tech", playerId,
       g_effectNames[static_cast<std::size_t>(*field)].c_str(), on ? L"cannot be deleted" : L"can be deleted again");
  return uhc::kPlayerSubtypeDone;
}

// A finished building of the owner's list (or switched on by a tech, the last switch winning).
bool Protected(const char* unit) {
  const char* owner = Field<const char*>(unit, 0x44);
  const char* proto = Field<const char*>(unit, 0x5C);
  if (owner == nullptr || proto == nullptr) {
    return false;
  }
  if (!g_entries.empty()) {
    Resolve();
  }
  if (const Switch* s = SwitchFor(Field<std::int32_t>(owner, 0), proto)) {
    return s->on;
  }
  return CivLists(owner, proto);
}

bool HumanPlayer(std::int32_t playerId) {
  const char* world = World();
  const char* player = world == nullptr ? nullptr : kPlayerById(world, playerId);
  return player != nullptr && Field<std::uint8_t>(player, 0x4FC) != 1;
}

}  // namespace

// The delete order's test of flag 2Fh (0x7CD017): `cmd` is the order, [cmd+20h] the player who gave it.
extern "C" bool __stdcall UhcNotDeleteableSim(const char* unit, const char* cmd) {
  const bool stock = kUnitFlag(unit, kDeleteableFlag);
  if (!stock || (g_entries.empty() && g_switches[OwnerId(unit) & 0xF].empty())) {
    return stock;
  }
  if (const char* world = World()) {
    SyncWorld(world);
  }
  const std::int32_t issuer = Field<std::int32_t>(cmd, 0x20);
  if (!kIsBuilt(unit) || !HumanPlayer(issuer) || !Protected(unit)) {
    return stock;
  }
  Line(L"civNotDeleteable: p%d's order to delete %hs %d refused", issuer, ProtoName(Field<const char*>(unit, 0x5C)),
       UnitId(unit));
  return false;
}

// The interface's test (0x82D4FB): the flag bit (80h or 0) the local player's delete sees.
extern "C" std::uint32_t __stdcall UhcNotDeleteableUi(const char* unit) {
  const char* proto = Field<const char*>(unit, 0x5C);
  const std::uint32_t stock = Field<const std::uint8_t*>(proto, 0x50)[5] & 0x80u;
  if (stock == 0 || (g_entries.empty() && g_switches[OwnerId(unit) & 0xF].empty())) {
    return stock;
  }
  return kIsBuilt(unit) && Protected(unit) ? 0u : stock;
}

namespace uhc {

Outcome ApplyCivNotDeleteable(const Config& config) {
  const Config::Args* args = config.First("civNotDeleteable");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  g_log = false;
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else {
      Log(L"civNotDeleteable: unexpected argument %hs (expected: [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll("civNotDeleteable", {&sites::kNotDeleteableSimCmd, &sites::kNotDeleteableSimTest,
                                      &sites::kNotDeleteableUiTest, &sites::kPlayerById, &sites::kIsA,
                                      &sites::kIsBuilt, &sites::kUnitAliveSlot})) {
    return Outcome::kFailed;
  }
  if (!AddCivTagHandler("NotDeleteable", &ReadTag) ||
      !AddTechPlayerSubtype("NotDeleteable", &ParseEffect, &RunEffect) || !AddWorldTick(&OnWorldTick)) {
    return Outcome::kFailed;
  }
  if (!WriteJmp(kSimTest, reinterpret_cast<const void*>(&UhcNotDeleteableSimHook), 9) ||
      !WriteJmp(kUiTest, reinterpret_cast<const void*>(&UhcNotDeleteableUiHook), 12)) {
    return Outcome::kFailed;
  }
  Log(L"civNotDeleteable: applied%ls", g_log ? L" (log)" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
