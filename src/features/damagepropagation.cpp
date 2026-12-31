// damagePropagation: a hit on a building of a connected chain is shared by the whole chain.
//
//   <DamagePropagation civ="Spanish">1</DamagePropagation>            in a building's <Unit> of protoy.xml
//   <DamagePropagation civ="Swedish" range="1">0.5</DamagePropagation>
//   <DamagePropagation mode="copy">1</DamagePropagation>              no civ: every civ
//
// A chain is the built, living buildings of one player whose protos have the tag for that player's civ (a line
// with the civ, else the line without one) and whose footprints touch: the gap between two footprints (each its
// centre +- its right axis [unit+38h] x ObstructionRadiusX +- its forward [unit+20h] x ObstructionRadiusZ, the
// world axes for a DontRotateObstruction proto, as the engine's placement test builds them) is at most the larger
// `range` of the two (metres, default 0.25: wall posts overlap their pieces by 0.2 to 0.6 m, docs/engine-symbols.md,
// "Damage propagation survey"). The chain is followed from piece to piece, up to 256 pieces.
//
// The value S (0 to 1) is the share of each hit spread over the chain's N pieces:
// - split (the default): the piece hit takes (1 - S) + S/N of the hit and every other piece S/N; the total is
//   the stock hit's (S = 1: an equal split). S = 0 turns the tag off for that civ.
// - mode="copy": the piece hit takes the whole hit and every other piece S times it (S = 1: every piece loses
//   the full hit, the stock wall levelling extended to the whole chain).
// Each piece takes its part through its own stock TakeDamage (takedamage.h), with the hit's attacker, so its own
// armor and bonus apply, and its kill, bounty, XP and death are as for a direct hit. The piece hit keeps the hit's
// flags (alerts, sounds, impact once); the others get p8 = 1 and p12 = -2, as the engine's own wall levelling
// calls them (no notification block, no impact drawn). Only a hit from an enemy of the owner with p8 = 0 is shared
// (the engine's nested hits use p8 = 1), never a hit inside a share. The stock wall levelling (0x6A3290) is skipped
// for the piece hit of a shared hit, as it would add damage on top of the shares (hooks/dmgprop_hooks.asm).
//
// Chains are kept in the DLL, keyed by unit ID (IDs carry a serial): at each hit every member is checked (in the
// unit table, alive, built, the same owner, tagged) and the chain is followed again when one fails or when it is
// older than 2 s of game time (new pieces). Nothing is saved: a loaded game rebuilds them at the first hit. Game
// state and game time only, and the pieces in unit ID order, so every machine shares a hit the same way.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdlib>
#include <cwchar>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../prototags.h"
#include "../takedamage.h"
#include "../unittypes.h"
#include "../worldref.h"

extern "C" {
void UhcDmgPropLevelHook();       // hooks/dmgprop_hooks.asm
char* g_uhcDmgPropSkipUnit = nullptr;  // the piece hit of a shared hit: the stock wall levelling is skipped for it
}

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +140h database
constexpr std::uint32_t kProtoTable = 0x54;         // in the database: the proto array (new for each data load)
constexpr std::uint32_t kGameTime = 0x108;          // world: the game time in ms
constexpr std::uint32_t kAliveSlot = 0xA4;          // unit vtable: bool thiscall(unit)
constexpr std::int32_t kRotateFlag = 0x1B;          // proto flag 27: the footprint turns with the unit
constexpr std::uint32_t kRefreshMs = 2000;          // a chain older than this is followed again at its next hit
constexpr std::size_t kMaxPieces = 256;
constexpr float kDefaultRange = 0.25f;
constexpr float kMaxRange = 50.0f;
constexpr int kMaxLogLines = 400;

struct IdList {  // the engine's dynamic array FUN_004A1C55 fills (resize 0x401113)
  std::int32_t* data;
  std::int32_t count;
  std::int32_t capacity;
};

