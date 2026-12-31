// increasingTrainBlocks [log]: a building trains a unit in blocks that grow by a step each time one is queued.
//
// Civ tag in civs.xml (read through civtags.h), beside the stock <blocktrain>:
//
//   <increasingblocktrain step="1" max="10" timediscount="2">
//     <building>Barracks</building>         <!-- proto name or abstract type -->
//     <unit>Musketeer</unit>
//   </increasingblocktrain>
//
// It stands on the game's own block training: the queue routine FUN_009CE2BE asks the block count 0x8D175D for the
// (building, unit) it queues; a count of 0 or more replaces the number queued, makes one Train action for the block
// (flag 14h), pays its cost for that number once and refunds the whole block on a cancel. The head of 0x8D175D is
// hooked; for a (building, unit) of a tag it answers from this key's count instead of the player's stock rows:
//  - the queue routine (return 0x9CE50D; EBP its action manager, so the building itself): the building's count,
//    capped by max and by the room left under the population cap (0x4581A1 minus 0x45805C and the queued
//    population [player+78h]), at least 1. Free queues (the routine's last argument) keep the stock count;
//  - the three panels that print the count on the train button and pass it to the button's rollover 0x70F25D as
//    its count, so the rollover's price is the block's (command panel 0x695CAE, EBX the building; native panel
//    0x9AD362 and trade route panel 0x9B7228, the building in their frame): the selected building's next block;
//  - the AI's planning (0x752DBA, a building proto only): the smallest next block among the player's buildings of
//    that proto;
//  - anything else (the subtype BlockTrainCount's own read): the stock answer.
// One count per building and unit, starting at 1. When a block of the unit is queued at the building (the Train
// enqueue's tail, trainqueue.h), the count grows by step (up to max); when a block is cancelled with its refund
// (trainqueue.h), it goes back one step (at least 1). The block's train points are
// time(N) = N x TrainPoints - timediscount x (N - 1), at least one unit's TrainPoints: written into the action at the
// enqueue's tail and, with liveBuildingWorkRate, given by its points filter.
// Demobilization: the stock Data subtype BlockTrainCount on a Player target (unittype the unit, unittype2 the
// building) sets the count of every building of that proto the player owns (the setter call 0x8D9033 is redirected,
// then the stock setter runs as before). relativity="Assign".
// Saved games: each building keeps its counts as saved markers (savedmarkers.h, stat 6Fh, word 0 'IB' << 16 | 1,
// word 1 the unit proto, word 2 the count), restored on load.
#include <windows.h>

#include <algorithm>
#include <climits>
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
#include "../trainqueue.h"
#include "../worldref.h"
#include "../worldtick.h"

extern "C" {
void UhcBlockCountHook();
void UhcBlockCountSetHook();
}

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;
constexpr std::uint32_t kCountHead = 0x008D175D;
constexpr std::uint32_t kSetCall = 0x008D9033;
constexpr std::size_t kProtoTable = 0x54;
constexpr std::size_t kTypeNames = 0x190;
constexpr std::int32_t kStock = INT_MIN;
constexpr int kMaxLogLines = 400;
constexpr std::int32_t kMaxBlock = 1000;
constexpr std::int32_t kStat = 0x6F;
constexpr std::uint32_t kWord = 0x49420001;  // 'IB' << 16 | 1

// Return addresses of the callers of 0x8D175D (sites BlockCount*Call).
constexpr std::uint32_t kFromQueue = 0x009CE50D;
constexpr std::uint32_t kFromPanel = 0x00695CAE;
constexpr std::uint32_t kFromNative = 0x009AD362;
constexpr std::uint32_t kFromTrade = 0x009B7228;
constexpr std::uint32_t kFromAi = 0x00752DBA;

using ProtoByNameFn = std::int32_t(__thiscall*)(const char* database, const char* name);
using NameBucketFn = std::int32_t(__thiscall*)(const void* table, const char* name);
using NameFindFn = bool(__thiscall*)(const void* table, const char* name, std::int32_t bucket, std::int32_t* id);
using ProtoIsTypeFn = bool(__thiscall*)(const char* proto, std::int32_t typeId);
using PlayerProtoFn = char*(__thiscall*)(const char* player, std::int32_t protoId);
using XmlAttributeFn = bool(__thiscall*)(const void* node, const char* name, const void** out);
using XmlTextFn = const char*(__thiscall*)(const void* text);
using UnitAliveFn = bool(__thiscall*)(const char* unit);
using PlayerIntFn = std::int32_t(__thiscall*)(const char* player);
using ProtoFlagFn = bool(__thiscall*)(const char* proto, std::int32_t flag);
using ActionFlagFn = bool(__thiscall*)(const char* action, std::int32_t flag);

const auto kProtoByName = reinterpret_cast<ProtoByNameFn>(0x005A2346);
const auto kNameBucket = reinterpret_cast<NameBucketFn>(0x0058E685);
const auto kNameFind = reinterpret_cast<NameFindFn>(0x0040295B);
const auto kProtoIsType = reinterpret_cast<ProtoIsTypeFn>(0x0044D7FA);
const auto kPlayerProto = reinterpret_cast<PlayerProtoFn>(0x0045311B);
const auto kXmlAttribute = reinterpret_cast<XmlAttributeFn>(0x00598F37);
const auto kXmlText = reinterpret_cast<XmlTextFn>(0x00402733);
const auto kPopUsed = reinterpret_cast<PlayerIntFn>(0x0045805C);
const auto kPopCap = reinterpret_cast<PlayerIntFn>(0x004581A1);
const auto kProtoFlag = reinterpret_cast<ProtoFlagFn>(0x0045EE02);
const auto kActionFlag = reinterpret_cast<ActionFlagFn>(0x00485D2C);

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

const char* Game() { return *reinterpret_cast<const char* const*>(kGameGlobal); }
const char* MainWorld() {
  const char* game = Game();
  return game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
}
const char* Database() {
  const char* game = Game();
  return game == nullptr ? nullptr : Field<const char*>(game, 0x140);
}

bool IsAlive(const char* unit) { return (*reinterpret_cast<UnitAliveFn const* const*>(unit))[0xA4 / 4](unit); }
bool IsDead(const char* unit) {
  const auto* bits = Field<const std::uint8_t*>(unit, 4);
  return bits != nullptr && Field<std::uint32_t>(unit, 8) > 11 && (bits[1] & 0x08) != 0;
}
std::int32_t UnitId(const char* unit) { return Field<std::int32_t>(unit, 0x10); }
const char* ProtoName(const char* proto) {
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name == nullptr ? "?" : name;
}

char* UnitByIdFast(const char* world, std::int32_t id) {
  if (world == nullptr || id < 0 || (id & 0x3FFFF) >= Field<std::int32_t>(world, 0x10)) {
    return nullptr;
  }
  char* unit = Field<char* const*>(world, 0x0C)[id & 0x3FFFF];
  return unit != nullptr && Field<std::int32_t>(unit, 0x10) == id ? unit : nullptr;
}