using UnitsNearFn = std::int32_t(__thiscall*)(char* world, const float* point, float radius, char precise, IdList* out);
using UnitByIdFn = char*(__thiscall*)(char* world, std::int32_t id);
using IsBuiltFn = bool(__thiscall*)(const char* unit);
using IsEnemyFn = bool(__thiscall*)(const char* player, std::int32_t id);
using ProtoFlagFn = bool(__thiscall*)(const char* proto, std::int32_t flag);
using CivIdByNameFn = std::int32_t(__thiscall*)(const char* database, const char* name);
using XmlAttributeFn = bool(__thiscall*)(const void* node, const char* name, const void** out);
using XmlTextFn = const char*(__thiscall*)(const void* text);
using AliveFn = bool(__thiscall*)(const char* unit);

const auto kUnitsNear = reinterpret_cast<UnitsNearFn>(0x004A1C55);
const auto kUnitById = reinterpret_cast<UnitByIdFn>(0x0044CC6D);
const auto kIsBuilt = reinterpret_cast<IsBuiltFn>(0x0044DDB4);
const auto kIsEnemy = reinterpret_cast<IsEnemyFn>(0x00484D2D);
const auto kProtoFlag = reinterpret_cast<ProtoFlagFn>(0x0045EE02);
const auto kCivIdByName = reinterpret_cast<CivIdByNameFn>(0x0058E71F);
const auto kXmlAttribute = reinterpret_cast<XmlAttributeFn>(0x00598F37);
const auto kXmlText = reinterpret_cast<XmlTextFn>(0x00402733);

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

const char* GameField(std::uint32_t offset) {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  return game == nullptr ? nullptr : Field<const char*>(game, offset);
}
char* MainWorld() { return const_cast<char*>(GameField(0x13C)); }
const char* Database() { return GameField(0x140); }

std::int32_t ProtoId(const char* proto) { return proto == nullptr ? -1 : Field<std::int32_t>(proto, 8); }
const char* ProtoName(const char* proto) {
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name == nullptr ? "?" : name;
}
std::int32_t UnitId(const char* unit) { return Field<std::int32_t>(unit, 0x10); }
const char* UnitProto(const char* unit) { return Field<const char*>(unit, 0x5C); }
const char* UnitOwner(const char* unit) { return Field<const char*>(unit, 0x44); }
// A player's civ ID (0x4539D3): [[player+20h]] when [player+24h] > 0, else -1.
std::int32_t CivIdOf(const char* player) {
  return Field<std::int32_t>(player, 0x24) > 0 ? *Field<const std::int32_t*>(player, 0x20) : -1;
}