std::string Trim(const std::string& text) {
  const auto first = text.find_first_not_of(" \t\r\n");
  return first == std::string::npos ? std::string()
                                    : text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

std::string NarrowWide(const wchar_t* text) {
  std::string out;
  for (; text != nullptr && *text != L'\0'; ++text) {
    out += *text < 0x80 ? static_cast<char>(*text) : '?';
  }
  return Trim(out);
}

bool SameNameI(const char* name, const wchar_t* tag) {
  if (tag == nullptr) {
    return false;
  }
  for (;; ++name, ++tag) {
    const wchar_t a = static_cast<wchar_t>(*name >= 'A' && *name <= 'Z' ? *name + 32 : *name);
    const wchar_t b = *tag >= L'A' && *tag <= L'Z' ? *tag + 32 : *tag;
    if (a != b) {
      return false;
    }
    if (a == 0) {
      return true;
    }
  }
}

bool SameAsciiI(const std::string& a, const char* b) {
  std::size_t i = 0;
  for (; i < a.size() && b[i] != '\0'; ++i) {
    const char ca = (a[i] >= 'A' && a[i] <= 'Z') ? static_cast<char>(a[i] + 32) : a[i];
    const char cb = (b[i] >= 'A' && b[i] <= 'Z') ? static_cast<char>(b[i] + 32) : b[i];
    if (ca != cb) {
      return false;
    }
  }
  return i == a.size() && b[i] == '\0';
}

const wchar_t* NodeName(const char* node) {
  if (node == nullptr) {
    return nullptr;
  }
  const std::int32_t index = Field<std::int32_t>(node, 0x18);
  const char* names = Field<const char*>(node, 0x04);
  if (index < 0 || names == nullptr || index >= Field<std::int32_t>(names, 0x1C)) {
    return nullptr;
  }
  return Field<const wchar_t* const*>(names, 0x18)[index];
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

bool g_log = false;
int g_logLines = 0;

void LogLine(const wchar_t* format, ...) {
  if (!g_log || g_logLines >= kMaxLogLines) {
    return;
  }
  if (++g_logLines == kMaxLogLines) {
    uhc::Log(L"increasingTrainBlocks: %d lines logged; no more", kMaxLogLines);
    return;
  }
  wchar_t text[512];
  va_list args;
  va_start(args, format);
  _vsnwprintf_s(text, _TRUNCATE, format, args);
  va_end(args);
  uhc::Log(L"%ls", text);
}

// --- Tags ----------------------------------------------------------------------------------------------------------

struct Tag {
  const char* civPtr = nullptr;
  std::int32_t civId = -1;
  std::string buildingName;
  std::string unitName;
  std::int32_t step = 1;
  std::int32_t max = 0;  // 0: no maximum
  float discount = 0.0f;
  bool valid = false;
  std::int32_t buildingType = -1;  // proto ID or abstract type ID
  std::int32_t unit = -1;
};

std::vector<Tag> g_tags;
std::set<std::int32_t> g_tagCivs;
const char* g_resolvedTable = nullptr;

bool ReadInt(const char* node, const char* name, std::int32_t* out, std::int32_t lo, std::int32_t hi,
             std::int32_t civId) {
  std::string text;
  if (!Attribute(node, name, &text) || text.empty()) {
    return false;
  }
  char* end = nullptr;
  const long value = std::strtol(text.c_str(), &end, 10);
  if (end == text.c_str() || *end != '\0' || value < lo || value > hi) {
    uhc::Log(L"increasingTrainBlocks: civ %d: %hs=\"%hs\" is not a number from %d to %d; ignored", civId, name,
             text.c_str(), lo, hi);
    return false;
  }
  *out = static_cast<std::int32_t>(value);
  return true;
}

void ReadTag(const char* civ, std::int32_t civId, const char* node, const wchar_t*) {
  g_tags.erase(std::remove_if(g_tags.begin(), g_tags.end(),
                              [civ, civId](const Tag& t) { return t.civId == civId && t.civPtr != civ; }),
               g_tags.end());
  g_resolvedTable = nullptr;
  Tag tag;
  tag.civPtr = civ;
  tag.civId = civId;
  ReadInt(node, "step", &tag.step, 1, kMaxBlock, civId);
  ReadInt(node, "max", &tag.max, 0, kMaxBlock, civId);
  std::string text;
  if (Attribute(node, "timediscount", &text) && !text.empty()) {
    char* end = nullptr;
    const double value = std::strtod(text.c_str(), &end);
    if (end == text.c_str() || *end != '\0' || value < 0.0 || value > 100000.0) {
      uhc::Log(L"increasingTrainBlocks: civ %d: timediscount=\"%hs\" is not a number of seconds; ignored", civId,
               text.c_str());
    } else {
      tag.discount = static_cast<float>(value);
    }
  }
  const std::int32_t count = Field<std::int32_t>(node, 0x0C);
  const char* const* children = Field<const char* const*>(node, 0x08);
  for (std::int32_t i = 0; children != nullptr && i < count; ++i) {
    const wchar_t* name = NodeName(children[i]);
    if (SameNameI("building", name)) {
      tag.buildingName = NarrowWide(Field<const wchar_t*>(children[i], 0x14));
    } else if (SameNameI("unit", name)) {
      tag.unitName = NarrowWide(Field<const wchar_t*>(children[i], 0x14));
    }
  }
  if (tag.buildingName.empty() || tag.unitName.empty()) {
    uhc::Log(L"increasingTrainBlocks: civ %d: <IncreasingBlockTrain> needs <building> and <unit>; ignored", civId);
    return;
  }
  g_tags.push_back(std::move(tag));
}

void ResolveTags() {
  const char* db = Database();
  const char* table = db == nullptr ? nullptr : Field<const char*>(db, kProtoTable);
  if (table == nullptr || table == g_resolvedTable) {
    return;
  }
  g_resolvedTable = table;
  g_tagCivs.clear();
  for (std::size_t i = 0; i < g_tags.size(); ++i) {
    Tag& tag = g_tags[i];
    tag.valid = false;
    std::int32_t id = -1;
    const char* names = db + kTypeNames;
    if (!kNameFind(names, tag.buildingName.c_str(), kNameBucket(names, tag.buildingName.c_str()), &id)) {
      id = -1;
    }
    tag.buildingType = id;
    tag.unit = kProtoByName(db, tag.unitName.c_str());
    if (tag.buildingType < 0 || tag.unit < 0) {
      uhc::Log(L"increasingTrainBlocks: civ %d: unknown %hs \"%hs\"; ignored", tag.civId,
               tag.buildingType < 0 ? "building" : "unit",
               tag.buildingType < 0 ? tag.buildingName.c_str() : tag.unitName.c_str());
      continue;
    }
    tag.valid = true;
    g_tagCivs.insert(tag.civId);
    LogLine(L"increasingTrainBlocks: civ %d: %hs at %hs, step %d, max %d, timediscount %.2f", tag.civId,
            tag.unitName.c_str(), tag.buildingName.c_str(), tag.step, tag.max, static_cast<double>(tag.discount));
  }
}

bool PlayerHasCiv(const char* player, std::int32_t civId) {
  const std::int32_t count = Field<std::int32_t>(player, 0x24);
  const std::int32_t* civs = Field<const std::int32_t*>(player, 0x20);
  for (std::int32_t i = 0; civs != nullptr && i < count; ++i) {
    if (civs[i] == civId) {
      return true;
    }
  }
  return false;
}

bool PlayerHasAnyTagCiv(const char* player) {
  if (player == nullptr || g_tagCivs.empty()) {
    return false;
  }
  const std::int32_t count = Field<std::int32_t>(player, 0x24);
  const std::int32_t* civs = Field<const std::int32_t*>(player, 0x20);
  for (std::int32_t i = 0; civs != nullptr && i < count; ++i) {
    if (g_tagCivs.count(civs[i]) != 0) {
      return true;
    }
  }
  return false;
}

bool BuildingMatches(const char* proto, const Tag& tag) {
  return proto != nullptr && (Field<std::int32_t>(proto, 4) == tag.buildingType ||
                              Field<std::int32_t>(proto, 8) == tag.buildingType ||
                              kProtoIsType(proto, tag.buildingType));
}

// The first valid tag of the player's civs for this building proto and unit, or nullptr.
const Tag* FindTag(const char* player, const char* buildingProto, std::int32_t unit) {
  if (player == nullptr || buildingProto == nullptr) {
    return nullptr;
  }
  ResolveTags();
  if (!PlayerHasAnyTagCiv(player)) {
    return nullptr;
  }
  for (const Tag& tag : g_tags) {
    if (tag.valid && tag.unit == unit && PlayerHasCiv(player, tag.civId) && BuildingMatches(buildingProto, tag)) {
      return &tag;
    }
  }
  return nullptr;
}

// --- Counts per building ------------------------------------------------------------------------------------------

std::map<std::int32_t, std::map<std::int32_t, std::int32_t>> g_counts;  // building ID -> unit -> next block
std::set<std::int32_t> g_dirty;                                         // buildings whose markers are stale
uhc::WorldRef g_world;
std::uint32_t g_lastTime = 0;
std::uint32_t g_lastStep = 0;

std::int32_t CountOf(std::int32_t building, std::int32_t unit) {
  const auto b = g_counts.find(building);
  if (b == g_counts.end()) {
    return 1;
  }
  const auto u = b->second.find(unit);
  return u == b->second.end() ? 1 : u->second;
}

void SetCount(std::int32_t building, std::int32_t unit, std::int32_t count) {
  g_counts[building][unit] = std::clamp(count, 1, kMaxBlock);
  g_dirty.insert(building);
}

void LoadMarkers(const char* world) {
  g_counts.clear();
  g_dirty.clear();
  const std::int32_t count = Field<std::int32_t>(world, 0x10);
  char* const* table = Field<char* const*>(world, 0x0C);
  int loaded = 0;
  for (std::int32_t i = 0; table != nullptr && i < count; ++i) {
    char* unit = table[i];
    if (unit == nullptr) {
      continue;
    }
    uhc::markers::ForEach(unit, kStat, [unit, &loaded](char* marker) {
      if (uhc::markers::Word(marker, 0) == kWord) {
        g_counts[UnitId(unit)][static_cast<std::int32_t>(uhc::markers::Word(marker, 1))] =
            std::clamp(static_cast<std::int32_t>(uhc::markers::Word(marker, 2)), 1, kMaxBlock);
        ++loaded;
      }
      return true;
    });
  }
  if (loaded > 0) {
    LogLine(L"increasingTrainBlocks: %d block count(s) restored from saved markers", loaded);
  }
}

void SyncWorld(const char* world) {
  if (world == nullptr) {
    return;
  }
  const std::uint32_t gameTime = Field<std::uint32_t>(world, 0x108);
  const std::uint32_t step = Field<std::uint32_t>(world, 0xF8);
  if (world != g_world || gameTime < g_lastTime || step < g_lastStep) {
    g_world = world;
    g_lastTime = gameTime;
    g_lastStep = step;
    LoadMarkers(world);
    return;
  }
  g_lastTime = gameTime;
  g_lastStep = step;
}

void WriteBuilding(const char* world, std::int32_t id) {
  char* unit = UnitByIdFast(world, id);
  if (unit == nullptr || !IsAlive(unit) || IsDead(unit)) {
    g_counts.erase(id);
    return;
  }
  uhc::markers::ForEach(unit, kStat, [](char* marker) {
    if (uhc::markers::Word(marker, 0) == kWord) {
      uhc::markers::Free(marker);
    }
    return true;
  });
  const auto b = g_counts.find(id);
  if (b == g_counts.end()) {
    return;
  }
  for (const auto& [proto, count] : b->second) {
    if (count <= 1) {
      continue;  // 1 is the default: nothing to keep
    }
    if (char* marker = uhc::markers::Take(unit, kStat)) {
      uhc::markers::Word(marker, 0) = kWord;
      uhc::markers::Word(marker, 1) = static_cast<std::uint32_t>(proto);
      uhc::markers::Word(marker, 2) = static_cast<std::uint32_t>(count);
      uhc::markers::Word(marker, 3) = 0;
    }
  }
}

void OnWorldTick(char* world, std::int32_t) {
  if (world == nullptr || g_tags.empty()) {
    return;
  }
  SyncWorld(world);
  if (g_dirty.empty()) {
    return;
  }
  for (const std::int32_t id : g_dirty) {
    WriteBuilding(world, id);
  }
  g_dirty.clear();
}

// The next block of `unit` at `building`, capped by the tag's max and by the room under the population cap.
std::int32_t NextBlock(const char* player, const char* building, const Tag& tag, bool log) {
  std::int32_t n = CountOf(UnitId(building), tag.unit);
  if (tag.max > 0 && n > tag.max) {
    n = tag.max;
  }
  const char* proto = kPlayerProto(player, tag.unit);
  const std::int32_t pop = proto == nullptr ? 0 : Field<std::int32_t>(proto, 0xD8);
  if (pop > 0 && !kProtoFlag(proto, 0xA3) && !kProtoFlag(proto, 0x9F)) {
    const std::int32_t room = kPopCap(player) - kPopUsed(player) - Field<std::int32_t>(player, 0x78);
    const std::int32_t fit = room / pop;
    if (fit < n) {
      if (log) {
        LogLine(L"increasingTrainBlocks: p%d %d: a block of %d %hs does not fit (room %d): %d", Field<std::int32_t>(player, 0),
                UnitId(building), n, ProtoName(proto), room, std::max(1, fit));
      }
      n = std::max(1, fit);
    }
  }
  return n;
}

float BlockPoints(float unitPoints, std::int32_t n, float discount) {
  const float points = unitPoints * static_cast<float>(n) - discount * static_cast<float>(n - 1);
  return points < unitPoints ? unitPoints : points;
}

// A Train action that is one of this key's blocks: flag 14h, not free, at a building of a tag for its unit.
const Tag* BlockTag(const char* action, const char** building, const char** player) {
  if (action == nullptr || g_tags.empty() || !kActionFlag(action, 0x14) || kActionFlag(action, 0x15) ||
      Field<std::int32_t>(action, 0x74) <= 0) {
    return nullptr;
  }
  const char* trainer = Field<const char*>(action, 0x10);
  const char* owner = trainer == nullptr ? nullptr : Field<const char*>(trainer, 0x44);
  const std::int32_t* entries = Field<const std::int32_t*>(action, 0x70);
  if (owner == nullptr || entries == nullptr) {
    return nullptr;
  }
  *building = trainer;
  *player = owner;
  return FindTag(owner, Field<const char*>(trainer, 0x5C), entries[0]);
}

void OnEnqueued(char* action, char* player, std::int32_t added) {
  if (added <= 0 || g_tags.empty()) {
    return;
  }
  const char* building = nullptr;
  const char* owner = nullptr;
  const Tag* tag = BlockTag(action, &building, &owner);
  const char* world = MainWorld();
  if (tag == nullptr || world == nullptr) {
    return;
  }
  SyncWorld(world);
  const std::int32_t n = Field<std::int32_t>(action, 0x74);
  const std::int32_t id = UnitId(building);
  const std::int32_t before = CountOf(id, tag->unit);
  std::int32_t next = before + tag->step;
  if (tag->max > 0 && next > tag->max) {
    next = tag->max;
  }
  SetCount(id, tag->unit, next);
  // Stock gave the action one unit's points (0x9EB1A5); a block of N takes N of them less the discount.
  const float unitPoints = Field<float>(action, 0x64);
  const float points = BlockPoints(unitPoints, n, tag->discount);
  *reinterpret_cast<float*>(action + 0x64) = points;
  LogLine(L"increasingTrainBlocks: p%d %hs %d queued a block of %d %hs: %.1f train points (%.1f each), next block %d",
          Field<std::int32_t>(player, 0), ProtoName(Field<const char*>(building, 0x5C)), id, n,
          tag->unitName.c_str(), static_cast<double>(points), static_cast<double>(unitPoints), next);
}

void OnActionCancelled(char* action) {
  const char* building = nullptr;
  const char* owner = nullptr;
  const Tag* tag = BlockTag(action, &building, &owner);
  const char* world = MainWorld();
  if (tag == nullptr || world == nullptr) {
    return;
  }
  SyncWorld(world);
  const std::int32_t id = UnitId(building);
  const std::int32_t before = CountOf(id, tag->unit);
  SetCount(id, tag->unit, before - tag->step);
  LogLine(L"increasingTrainBlocks: p%d %d: a block of %d %hs is cancelled: next block %d (was %d)",
          Field<std::int32_t>(owner, 0), id, Field<std::int32_t>(action, 0x74), tag->unitName.c_str(),
          CountOf(id, tag->unit), before);
}

float PointsFilter(const char* action, float points) {
  const char* building = nullptr;
  const char* owner = nullptr;
  const Tag* tag = BlockTag(action, &building, &owner);
  return tag == nullptr ? points : BlockPoints(points, Field<std::int32_t>(action, 0x74), tag->discount);
}

}  // namespace

// The head of 0x8D175D: `ret` is the caller's return address, `ebxReg` / `ebpReg` its registers, `esp` the stack at
// the head (the return address, then the two arguments). kStock lets the stock function answer.
extern "C" std::int32_t __stdcall UhcIbtBlockCount(const char* player, std::int32_t buildingProto, std::int32_t unit,
                                                   std::uint32_t ret, const char* ebxReg, const char* ebpReg,
                                                   const char* esp) {
  if (g_tags.empty() || player == nullptr) {
    return kStock;
  }
  // The enqueue (0x9EAC35) pays for a block only inside its test of the population, so it refuses every block of a unit
  // that takes none ([proto+D8h] is 0): such a unit is trained one by one.
  if (const char* trained = kPlayerProto(player, unit); trained != nullptr && Field<std::int32_t>(trained, 0xD8) <= 0) {
    return kStock;
  }
  const char* building = nullptr;
  switch (ret) {
    case kFromQueue:
      if (Field<std::uint8_t>(esp, 0x4C) != 0) {
        return kStock;  // a free queue: the stock count
      }
      building = ebpReg == nullptr ? nullptr : Field<const char*>(ebpReg, 4);
      break;
    case kFromPanel:
      building = ebxReg;
      break;
    case kFromNative:
    case kFromTrade:
      building = Field<const char*>(esp, 0x20);
      break;
    case kFromAi: {
      const char* world = MainWorld();
      const char* proto = kPlayerProto(player, buildingProto);
      const Tag* tag = FindTag(player, proto, unit);
      if (tag == nullptr || world == nullptr) {
        return kStock;
      }
      SyncWorld(world);
      std::int32_t best = INT_MAX;
      const std::int32_t count = Field<std::int32_t>(world, 0x10);
      char* const* table = Field<char* const*>(world, 0x0C);
      for (std::int32_t i = 0; table != nullptr && i < count; ++i) {
        const char* u = table[i];
        if (u != nullptr && Field<const char*>(u, 0x44) == player && Field<const char*>(u, 0x5C) == proto &&
            IsAlive(u) && !IsDead(u)) {
          best = std::min(best, NextBlock(player, u, *tag, false));
        }
      }
      return best == INT_MAX ? 1 : best;
    }
    default:
      return kStock;
  }
  if (building == nullptr || Field<const char*>(building, 0x44) != player) {
    return kStock;
  }
  const Tag* tag = FindTag(player, Field<const char*>(building, 0x5C), unit);
  if (tag == nullptr) {
    return kStock;
  }
  if (const char* world = MainWorld()) {
    SyncWorld(world);
  }
  const std::int32_t n = NextBlock(player, building, *tag, ret == kFromQueue);
  if (ret == kFromQueue) {
    LogLine(L"increasingTrainBlocks: p%d %d queues %hs: block of %d", Field<std::int32_t>(player, 0),
            UnitId(building), tag->unitName.c_str(), n);
  }
  return n;
}

// The subtype BlockTrainCount's call of the setter (0x8D9033): every building of that proto the player owns takes
// the count. The stock setter runs after it, as before.
extern "C" void __stdcall UhcIbtSetBlockCount(const char* player, std::int32_t buildingProto, std::int32_t unit,
                                              std::int32_t count) {
  const char* world = MainWorld();
  if (g_tags.empty() || player == nullptr || world == nullptr) {
    return;
  }
  const char* proto = kPlayerProto(player, buildingProto);
  const Tag* tag = FindTag(player, proto, unit);
  if (tag == nullptr) {
    return;
  }
  SyncWorld(world);
  int buildings = 0;
  const std::int32_t total = Field<std::int32_t>(world, 0x10);
  char* const* table = Field<char* const*>(world, 0x0C);
  for (std::int32_t i = 0; table != nullptr && i < total; ++i) {
    const char* u = table[i];
    const char* uProto = u == nullptr ? nullptr : Field<const char*>(u, 0x5C);
    if (uProto != nullptr && Field<const char*>(u, 0x44) == player && Field<std::int32_t>(uProto, 8) == buildingProto) {
      SetCount(UnitId(u), unit, count);
      ++buildings;
    }
  }
  LogLine(L"increasingTrainBlocks: p%d BlockTrainCount %d for %hs at %d building(s) of %hs",
          Field<std::int32_t>(player, 0), std::max(1, count), tag->unitName.c_str(), buildings, ProtoName(proto));
}

namespace uhc {

Outcome ApplyIncreasingTrainBlocks(const Config& config) {
  const Config::Args* args = config.First("increasingTrainBlocks");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  g_log = false;
  g_logLines = 0;
  for (const std::string& arg : *args) {
    if (SameAsciiI(arg, "log")) {
      g_log = true;
    } else {
      Log(L"increasingTrainBlocks: ignoring unknown option \"%hs\"", arg.c_str());
    }
  }
  if (!VerifyAll("increasingTrainBlocks",
                 {&sites::kBlockCountHead, &sites::kBlockCountQueueCall, &sites::kBlockCountPanelCall,
                  &sites::kBlockCountNativeCall, &sites::kBlockCountTradeCall, &sites::kBlockCountAiCall,
                  &sites::kBlockCountSetCall, &sites::kBlockCountSetter, &sites::kActionFlag,
                  &sites::kPlayerPopHead, &sites::kPlayerPopCapHead, &sites::kProtoFlag, &sites::kPlayerProtoEntry,
                  &sites::kProtoByName, &sites::kIsA})) {
    return Outcome::kFailed;
  }
  if (!AddCivTagNodeHandler("IncreasingBlockTrain", ReadTag) || !AddWorldTick(OnWorldTick) ||
      !AddTrainEnqueueObserver("increasingTrainBlocks", OnEnqueued) ||
      !AddTrainActionCancelObserver("increasingTrainBlocks", OnActionCancelled)) {
    return Outcome::kFailed;
  }
  AddTrainPointsFilter(PointsFilter);
  if (!WriteJmp(kCountHead, reinterpret_cast<const void*>(&UhcBlockCountHook), 5) ||
      !WriteCall(kSetCall, reinterpret_cast<const void*>(&UhcBlockCountSetHook))) {
    return Outcome::kFailed;
  }
  Log(L"increasingTrainBlocks: applied%ls", g_log ? L" (log)" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