std::string Trim(const std::string& text) {
  const auto first = text.find_first_not_of(" \t\r\n");
  if (first == std::string::npos) {
    return {};
  }
  return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

std::string NarrowWide(const wchar_t* text) {
  std::string out;
  for (; text != nullptr && *text != L'\0'; ++text) {
    out += *text < 0x80 ? static_cast<char>(*text) : '?';
  }
  return Trim(out);
}

bool Attribute(const char* node, const char* name, std::string* out) {
  const void* value = nullptr;
  out->clear();
  if (node == nullptr || !kXmlAttribute(node, name, &value) || value == nullptr) {
    return false;
  }
  const char* text = kXmlText(value);
  *out = Trim(text == nullptr ? std::string() : std::string(text));
  return true;
}

bool ParseNumber(const std::string& text, double low, double high, double* out) {
  char* end = nullptr;
  const double value = std::strtod(text.c_str(), &end);
  if (text.empty() || *end != '\0' || !(value >= low) || !(value <= high)) {
    return false;
  }
  *out = value;
  return true;
}

bool g_log = false;
int g_logLines = 0;

void LogLine(const wchar_t* format, ...) {
  if (!g_log || g_logLines >= kMaxLogLines) {
    return;
  }
  if (++g_logLines == kMaxLogLines) {
    uhc::Log(L"damagePropagation: %d lines logged; no more", kMaxLogLines);
    return;
  }
  wchar_t text[512];
  va_list args;
  va_start(args, format);
  _vsnwprintf_s(text, _TRUNCATE, format, args);
  va_end(args);
  uhc::Log(L"%ls", text);
}

// --- The tags -------------------------------------------------------------------------------------------------

struct Line {
  std::string civ;          // empty: every civ
  std::int32_t civId = -1;  // resolved for the current data
  float share = 1.0f;
  float range = kDefaultRange;
  bool copy = false;
};

struct ProtoTag {
  std::vector<Line> lines;
  const char* table = nullptr;  // the proto array the civ IDs were resolved for
};

std::unordered_map<std::int32_t, ProtoTag> g_tags;  // by proto ID
float g_largestRange = kDefaultRange;

bool __cdecl ReadTag(void*, const char* node, char* proto) {
  const std::int32_t id = ProtoId(proto);
  Line line;
  Attribute(node, "civ", &line.civ);
  const std::string value = NarrowWide(*reinterpret_cast<const wchar_t* const*>(node + 0x14));
  double number = 0.0;
  if (!ParseNumber(value, 0.0, 1.0, &number)) {
    uhc::Log(L"damagePropagation: proto %d (%hs): <DamagePropagation%hs%hs%hs> \"%hs\" is not a share from 0 to 1; "
             L"ignored",
             id, ProtoName(proto), line.civ.empty() ? "" : " civ=\"", line.civ.c_str(), line.civ.empty() ? "" : "\"",
             value.c_str());
    return true;
  }
  line.share = static_cast<float>(number);
  std::string text;
  if (Attribute(node, "range", &text)) {
    if (!ParseNumber(text, 0.0, kMaxRange, &number)) {
      uhc::Log(L"damagePropagation: proto %d (%hs): range=\"%hs\" is not a distance from 0 to %g m; %g m is used", id,
               ProtoName(proto), text.c_str(), static_cast<double>(kMaxRange), static_cast<double>(kDefaultRange));
    } else {
      line.range = static_cast<float>(number);
    }
  }
  if (Attribute(node, "mode", &text)) {
    if (_stricmp(text.c_str(), "copy") == 0) {
      line.copy = true;
    } else if (_stricmp(text.c_str(), "split") != 0) {
      uhc::Log(L"damagePropagation: proto %d (%hs): mode=\"%hs\" is not split or copy; split is used", id,
               ProtoName(proto), text.c_str());
    }
  }
  g_largestRange = std::max(g_largestRange, line.range);
  const std::string who = line.civ.empty() ? std::string("every civ") : "civ " + line.civ;
  ProtoTag& tag = g_tags[id];
  tag.table = nullptr;
  for (Line& old : tag.lines) {
    if (_stricmp(old.civ.c_str(), line.civ.c_str()) == 0) {
      uhc::Log(L"damagePropagation: proto %d (%hs): a second line for %hs; it replaces the first", id,
               ProtoName(proto), who.c_str());
      old = line;
      return true;
    }
  }
  tag.lines.push_back(line);
  uhc::Log(L"damagePropagation: proto %d (%hs): %hs, %hs %g, range %g m", id, ProtoName(proto), who.c_str(),
           line.copy ? "copy" : "split", static_cast<double>(line.share), static_cast<double>(line.range));
  return true;
}

void ForgetOnDataLoad(char*) {
  g_tags.clear();
  g_largestRange = kDefaultRange;
}

// The line for this unit's owner, or null: none, S = 0, or a civ name the data does not have.
const Line* LineOf(const char* unit) {
  const char* proto = UnitProto(unit);
  const char* owner = UnitOwner(unit);
  if (proto == nullptr || owner == nullptr || g_tags.empty()) {
    return nullptr;
  }
  const auto found = g_tags.find(Field<std::int32_t>(proto, 4));
  if (found == g_tags.end()) {
    return nullptr;
  }
  ProtoTag& tag = found->second;
  const char* database = Database();
  if (database == nullptr) {
    return nullptr;
  }
  const char* table = Field<const char*>(database, kProtoTable);
  if (tag.table != table) {
    tag.table = table;
    for (Line& line : tag.lines) {
      line.civId = line.civ.empty() ? -1 : kCivIdByName(database, line.civ.c_str());
      if (!line.civ.empty() && line.civId < 0) {
        uhc::Log(L"damagePropagation: proto %d (%hs): civ=\"%hs\" names no civ; that line is ignored",
                 found->first, ProtoName(proto), line.civ.c_str());
      }
    }
  }
  const std::int32_t civ = CivIdOf(owner);
  const Line* any = nullptr;
  for (const Line& line : tag.lines) {
    if (line.civ.empty()) {
      any = &line;
    } else if (line.civId >= 0 && line.civId == civ) {
      return line.share > 0.0f ? &line : nullptr;
    }
  }
  return any != nullptr && any->share > 0.0f ? any : nullptr;
}

// --- Footprints and chains ------------------------------------------------------------------------------------

struct Box {
  float cx, cz;
  float ax[2][2];  // the two unit axes in x, z: [0] right (X radius), [1] forward (Z radius)
  float half[2];
};

Box BoxOf(const char* unit) {
  const char* proto = UnitProto(unit);
  Box box{};
  box.cx = Field<float>(unit, 0x14);
  box.cz = Field<float>(unit, 0x1C);
  box.half[0] = Field<float>(proto, 0x88);
  box.half[1] = Field<float>(proto, 0x8C);
  if (kProtoFlag(proto, kRotateFlag)) {
    const float rx = Field<float>(unit, 0x38), rz = Field<float>(unit, 0x40);
    const float fx = Field<float>(unit, 0x20), fz = Field<float>(unit, 0x28);
    const float rn = std::sqrt(rx * rx + rz * rz), fn = std::sqrt(fx * fx + fz * fz);
    if (rn > 1e-6f && fn > 1e-6f) {
      box.ax[0][0] = rx / rn;
      box.ax[0][1] = rz / rn;
      box.ax[1][0] = fx / fn;
      box.ax[1][1] = fz / fn;
      return box;
    }
  }
  box.ax[0][0] = 1.0f;
  box.ax[0][1] = 0.0f;
  box.ax[1][0] = 0.0f;
  box.ax[1][1] = 1.0f;
  return box;
}

// The separating-axis gap between two footprints, in metres (negative: they overlap).
float Gap(const Box& a, const Box& b) {
  float gap = -1e30f;
  const float dx = b.cx - a.cx, dz = b.cz - a.cz;
  for (const Box* owner : {&a, &b}) {
    for (int i = 0; i < 2; ++i) {
      const float nx = owner->ax[i][0], nz = owner->ax[i][1];
      const float d = std::fabs(dx * nx + dz * nz);
      float pa = 0.0f, pb = 0.0f;
      for (int k = 0; k < 2; ++k) {
        pa += std::fabs(a.ax[k][0] * nx + a.ax[k][1] * nz) * a.half[k];
        pb += std::fabs(b.ax[k][0] * nx + b.ax[k][1] * nz) * b.half[k];
      }
      gap = std::max(gap, d - pa - pb);
    }
  }
  return gap;
}

bool Alive(const char* unit) {
  return reinterpret_cast<bool(__thiscall*)(const char*)>(Field<void* const*>(unit, 0)[kAliveSlot / 4])(unit);
}

// A unit that can be a piece of a chain owned by `owner`: built, alive, HP > 0, that owner, tagged.
const Line* PieceLine(const char* unit, const char* owner) {
  if (unit == nullptr || UnitOwner(unit) != owner || Field<float>(unit, 0x64) <= 0.0f || !Alive(unit) ||
      !kIsBuilt(unit)) {
    return nullptr;
  }
  return LineOf(unit);
}

struct Chain {
  std::vector<std::int32_t> ids;  // ascending
  std::uint32_t built = 0;        // game time it was followed
};

std::unordered_map<std::int32_t, std::shared_ptr<Chain>> g_chainOf;
uhc::WorldRef g_world;
IdList g_found = {nullptr, 0, 0};

// Follows the chain from `start`; logs it (with `log`) when its size is not `previous`.
std::shared_ptr<Chain> Follow(char* world, char* start, std::uint32_t now, std::size_t previous) {
  auto chain = std::make_shared<Chain>();
  chain->built = now;
  const char* owner = UnitOwner(start);
  std::vector<char*> queue{start};
  std::vector<std::int32_t> seen{UnitId(start)};
  bool capped = false;
  for (std::size_t next = 0; next < queue.size(); ++next) {
    char* node = queue[next];
    const Line* nodeLine = LineOf(node);
    const Box nodeBox = BoxOf(node);
    const float reach =
        std::sqrt(nodeBox.half[0] * nodeBox.half[0] + nodeBox.half[1] * nodeBox.half[1]) + g_largestRange + 0.5f;
    const float point[3] = {nodeBox.cx, Field<float>(node, 0x18), nodeBox.cz};
    kUnitsNear(world, point, reach, 1, &g_found);
    for (std::int32_t i = 0; i < g_found.count; ++i) {
      const std::int32_t id = g_found.data[i];
      if (std::find(seen.begin(), seen.end(), id) != seen.end()) {
        continue;
      }
      char* other = kUnitById(world, id);
      const Line* otherLine = PieceLine(other, owner);
      if (otherLine == nullptr) {
        continue;
      }
      const float range = std::max(nodeLine == nullptr ? kDefaultRange : nodeLine->range, otherLine->range);
      if (Gap(nodeBox, BoxOf(other)) > range) {
        continue;
      }
      if (queue.size() == kMaxPieces) {
        capped = true;
        break;
      }
      seen.push_back(id);
      queue.push_back(other);
    }
  }
  chain->ids = seen;
  std::sort(chain->ids.begin(), chain->ids.end());
  for (const std::int32_t id : chain->ids) {
    g_chainOf[id] = chain;
  }
  if (capped) {
    uhc::Log(L"damagePropagation: unit %d: the chain has more than %u pieces; the rest are left out", UnitId(start),
             static_cast<unsigned>(kMaxPieces));
  }
  if (chain->ids.size() != previous) {
    LogLine(L"damagePropagation: chain of unit %d (%hs) at %u ms: %u pieces", UnitId(start),
            ProtoName(UnitProto(start)), now, static_cast<unsigned>(chain->ids.size()));
  }
  return chain;
}

// The chain of this unit, checked; followed again when a member changed or it is old.
std::shared_ptr<Chain> ChainOf(char* world, char* unit, std::uint32_t now) {
  if (world != g_world) {
    g_world = world;
    g_chainOf.clear();
  }
  const auto found = g_chainOf.find(UnitId(unit));
  std::size_t previous = 0;
  if (found != g_chainOf.end()) {
    previous = found->second->ids.size();
    std::shared_ptr<Chain> chain = found->second;
    bool good = now - chain->built <= kRefreshMs && now >= chain->built;
    const char* owner = UnitOwner(unit);
    for (std::size_t i = 0; good && i < chain->ids.size(); ++i) {
      good = PieceLine(kUnitById(world, chain->ids[i]), owner) != nullptr;
    }
    if (good) {
      return chain;
    }
  }
  return Follow(world, unit, now, previous);
}

// --- The hit --------------------------------------------------------------------------------------------------

bool g_busy = false;  // a shared hit is being dealt: hits inside it are not shared

// With `log`: the time the shared hits take, logged every 200 hits (the real time of the whole share, the stock
// TakeDamage calls included).
struct Timing {
  std::uint64_t ticks = 0;
  std::uint64_t pieces = 0;
  std::uint32_t hits = 0;
} g_timing;

uhc::TakeDamageArgs Scaled(const uhc::TakeDamageArgs& args, float weight) {
  uhc::TakeDamageArgs out = args;
  if (out.damage > 0.0f) {
    out.damage *= weight;
  } else {
    out.multiplier *= weight;
  }
  if (out.cap > 1e-6f) {
    out.cap *= weight;
  }
  return out;
}

bool OnHit(char* unit, const uhc::TakeDamageArgs& args, float* dealt) {
  if (g_busy || uhc::TakeDamageArgs::Flag(args.p8) || unit == nullptr) {
    return false;
  }
  char* world = MainWorld();
  const char* owner = UnitOwner(unit);
  if (world == nullptr || owner == nullptr || args.player < 0 || args.player >= Field<std::int32_t>(world, 0x5C)) {
    return false;
  }
  const char* attacker = Field<char* const*>(world, 0x58)[args.player];
  if (attacker == nullptr || !kIsEnemy(attacker, Field<std::int32_t>(owner, 0))) {
    return false;
  }
  const Line* line = PieceLine(unit, owner);
  if (line == nullptr) {
    return false;
  }
  const std::uint32_t now = Field<std::uint32_t>(world, kGameTime);
  const std::shared_ptr<Chain> chain = ChainOf(world, unit, now);
  const std::size_t n = chain->ids.size();
  if (n < 2) {
    return false;
  }
  const float s = line->share;
  const float hitWeight = line->copy ? 1.0f : (1.0f - s) + s / static_cast<float>(n);
  const float otherWeight = line->copy ? s : s / static_cast<float>(n);
  LARGE_INTEGER start{};
  if (g_log) {
    QueryPerformanceCounter(&start);
  }
  g_busy = true;
  g_uhcDmgPropSkipUnit = unit;
  float total = uhc::TakeDamageStock(unit, Scaled(args, hitWeight));
  g_uhcDmgPropSkipUnit = nullptr;
  const std::int32_t hitId = UnitId(unit);
  uhc::TakeDamageArgs others = Scaled(args, otherWeight);
  others.p8 = 1;
  others.p12 = -2;
  for (const std::int32_t id : chain->ids) {
    if (id == hitId) {
      continue;
    }
    char* piece = kUnitById(world, id);
    if (piece == nullptr || Field<float>(piece, 0x64) <= 0.0f || !Alive(piece)) {
      continue;  // died meanwhile (a kill observer's blast)
    }
    total += uhc::TakeDamageStock(piece, others);
  }
  g_busy = false;
  if (g_log) {
    LARGE_INTEGER end{}, frequency{};
    QueryPerformanceCounter(&end);
    QueryPerformanceFrequency(&frequency);
    g_timing.ticks += static_cast<std::uint64_t>(end.QuadPart - start.QuadPart);
    g_timing.pieces += n;
    if (++g_timing.hits == 200) {
      const double us = static_cast<double>(g_timing.ticks) * 1e6 / static_cast<double>(frequency.QuadPart);
      uhc::Log(L"damagePropagation: 200 shared hits took %.0f us in all, %.1f us a hit, %.2f us a piece (%.1f pieces "
               L"a hit)",
               us, us / 200.0, us / static_cast<double>(g_timing.pieces),
               static_cast<double>(g_timing.pieces) / 200.0);
      g_timing = {};
    }
  }
  LogLine(L"damagePropagation: unit %d (%hs) hit by player %d: %hs over %u pieces, %g to it and %g to each other, "
          L"%.1f dealt in all",
          hitId, ProtoName(UnitProto(unit)), args.player, line->copy ? "copied" : "split", static_cast<unsigned>(n),
          static_cast<double>(hitWeight), static_cast<double>(otherWeight), static_cast<double>(total));
  *dealt = total;
  return true;
}

}  // namespace

namespace uhc {

Outcome ApplyDamagePropagation(const Config& config) {
  const Config::Args* args = config.First("damagePropagation");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") != 0) {
      Log(L"damagePropagation: unknown option %hs (expected: [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
    g_log = true;
  }
  if (!VerifyAll("damagePropagation",
                 {&sites::kDamagePropagationLevelTest, &sites::kDamagePropagationLevelSkip, &sites::kUnitsNearPoint,
                  &sites::kUnitById, &sites::kIsBuilt, &sites::kPlayerIsEnemy, &sites::kProtoFlag,
                  &sites::kCivIdByName, &sites::kArrayResize, &sites::kXmlAttribute}) ||
      !AddProtoTagHandler("DamagePropagation", &ReadTag) || !OnDatabaseLoad(&ForgetOnDataLoad) ||
      !AddTakeDamageHandler(&OnHit) ||
      !WriteJmp(sites::kDamagePropagationLevelTest.va, reinterpret_cast<const void*>(&UhcDmgPropLevelHook),
                sites::kDamagePropagationLevelTest.size)) {
    return Outcome::kFailed;
  }
  Log(L"damagePropagation: the proto tag DamagePropagation shares the hits on connected buildings%ls",
      g_log ? L", chains and hits logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
