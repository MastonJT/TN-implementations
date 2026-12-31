// roundRobinTrain [log]: a building trains a civ-defined cycle of units in place of one unit.
//
// Civ tag in civs.xml (read through civtags.h):
//
//   <roundrobinblocktrain tech="X">
//     <building>TownCenter</building>           <!-- proto name or abstract type, e.g. AbstractTownCenter -->
//     <multipleblockunit>Settler</multipleblockunit>
//     <units>
//       <unit count="4">Settler</unit>
//       <unit>LineInfantry</unit>            <!-- or free="true": free, with the unit before it -->
//     </units>
//   </roundrobinblocktrain>
//
// The unit is decided when it is queued. The Train enqueue's tail (trainqueue.h) gives each new entry of the
// multipleblockunit, at a matching building of a player whose civ has the tag and whose tech is active, the next
// place of the cycle, and writes the cycle's unit into the entry (+0). The queue then shows that unit, and that unit
// is what the stock spawn creates. The entry keeps the multipleblockunit's cost record (+8), so a cancel refunds what
// was paid; the action keeps its train points (+64h, the first entry's, set before the tail; with
// liveBuildingWorkRate, its refresh asks this key's points filter). The queued population ([player+78h]) and the AI's
// count of queued units (0x86A932 / 0x86A94C, entry +10h) move from the multipleblockunit to the new unit.
//
// Rules:
// - One cycle per player and tag, shared by all his matching buildings; it advances when a unit is queued.
// - A cancel gives the place back: the cancelled entry leaves the cycle, every later queued entry of the same cycle
//   moves up one place (its unit is rewritten), and the next unit queued takes the last place. So what was trained
//   plus what is queued always reads as the cycle from its start. The same for a whole block cancelled, and for
//   queued entries lost with their building.
// - Last researched wins: of several tags for the same building and unit with active techs, the one whose tech was
//   researched last (hooks on tech activation 0x94CF27 and unresearch 0x94CDB3; else the tech's research time) wins;
//   a tag with a tech beats one without. A tech lost, or another tag taking over, restarts the cycle from its first
//   unit. Entries already queued keep their units.
// - free="true": those units take no place in the queue. They spawn, free, with the unit of the place before them
//   (the head of FUN_009EA5F8, which every finished entry passes through). They get a gather point order of their
//   own (0x9C9147): the stock order picks the economy or military gather point from the first unit of its list, so
//   a free Line Infantry goes to the military point and the Settler with it to the economy one.
// - Population: a replacement with more population than the multipleblockunit spawns anyway, as the stock army blocks.
// - The queue panels (0x4BC7A3 the selected building, 0x69D6CE the training panel): a Train action whose entries hold
//   several units (a Shift batch or a block across a cycle step) is shown as one item per run of the same unit.
// - Saved games: the research order, the cursors and every queued cycle entry (building, Train action ordinal, entry
//   index, place) are saved markers (savedmarkers.h, stat 6Eh) on one living carrier unit, restored on load.
#include <windows.h>

#include <algorithm>
#include <cmath>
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
void UhcRoundRobinSpawnHook();
void UhcRoundRobinTechActivateHook();
void UhcRoundRobinTechUnresearchHook();
void UhcRoundRobinQueueBarHook();
void UhcRoundRobinTrainPanelHook();
}

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // +13Ch world, +140h database
constexpr std::uint32_t kSpawnHead = 0x009EA5F8;
constexpr std::uint32_t kTechActivateHead = 0x0094CF27;
constexpr std::uint32_t kTechUnresearchHead = 0x0094CDB3;
constexpr std::uint32_t kQueueBarCall = 0x0069D6CE;
constexpr std::uint32_t kTrainPanelCall = 0x004BC7A3;

constexpr std::size_t kProtoTable = 0x54;   // database: proto array (new per data load)
constexpr std::size_t kTypeNames = 0x190;   // database: unit type name table
constexpr int kPlayers = 16;
constexpr int kMaxCount = 100;
constexpr int kMaxSteps = 512;
constexpr int kMaxLogLines = 500;
constexpr std::uint32_t kEpochMask = 0xFFF;
constexpr std::int32_t kEntrySize = 0x14;
constexpr std::uint8_t kTrainAction = 0x0D;
constexpr std::int32_t kForceBaseTrainPoints = 0x9E;  // unit flag YPForceTrainAtBaseTrainPoints

// Saved markers (savedmarkers.h, stat 6Eh): word 0 = 'RR' << 16 | (player << 8) | kind.
constexpr std::int32_t kStat = 0x6E;
constexpr std::uint32_t kTagMagic = 0x52520000;
constexpr std::uint32_t kTagMask = 0xFFFF0000;
constexpr std::uint32_t kKindTechSeq = 1;  // w1 techId, w2 seq
constexpr std::uint32_t kKindCursor = 2;   // w1 tagIdx | epoch << 16, w2 next, w3 token
constexpr std::uint32_t kKindPending = 3;  // w1 building, w2 tag << 20 | ordinal << 10 | entry, w3 epoch << 20 | seq

struct IdList {
  std::int32_t* data;
  std::int32_t count;
  std::int32_t capacity;
};

struct QueueItem {
  std::int32_t protoId;     // +00h
  std::int32_t playerId;    // +04h
  std::int32_t actionType;  // +08h (0x0D = Train)
  std::int32_t actionId;    // +0Ch
  std::int32_t subIndex;    // +10h (-1 for Train)
  std::int32_t count;       // +14h
  float progress;           // +18h
};
static_assert(sizeof(QueueItem) == 0x1C, "QueueItem must be 0x1C bytes");

struct QueueArray {
  QueueItem* data;
  std::int32_t count;
  std::int32_t capacity;
};

using ProtoByNameFn = std::int32_t(__thiscall*)(const char* database, const char* name);
using ProtoByIdFn = const char*(__thiscall*)(const char* database, std::int32_t id);
using TechByNameFn = std::int32_t(__thiscall*)(const char* database, const char* name);
using TechActiveFn = bool(__thiscall*)(const char* techTree, std::int32_t playerId, std::int32_t techId);
using TechNodeGetFn = const char*(__thiscall*)(const char* playerTechTree, std::int32_t techId);
using NameBucketFn = std::int32_t(__thiscall*)(const void* table, const char* name);
using NameFindFn = bool(__thiscall*)(const void* table, const char* name, std::int32_t bucket, std::int32_t* id);
using ProtoIsTypeFn = bool(__thiscall*)(const char* proto, std::int32_t typeId);
using UnitIsTypeFn = bool(__thiscall*)(const char* unit, std::int32_t typeId);
using UnitFlagFn = bool(__thiscall*)(const char* unit, std::int32_t flag);
using PlayerProtoFn = char*(__thiscall*)(const char* player, std::int32_t protoId);
using XmlAttributeFn = bool(__thiscall*)(const void* node, const char* name, const void** out);
using XmlTextFn = const char*(__thiscall*)(const void* text);
using UnitByIdFn = char*(__thiscall*)(const char* world, std::int32_t id);
using UnitAliveFn = bool(__thiscall*)(const char* unit);
using CreateUnitFn = char*(__thiscall*)(char* world, std::int32_t protoId, std::int32_t playerId,
                                        const float* position, const float* forward, std::int32_t a5,
                                        std::int32_t a6, std::int32_t a7, std::int32_t a8);
using PlaceUnitFn = bool(__thiscall*)(char* unit, char* trainer, const float* zeroVec, std::int32_t a3,
                                      std::int32_t a4, std::int32_t a5, std::int32_t a6, std::int32_t handle,
                                      std::int32_t a8, std::int32_t a9, std::int32_t a10, std::int32_t a11);
using DestroyUnitFn = void(__thiscall*)(char* world, std::int32_t unitId, std::int32_t a2, std::int32_t a3);
using RefundCostFn = void(__thiscall*)(char* player, const void* cost);
using CostTotalFn = float(__thiscall*)(const void* cost);
using AiRefundFn = void(__thiscall*)(char* ai, float total);
using UnitStanceFn = void(__thiscall*)(char* actionMgr, std::uint8_t stance);
using UnitBirthFn = void(__thiscall*)(char* unit, std::int32_t a1, std::int32_t a2, std::int32_t a3, std::int32_t a4,
                                      std::int32_t a5, std::int32_t a6, std::int32_t a7, std::int32_t a8);
using ActionOrderIdFn = std::int32_t(__thiscall*)(const char* action);
using TrainNotifyFn = void(__thiscall*)(char* player, std::int32_t trainerId, std::int32_t orderId, const char* action,
                                        std::int32_t eventType, std::int32_t createdId, float f);
using IdAppendFn = std::int32_t(__thiscall*)(IdList* list, const std::int32_t* id);
// The Train action's gather point order (0x9C9147, also partisans.cpp): reads the action's +0Ch handle and +10h
// trainer; picks the economy or military gather point from the first unit of the list (AbstractVillager or not).
using GatherOrderFn = void(__thiscall*)(char* action, IdList* units, char together);
using QueueBuilderFn = std::int32_t(__thiscall*)(const char* actionMgr, QueueArray* arr);
using QueueResizeFn = bool(__thiscall*)(QueueArray* arr, std::int32_t newCount, std::int32_t zeroFlag);
using ActionAtFn = char*(__thiscall*)(const char* actionList, std::int32_t index);
using KbQueuedFn = void(__thiscall*)(char* kb, std::int32_t protoId);

const auto kProtoByName = reinterpret_cast<ProtoByNameFn>(0x005A2346);
const auto kProtoById = reinterpret_cast<ProtoByIdFn>(0x0045316E);
const auto kTechByName = reinterpret_cast<TechByNameFn>(0x00600BE1);
const auto kTechActive = reinterpret_cast<TechActiveFn>(0x0094AF27);
const auto kTechNodeGet = reinterpret_cast<TechNodeGetFn>(0x004804B3);
const auto kNameBucket = reinterpret_cast<NameBucketFn>(0x0058E685);
const auto kNameFind = reinterpret_cast<NameFindFn>(0x0040295B);
const auto kProtoIsType = reinterpret_cast<ProtoIsTypeFn>(0x0044D7FA);
const auto kUnitIsType = reinterpret_cast<UnitIsTypeFn>(0x0044D863);
const auto kUnitFlag = reinterpret_cast<UnitFlagFn>(0x0044D063);
const auto kPlayerProto = reinterpret_cast<PlayerProtoFn>(0x0045311B);
const auto kXmlAttribute = reinterpret_cast<XmlAttributeFn>(0x00598F37);
const auto kXmlText = reinterpret_cast<XmlTextFn>(0x00402733);
const auto kUnitById = reinterpret_cast<UnitByIdFn>(0x0044CC6D);
const auto kCreateUnit = reinterpret_cast<CreateUnitFn>(0x00498ACC);
const auto kPlaceUnit = reinterpret_cast<PlaceUnitFn>(0x009C65D8);
const auto kDestroyUnit = reinterpret_cast<DestroyUnitFn>(0x004726B2);
const auto kRefundCost = reinterpret_cast<RefundCostFn>(0x008D7004);
const auto kCostTotal = reinterpret_cast<CostTotalFn>(0x0045EE37);
const auto kAiRefund = reinterpret_cast<AiRefundFn>(0x0086B6BB);
const auto kUnitStance = reinterpret_cast<UnitStanceFn>(0x004F0B81);
const auto kUnitBirth = reinterpret_cast<UnitBirthFn>(0x004BA7BB);
const auto kActionOrderId = reinterpret_cast<ActionOrderIdFn>(0x009C8690);
const auto kTrainNotify = reinterpret_cast<TrainNotifyFn>(0x0049DE8B);
const auto kIdAppend = reinterpret_cast<IdAppendFn>(0x00401F74);
const auto kGatherOrder = reinterpret_cast<GatherOrderFn>(0x009C9147);
constexpr std::int32_t kSkipGatherFlag = 0x93;  // trainer flag: the Train spawn gives no gather point order (0x9EB7C9)
const auto kQueueBuilder = reinterpret_cast<QueueBuilderFn>(0x0045ECFF);
const auto kQueueResize = reinterpret_cast<QueueResizeFn>(0x00408308);
const auto kActionAt = reinterpret_cast<ActionAtFn>(0x0044CCA7);
const auto kKbQueuedAdd = reinterpret_cast<KbQueuedFn>(0x0086A932);
const auto kKbQueuedRemove = reinterpret_cast<KbQueuedFn>(0x0086A94C);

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

std::int32_t OwnerId(const char* unit) {
  const char* owner = Field<const char*>(unit, 0x44);
  return owner == nullptr ? -1 : Field<std::int32_t>(owner, 0);
}

std::int32_t ProtoBaseId(const char* proto) { return proto == nullptr ? -1 : Field<std::int32_t>(proto, 4); }

std::int32_t ProtoId(const char* proto) { return proto == nullptr ? -1 : Field<std::int32_t>(proto, 8); }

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

std::int32_t TypeId(const char* db, const char* name) {
  const char* table = db + kTypeNames;
  std::int32_t id = -1;
  if (name == nullptr || *name == '\0' || !kNameFind(table, name, kNameBucket(table, name), &id)) {
    return -1;
  }
  return id;
}

bool g_log = false;
int g_logLines = 0;
IdList g_freeSpawned = {nullptr, 0, 0};  // one entry's free units, for their own gather point order (reused)

void LogLine(const wchar_t* format, ...) {
  if (!g_log || g_logLines >= kMaxLogLines) {
    return;
  }
  if (++g_logLines == kMaxLogLines) {
    uhc::Log(L"roundRobinTrain: %d lines logged; no more", kMaxLogLines);
    return;
  }
  wchar_t text[512];
  va_list args;
  va_start(args, format);
  _vsnwprintf_s(text, _TRUNCATE, format, args);
  va_end(args);
  uhc::Log(L"%ls", text);
}

// --- Parsed civ tags ------------------------------------------------------------------------------------------------

struct RawUnitEntry {
  std::string unitName;
  std::int32_t count = 1;
  bool isFree = false;
};

struct FreeSpawn {
  std::int32_t protoId = -1;
  std::int32_t count = 1;
};

struct CycleStep {
  std::int32_t protoId = -1;
  std::vector<FreeSpawn> freeAfter;
};

struct RoundRobinTag {
  const char* civPtr = nullptr;  // civ object it was read on (a data reload creates new civ objects)
  std::int32_t civId = -1;
  std::string techName;          // empty: always active
  std::string buildingName;      // proto name or abstract type
  std::string blockUnitName;     // <multipleblockunit>
  std::vector<RawUnitEntry> rawUnits;

  // Resolved against the current database (g_resolvedTable):
  bool valid = false;
  std::int32_t techId = -1;       // -1 if techName is empty or unresolved
  bool techMissing = false;       // true if techName non-empty and unresolved
  std::int32_t buildingTypeId = -1;
  std::int32_t unitProtoId = -1;
  std::vector<CycleStep> steps;
};

std::vector<RoundRobinTag> g_tags;
std::set<std::int32_t> g_relevantTechs;  // techIds referenced by any tag (for research-order tracking)
std::set<std::int32_t> g_tagCivs;        // civIds that have at least one valid tag
const char* g_resolvedTable = nullptr;

// --- Per-player runtime state (deterministic, persisted via saved markers) -----------------------------------------

struct TagCursor {
  std::uint32_t next = 0;   // the sequence number the next queued unit of this tag gets
  std::uint32_t token = 0;  // the winner token it counts under (the tech's research sequence; 0 without a tech)
  std::uint32_t epoch = 0;  // raised (12 bits) each time the cycle restarts
};

struct PlayerState {
  std::uint32_t nextTechSeq = 1;
  std::map<std::int32_t, std::uint32_t> techSeq;  // techId -> monotonic research sequence
  std::map<std::uint32_t, TagCursor> cursors;     // tagIdx -> cursor
};

// A queued entry of a tag's cycle: its tag, its place in the cycle and the cycle's epoch. tag -1: not a cycle entry,
// or one already spawned.
struct Pend {
  std::int32_t tag = -1;
  std::uint32_t seq = 0;
  std::uint32_t epoch = 0;
};

// The cycle entries of one Train action, by entry index (the action's own order).
struct ActionInfo {
  std::int32_t building = -1;  // the trainer's unit ID
  std::int32_t player = -1;
  std::vector<Pend> entries;
};

PlayerState g_players[kPlayers];
std::map<char*, ActionInfo> g_actions;
uhc::WorldRef g_world;
std::uint32_t g_lastTime = 0;
std::uint32_t g_lastStep = 0;
bool g_dirty = false;
std::int32_t g_carrier = -1;
std::uint32_t g_carrierWord = 0;

void ResetRuntimeState() {
  for (int p = 0; p < kPlayers; ++p) {
    g_players[p].nextTechSeq = 1;
    g_players[p].techSeq.clear();
    g_players[p].cursors.clear();
  }
  g_actions.clear();
  g_dirty = false;
  g_carrier = -1;
  g_carrierWord = 0;
}

// --- XML parsing (called via civtags.h during civs.xml load) -------------------------------------------------------

void ReadRoundRobinTag(const char* civ, std::int32_t civId, const char* node, const wchar_t*) {
  // If civs.xml is reloaded, drop tags belonging to an earlier civ object with the same civId.
  g_tags.erase(std::remove_if(g_tags.begin(), g_tags.end(),
                              [civ, civId](const RoundRobinTag& t) {
                                return t.civId == civId && t.civPtr != civ;
                              }),
               g_tags.end());
  g_resolvedTable = nullptr;

  RoundRobinTag tag;
  tag.civPtr = civ;
  tag.civId = civId;
  Attribute(node, "tech", &tag.techName);

  const std::int32_t childCount = Field<std::int32_t>(node, 0x0C);
  const char* const* children = Field<const char* const*>(node, 0x08);
  for (std::int32_t i = 0; children != nullptr && i < childCount; ++i) {
    const char* child = children[i];
    const wchar_t* name = NodeName(child);
    if (name == nullptr) {
      continue;
    }
    if (SameNameI("building", name)) {
      tag.buildingName = NarrowWide(Field<const wchar_t*>(child, 0x14));
    } else if (SameNameI("multipleblockunit", name)) {
      tag.blockUnitName = NarrowWide(Field<const wchar_t*>(child, 0x14));
    } else if (SameNameI("units", name)) {
      const std::int32_t uCount = Field<std::int32_t>(child, 0x0C);
      const char* const* uChildren = Field<const char* const*>(child, 0x08);
      for (std::int32_t j = 0; uChildren != nullptr && j < uCount; ++j) {
        const char* uNode = uChildren[j];
        const wchar_t* uTag = NodeName(uNode);
        if (uTag == nullptr || !SameNameI("unit", uTag)) {
          continue;
        }
        RawUnitEntry entry;
        entry.unitName = NarrowWide(Field<const wchar_t*>(uNode, 0x14));
        if (entry.unitName.empty()) {
          continue;
        }
        std::string countStr;
        if (Attribute(uNode, "count", &countStr) && !countStr.empty()) {
          char* end = nullptr;
          const long v = std::strtol(countStr.c_str(), &end, 10);
          if (end == countStr.c_str() || *end != '\0' || v < 1 || v > kMaxCount) {
            uhc::Log(L"roundRobinTrain: civ %d: bad count=\"%hs\" on <unit>%hs</unit>; clamped", civId,
                     countStr.c_str(), entry.unitName.c_str());
          }
          entry.count = static_cast<std::int32_t>(std::clamp(v, 1L, static_cast<long>(kMaxCount)));
        }
        std::string freeStr;
        if (Attribute(uNode, "free", &freeStr) &&
            (SameAsciiI(freeStr, "true") || SameAsciiI(freeStr, "1") || SameAsciiI(freeStr, "yes"))) {
          entry.isFree = true;
        }
        tag.rawUnits.push_back(std::move(entry));
      }
    }
  }

  if (tag.buildingName.empty() || tag.blockUnitName.empty() || tag.rawUnits.empty()) {
    uhc::Log(L"roundRobinTrain: civ %d: incomplete <RoundRobinBlockTrain> (building=\"%hs\", unit=\"%hs\", "
             L"%u entries); ignored",
             civId, tag.buildingName.c_str(), tag.blockUnitName.c_str(), static_cast<unsigned>(tag.rawUnits.size()));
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
  g_relevantTechs.clear();
  g_tagCivs.clear();

  for (std::size_t idx = 0; idx < g_tags.size(); ++idx) {
    RoundRobinTag& tag = g_tags[idx];
    tag.valid = false;
    tag.techId = -1;
    tag.techMissing = false;
    tag.buildingTypeId = -1;
    tag.unitProtoId = -1;
    tag.steps.clear();

    if (!tag.techName.empty()) {
      tag.techId = kTechByName(db, tag.techName.c_str());
      if (tag.techId < 0) {
        tag.techMissing = true;
        uhc::Log(L"roundRobinTrain: civ %d tag #%u: unknown tech \"%hs\"; tag will never activate", tag.civId,
                 static_cast<unsigned>(idx), tag.techName.c_str());
        continue;
      }
      g_relevantTechs.insert(tag.techId);
    }

    tag.buildingTypeId = TypeId(db, tag.buildingName.c_str());
    if (tag.buildingTypeId < 0) {
      uhc::Log(L"roundRobinTrain: civ %d tag #%u: unknown building/type \"%hs\"; ignored", tag.civId,
               static_cast<unsigned>(idx), tag.buildingName.c_str());
      continue;
    }

    tag.unitProtoId = kProtoByName(db, tag.blockUnitName.c_str());
    if (tag.unitProtoId < 0) {
      uhc::Log(L"roundRobinTrain: civ %d tag #%u: unknown multipleblockunit \"%hs\"; ignored", tag.civId,
               static_cast<unsigned>(idx), tag.blockUnitName.c_str());
      continue;
    }

    std::vector<FreeSpawn> leadingFree;
    for (const RawUnitEntry& raw : tag.rawUnits) {
      const std::int32_t pid = kProtoByName(db, raw.unitName.c_str());
      if (pid < 0) {
        uhc::Log(L"roundRobinTrain: civ %d tag #%u: unknown <unit> \"%hs\"; skipped", tag.civId,
                 static_cast<unsigned>(idx), raw.unitName.c_str());
        continue;
      }
      if (raw.isFree) {
        if (tag.steps.empty()) {
          leadingFree.push_back({pid, raw.count});
        } else {
          tag.steps.back().freeAfter.push_back({pid, raw.count});
        }
      } else {
        for (std::int32_t c = 0; c < raw.count && static_cast<int>(tag.steps.size()) < kMaxSteps; ++c) {
          CycleStep step;
          step.protoId = pid;
          if (tag.steps.empty() && !leadingFree.empty()) {
            step.freeAfter = std::move(leadingFree);
            leadingFree.clear();
          }
          tag.steps.push_back(std::move(step));
        }
      }
    }

    if (tag.steps.empty()) {
      uhc::Log(L"roundRobinTrain: civ %d tag #%u: no non-free <unit> entries; ignored", tag.civId,
               static_cast<unsigned>(idx));
      continue;
    }

    tag.valid = true;
    g_tagCivs.insert(tag.civId);
    LogLine(L"roundRobinTrain: resolved tag #%u civ=%d tech=%hs(%d) bld=%hs(%d) unit=%hs(%d) steps=%u",
            static_cast<unsigned>(idx), tag.civId, tag.techName.empty() ? "(always)" : tag.techName.c_str(),
            tag.techId, tag.buildingName.c_str(), tag.buildingTypeId, tag.blockUnitName.c_str(), tag.unitProtoId,
            static_cast<unsigned>(tag.steps.size()));
  }
}

// --- Train actions -------------------------------------------------------------------------------------------------

const char* ActionList(const char* unit) {
  const char* manager = unit == nullptr ? nullptr : Field<const char*>(unit, 0x58);
  return manager == nullptr ? nullptr : manager + 0x14;
}

// The `ordinal`-th Train action of the unit's action list, or nullptr.
char* TrainActionAt(const char* unit, std::int32_t ordinal) {
  const char* list = ActionList(unit);
  if (list == nullptr) {
    return nullptr;
  }
  const std::int32_t count = Field<std::int32_t>(list, 0);
  for (std::int32_t i = 0, n = 0; i < count; ++i) {
    char* action = kActionAt(list, i);
    if (action != nullptr && Field<std::uint8_t>(action, 0x60) == kTrainAction && n++ == ordinal) {
      return action;
    }
  }
  return nullptr;
}

// The ordinal of `action` among the unit's Train actions, or -1 when it is not in the list.
std::int32_t TrainOrdinal(const char* unit, const char* action) {
  const char* list = ActionList(unit);
  if (list == nullptr) {
    return -1;
  }
  const std::int32_t count = Field<std::int32_t>(list, 0);
  for (std::int32_t i = 0, n = 0; i < count; ++i) {
    const char* item = kActionAt(list, i);
    if (item == nullptr || Field<std::uint8_t>(item, 0x60) != kTrainAction) {
      continue;
    }
    if (item == action) {
      return n;
    }
    ++n;
  }
  return -1;
}

char* EntryAt(const char* action, std::int32_t index) {
  char* entries = Field<char*>(action, 0x70);
  return entries == nullptr || index < 0 || index >= Field<std::int32_t>(action, 0x74)
             ? nullptr
             : entries + index * kEntrySize;
}

// --- Saved markers (stat 6Eh on one carrier unit) -------------------------------------------------------------------

std::uint32_t MarkerWord(int player, std::uint32_t kind) {
  return kTagMagic | (static_cast<std::uint32_t>(player) << 8) | kind;
}

bool IsOurs(char* marker) { return (uhc::markers::Word(marker, 0) & kTagMask) == kTagMagic; }

void FreeOurs(char* unit) {
  uhc::markers::ForEach(unit, kStat, [](char* marker) {
    if (IsOurs(marker)) {
      uhc::markers::Free(marker);
    }
    return true;
  });
}

bool HasAnyState() {
  for (int p = 0; p < kPlayers; ++p) {
    if (!g_players[p].techSeq.empty() || !g_players[p].cursors.empty()) {
      return true;
    }
  }
  return !g_actions.empty();
}

bool CarrierValid(const char* world) {
  char* unit = UnitByIdFast(world, g_carrier);
  return unit != nullptr && IsAlive(unit) && !IsDead(unit) &&
         uhc::markers::Find(unit, kStat, g_carrierWord) != nullptr;
}

char* PickCarrier(const char* world) {
  const std::int32_t count = Field<std::int32_t>(world, 0x10);
  char* const* table = Field<char* const*>(world, 0x0C);
  for (int pass = 0; pass < 2; ++pass) {
    for (std::int32_t i = 0; table != nullptr && i < count; ++i) {
      char* unit = table[i];
      if (unit == nullptr || (pass == 0 && OwnerId(unit) < 1) || !IsAlive(unit) || IsDead(unit)) {
        continue;
      }
      if (char* marker = uhc::markers::Take(unit, kStat)) {
        uhc::markers::Free(marker);
        return unit;
      }
    }
  }
  return nullptr;
}

bool WriteOneMarker(char* unit, std::uint32_t word0, std::uint32_t w1, std::uint32_t w2, std::uint32_t w3) {
  char* marker = uhc::markers::Take(unit, kStat);
  if (marker == nullptr) {
    return false;
  }
  uhc::markers::Word(marker, 0) = word0;
  uhc::markers::Word(marker, 1) = w1;
  uhc::markers::Word(marker, 2) = w2;
  uhc::markers::Word(marker, 3) = w3;
  return true;
}

void WriteMarkers(const char* world) {
  if (!HasAnyState()) {
    if (char* old = UnitByIdFast(world, g_carrier)) {
      FreeOurs(old);
    }
    g_carrier = -1;
    g_carrierWord = 0;
    g_dirty = false;
    return;
  }

  char* unit = UnitByIdFast(world, g_carrier);
  if (unit == nullptr || !IsAlive(unit) || IsDead(unit)) {
    if (unit != nullptr) {
      FreeOurs(unit);
    }
    unit = PickCarrier(world);
    if (unit == nullptr) {
      return;  // again at the next tick, once a unit exists
    }
  } else {
    FreeOurs(unit);
  }

  bool ok = true;
  std::uint32_t firstWord = 0;
  auto write = [&](std::uint32_t w0, std::uint32_t w1, std::uint32_t w2, std::uint32_t w3) {
    if (ok) {
      ok = WriteOneMarker(unit, w0, w1, w2, w3);
      if (ok && firstWord == 0) {
        firstWord = w0;
      }
    }
  };
  for (int p = 0; p < kPlayers; ++p) {
    for (const auto& [techId, seq] : g_players[p].techSeq) {
      write(MarkerWord(p, kKindTechSeq), static_cast<std::uint32_t>(techId), seq, 0);
    }
    for (const auto& [tagIdx, tc] : g_players[p].cursors) {
      write(MarkerWord(p, kKindCursor), tagIdx | ((tc.epoch & kEpochMask) << 16), tc.next, tc.token);
    }
  }
  for (const auto& [action, info] : g_actions) {
    const char* building = UnitByIdFast(world, info.building);
    const std::int32_t ordinal = building == nullptr ? -1 : TrainOrdinal(building, action);
    if (ordinal < 0 || ordinal > 0x3FF || info.player < 0 || info.player >= kPlayers) {
      continue;
    }
    for (std::size_t i = 0; i < info.entries.size() && i <= 0x3FF; ++i) {
      const Pend& pend = info.entries[i];
      if (pend.tag < 0 || pend.tag > 0xFFF) {
        continue;
      }
      write(MarkerWord(info.player, kKindPending), static_cast<std::uint32_t>(info.building),
            (static_cast<std::uint32_t>(pend.tag) << 20) | (static_cast<std::uint32_t>(ordinal) << 10) |
                static_cast<std::uint32_t>(i),
            ((pend.epoch & kEpochMask) << 20) | (pend.seq & 0xFFFFF));
    }
  }

  if (ok && firstWord != 0) {
    g_carrier = UnitId(unit);
    g_carrierWord = firstWord;
    g_dirty = false;
  }
}

void LoadMarkers(const char* world) {
  ResetRuntimeState();
  struct Saved {
    int player;
    std::uint32_t w1, w2, w3;
  };
  std::vector<Saved> pending;
  const std::int32_t count = Field<std::int32_t>(world, 0x10);
  char* const* table = Field<char* const*>(world, 0x0C);
  for (std::int32_t i = 0; table != nullptr && i < count; ++i) {
    char* unit = table[i];
    if (unit == nullptr) {
      continue;
    }
    uhc::markers::ForEach(unit, kStat, [unit, &pending](char* marker) {
      const std::uint32_t w0 = uhc::markers::Word(marker, 0);
      if ((w0 & kTagMask) != kTagMagic) {
        return true;
      }
      const int p = static_cast<int>((w0 >> 8) & 0xFF);
      const std::uint32_t kind = w0 & 0xFF;
      if (p < 0 || p >= kPlayers) {
        return true;
      }
      const std::uint32_t w1 = uhc::markers::Word(marker, 1);
      const std::uint32_t w2 = uhc::markers::Word(marker, 2);
      const std::uint32_t w3 = uhc::markers::Word(marker, 3);
      if (kind == kKindTechSeq) {
        g_players[p].techSeq[static_cast<std::int32_t>(w1)] = w2;
        if (w2 >= g_players[p].nextTechSeq) {
          g_players[p].nextTechSeq = w2 + 1;
        }
      } else if (kind == kKindCursor) {
        g_players[p].cursors[w1 & 0xFFFF] = {w2, w3, (w1 >> 16) & kEpochMask};
      } else if (kind == kKindPending) {
        pending.push_back({p, w1, w2, w3});
      }
      if (g_carrier < 0) {
        g_carrier = UnitId(unit);
        g_carrierWord = w0;
      }
      return true;
    });
  }
  int restored = 0;
  for (const Saved& s : pending) {
    const char* building = UnitByIdFast(world, static_cast<std::int32_t>(s.w1));
    char* action = building == nullptr ? nullptr : TrainActionAt(building, static_cast<std::int32_t>((s.w2 >> 10) & 0x3FF));
    const std::int32_t index = static_cast<std::int32_t>(s.w2 & 0x3FF);
    if (action == nullptr || index >= Field<std::int32_t>(action, 0x74)) {
      continue;
    }
    ActionInfo& info = g_actions[action];
    info.building = static_cast<std::int32_t>(s.w1);
    info.player = s.player;
    if (static_cast<std::int32_t>(info.entries.size()) < Field<std::int32_t>(action, 0x74)) {
      info.entries.resize(static_cast<std::size_t>(Field<std::int32_t>(action, 0x74)));
    }
    info.entries[static_cast<std::size_t>(index)] = {static_cast<std::int32_t>(s.w2 >> 20), s.w3 & 0xFFFFF,
                                                      (s.w3 >> 20) & kEpochMask};
    ++restored;
  }
  if (g_carrier >= 0) {
    LogLine(L"roundRobinTrain: restored saved markers from unit %d (%d queued cycle entries)", g_carrier, restored);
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

// --- Tag matching and winner selection ("last researched wins") -----------------------------------------------------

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
  if (g_tagCivs.empty() || player == nullptr) {
    return false;
  }
  const std::int32_t count = Field<std::int32_t>(player, 0x24);
  const std::int32_t* civs = Field<const std::int32_t*>(player, 0x20);
  for (std::int32_t i = 0; civs != nullptr && i < count; ++i) {
    if (g_tagCivs.find(civs[i]) != g_tagCivs.end()) {
      return true;
    }
  }
  return false;
}

bool BuildingMatches(const char* trainerProto, const RoundRobinTag& tag) {
  if (trainerProto == nullptr || tag.buildingTypeId < 0) {
    return false;
  }
  return ProtoBaseId(trainerProto) == tag.buildingTypeId || ProtoId(trainerProto) == tag.buildingTypeId ||
         kProtoIsType(trainerProto, tag.buildingTypeId);
}

std::uint32_t TechResearchTimeMs(const char* techTree, std::int32_t playerId, std::int32_t techId) {
  if (techTree == nullptr || playerId < 0 || playerId >= kPlayers || techId < 0) {
    return 0;
  }
  const char* playerTree = Field<const char*>(techTree, static_cast<std::uint32_t>(playerId) * 4);
  if (playerTree == nullptr) {
    return 0;
  }
  const char* node = kTechNodeGet(playerTree, techId);
  return node == nullptr ? 0 : Field<std::uint32_t>(node, 0x1C);
}

struct WinnerInfo {
  int tagIdx = -1;
  std::uint32_t techSeq = 0;  // 0 for unteched tag, >0 for tech-gated tag (or timestamp fallback)
};

// Finds the winning active tag for (player, trainerProto, unitProtoId). If `matchingOut` is non-null, appends every
// matching tag index (active or not) for this building/unit so superseded tags can have their cursors reset.
WinnerInfo ChooseWinningTag(const char* world, const char* player, const char* trainerProto,
                            std::int32_t unitProtoId, std::vector<int>* matchingOut) {
  WinnerInfo best;
  if (world == nullptr || player == nullptr || trainerProto == nullptr || g_tags.empty()) {
    return best;
  }
  const std::int32_t playerId = Field<std::int32_t>(player, 0);
  if (playerId < 0 || playerId >= kPlayers) {
    return best;
  }
  const char* techTree = Field<const char*>(world, 0x7C);

  bool bestHasTech = false;
  std::uint32_t bestSeq = 0;
  std::uint32_t bestTime = 0;

  for (std::size_t i = 0; i < g_tags.size(); ++i) {
    const RoundRobinTag& tag = g_tags[i];
    if (!tag.valid || tag.unitProtoId != unitProtoId || !PlayerHasCiv(player, tag.civId) ||
        !BuildingMatches(trainerProto, tag)) {
      continue;
    }
    if (matchingOut != nullptr) {
      matchingOut->push_back(static_cast<int>(i));
    }

    bool hasTech = false;
    std::uint32_t seq = 0;
    std::uint32_t timeMs = 0;
    if (!tag.techName.empty()) {
      if (techTree == nullptr || tag.techId < 0 || !kTechActive(techTree, playerId, tag.techId)) {
        continue;
      }
      hasTech = true;
      const auto it = g_players[playerId].techSeq.find(tag.techId);
      if (it != g_players[playerId].techSeq.end()) {
        seq = it->second;
      }
      timeMs = TechResearchTimeMs(techTree, playerId, tag.techId);
    }

    bool better = false;
    if (best.tagIdx < 0) {
      better = true;
    } else if (hasTech != bestHasTech) {
      better = hasTech;  // tech-gated active tag always beats an unteched baseline
    } else if (hasTech) {
      if (seq != bestSeq) {
        better = seq > bestSeq;
      } else if (timeMs != bestTime) {
        better = timeMs > bestTime;
      } else {
        better = static_cast<int>(i) > best.tagIdx;
      }
    }
    if (better) {
      best.tagIdx = static_cast<int>(i);
      bestHasTech = hasTech;
      bestSeq = seq;
      bestTime = timeMs;
      // Use a stable nonzero token for tech-gated tags even if loaded from an older save (where seq==0):
      best.techSeq = hasTech ? (seq != 0 ? seq : (timeMs != 0 ? (0x80000000u | timeMs) : 0x80000001u)) : 0u;
    }
  }
  return best;
}

// --- Spawning (mirrors stock FUN_009EA5F8) --------------------------------------------------------------------------

bool SpawnOneUnit(char* world, char* action, char* player, char* trainer, const char* trainedProto,
                  std::int32_t targetProtoId, std::int32_t a5, IdList* spawned, bool isPaid, bool isLast) {
  const char* unitProto = kPlayerProto(player, targetProtoId);
  if (unitProto == nullptr) {
    return false;
  }
  const std::int32_t actualId = ProtoId(unitProto);
  const float negForward[3] = {
      -*reinterpret_cast<const float*>(0x00C6655C),
      -*reinterpret_cast<const float*>(0x00C66560),
      -*reinterpret_cast<const float*>(0x00C66564),
  };
  const float* trainerPos = reinterpret_cast<const float*>(trainer + 0x14);
  const std::int32_t playerId = Field<std::int32_t>(player, 0);

  char* created = kCreateUnit(world, actualId, playerId, trainerPos, negForward, 1, a5, 0, -1);
  if (created == nullptr) {
    return false;
  }

  auto* flags = Field<std::uint8_t*>(created, 0x04);
  flags[3] |= 0x08;
  const float zeroVec[3] = {0.0f, 0.0f, 0.0f};
  const std::int32_t handle = Field<std::int32_t>(action, 0x0C);
  const bool placed = kPlaceUnit(created, trainer, zeroVec, 1, 0, 0, 0, handle, -1, 0, 0, 0);
  flags = Field<std::uint8_t*>(created, 0x04);
  flags[3] &= 0xF7;

  if (!placed) {
    kDestroyUnit(world, UnitId(created), 0, 1);
    if (isPaid && trainedProto != nullptr) {
      const void* cost = trainedProto + 0x70;
      kRefundCost(player, cost);
      char* ai = Field<char*>(player, 0x80);
      if (ai != nullptr) {
        kAiRefund(ai, kCostTotal(cost));
      }
    }
    return false;
  }

  if (char* actMgr = Field<char*>(created, 0x58)) {
    kUnitStance(actMgr, Field<std::uint8_t>(player, 0x3D0));
  }
  kUnitBirth(created, 5, 1, 0, 0, 0, -1, 0, 1);

  const std::int32_t createdId = UnitId(created);
  const std::int32_t trainerId = UnitId(trainer);
  const std::int32_t orderId = kActionOrderId(action);
  kTrainNotify(player, trainerId, orderId, action, 0x1E, createdId, -1.0f);

  kIdAppend(spawned, &createdId);

  flags = Field<std::uint8_t*>(created, 0x04);
  if (isLast) {
    flags[7] &= 0xF7;
  } else {
    flags[7] |= 0x08;
  }
  return true;
}

// --- The cycle -------------------------------------------------------------------------------------------------------

const CycleStep& StepOf(const RoundRobinTag& tag, std::uint32_t seq) {
  return tag.steps[seq % static_cast<std::uint32_t>(tag.steps.size())];
}

// Writes `to` into the entry, moving its queued population and the AI's count of queued units from the unit it held.
bool Relabel(char* player, char* entry, std::int32_t to) {
  const std::int32_t from = *reinterpret_cast<std::int32_t*>(entry);
  if (from == to) {
    return true;
  }
  const char* fromProto = kPlayerProto(player, from);
  const char* toProto = kPlayerProto(player, to);
  if (fromProto == nullptr || toProto == nullptr) {
    return false;
  }
  auto& queuedPop = *reinterpret_cast<std::int32_t*>(player + 0x78);
  queuedPop += Field<std::int32_t>(toProto, 0xD8) - Field<std::int32_t>(fromProto, 0xD8);
  if (queuedPop < 0) {
    queuedPop = 0;  // as the enqueue and the cancel clamp it
  }
  char* kb = Field<char*>(player, 0x80);
  if (kb != nullptr && Field<std::uint8_t>(entry, 0x10) == 1) {
    kKbQueuedRemove(kb, from);
    kKbQueuedAdd(kb, to);
  }
  *reinterpret_cast<std::int32_t*>(entry) = to;
  return true;
}

// True when the action is still in its building's action list. A lost action's cycle entries leave the cycle.
bool ActionAlive(const char* world, char* action, const ActionInfo& info) {
  const char* building = UnitByIdFast(world, info.building);
  return building != nullptr && IsAlive(building) && !IsDead(building) && TrainOrdinal(building, action) >= 0 &&
         Field<char*>(action, 0x10) == building;
}

// Takes `removed` (all of one player) out of their cycles: every queued entry of the same cycle with a later place
// moves up one place per removed place before it, and the cursor steps back as many places.
void RemoveFromCycles(int playerId, const std::vector<Pend>& removed) {
  if (playerId < 0 || playerId >= kPlayers || removed.empty()) {
    return;
  }
  char* player = nullptr;
  for (const auto& [action, info] : g_actions) {
    if (info.player == playerId) {
      if (const char* trainer = Field<const char*>(action, 0x10)) {
        player = Field<char*>(trainer, 0x44);
        break;
      }
    }
  }
  std::set<std::pair<std::int32_t, std::uint32_t>> groups;
  for (const Pend& pend : removed) {
    if (pend.tag >= 0) {
      groups.insert({pend.tag, pend.epoch});
    }
  }
  for (const auto& [tag, epoch] : groups) {
    if (tag >= static_cast<std::int32_t>(g_tags.size()) || !g_tags[static_cast<std::size_t>(tag)].valid) {
      continue;
    }
    const RoundRobinTag& def = g_tags[static_cast<std::size_t>(tag)];
    std::vector<std::uint32_t> places;
    for (const Pend& pend : removed) {
      if (pend.tag == tag && pend.epoch == epoch) {
        places.push_back(pend.seq);
      }
    }
    std::sort(places.begin(), places.end());
    auto cursor = g_players[playerId].cursors.find(static_cast<std::uint32_t>(tag));
    if (cursor == g_players[playerId].cursors.end() || cursor->second.epoch != epoch) {
      LogLine(L"roundRobinTrain: p%d tag #%d: %u cancelled from an earlier cycle; nothing moves", playerId, tag,
              static_cast<unsigned>(places.size()));
      continue;
    }
    int moved = 0;
    for (auto& [action, info] : g_actions) {
      if (info.player != playerId) {
        continue;
      }
      for (std::size_t i = 0; i < info.entries.size(); ++i) {
        Pend& pend = info.entries[i];
        if (pend.tag != tag || pend.epoch != epoch) {
          continue;
        }
        const auto before = static_cast<std::uint32_t>(
            std::lower_bound(places.begin(), places.end(), pend.seq) - places.begin());
        if (before == 0) {
          continue;
        }
        pend.seq -= before;
        char* entry = EntryAt(action, static_cast<std::int32_t>(i));
        char* owner = player != nullptr ? player : Field<char*>(Field<const char*>(action, 0x10), 0x44);
        if (entry != nullptr && owner != nullptr) {
          const std::int32_t was = *reinterpret_cast<std::int32_t*>(entry);
          Relabel(owner, entry, StepOf(def, pend.seq).protoId);
          LogLine(L"roundRobinTrain: p%d tag #%d: queued unit moves up to place %u (%d -> %d)", playerId, tag,
                  pend.seq % static_cast<std::uint32_t>(def.steps.size()) + 1, was,
                  *reinterpret_cast<std::int32_t*>(entry));
          ++moved;
        }
      }
    }
    const auto n = static_cast<std::uint32_t>(places.size());
    cursor->second.next = cursor->second.next >= n ? cursor->second.next - n : 0;
    LogLine(L"roundRobinTrain: p%d tag #%d: %u place(s) given back, %d queued unit(s) moved up, next place %u",
            playerId, tag, n, moved, cursor->second.next % static_cast<std::uint32_t>(def.steps.size()) + 1);
  }
  g_dirty = true;
}

// Drops the tracking of actions that are gone, taking their unspawned cycle entries out of their cycles.
void PruneActions(const char* world) {
  std::map<int, std::vector<Pend>> lost;
  for (auto it = g_actions.begin(); it != g_actions.end();) {
    ActionInfo& info = it->second;
    if (ActionAlive(world, it->first, info)) {
      const auto count = static_cast<std::size_t>(Field<std::int32_t>(it->first, 0x74));
      if (info.entries.size() > count) {  // entries removed behind our back: they leave the cycle
        for (std::size_t i = count; i < info.entries.size(); ++i) {
          if (info.entries[i].tag >= 0) {
            lost[info.player].push_back(info.entries[i]);
          }
        }
        info.entries.resize(count);
        g_dirty = true;
      }
      bool any = false;
      for (const Pend& pend : info.entries) {
        any = any || pend.tag >= 0;
      }
      if (any) {
        ++it;
        continue;
      }
    } else {
      for (const Pend& pend : info.entries) {
        if (pend.tag >= 0) {
          lost[info.player].push_back(pend);
        }
      }
    }
    it = g_actions.erase(it);
    g_dirty = true;
  }
  for (const auto& [playerId, pends] : lost) {
    LogLine(L"roundRobinTrain: p%d: %u queued cycle unit(s) lost with their building or action", playerId,
            static_cast<unsigned>(pends.size()));
    RemoveFromCycles(playerId, pends);
  }
}

void OnWorldTick(char* world, std::int32_t) {
  if (world == nullptr) {
    return;
  }
  ResolveTags();
  SyncWorld(world);
  if (!g_actions.empty()) {
    PruneActions(world);
  }
  if (g_dirty || (g_carrier >= 0 && !CarrierValid(world))) {
    WriteMarkers(world);
  }
}

// The Train enqueue's tail: each new entry of a tag's multipleblockunit gets the cycle's next place and unit.
void OnEnqueued(char* action, char* player, std::int32_t added) {
  const char* world = MainWorld();
  if (added <= 0 || action == nullptr || player == nullptr || world == nullptr || g_tags.empty()) {
    return;
  }
  ResolveTags();
  if (!PlayerHasAnyTagCiv(player)) {
    return;
  }
  SyncWorld(world);
  PruneActions(world);
  char* trainer = Field<char*>(action, 0x10);
  const char* trainerProto = trainer == nullptr ? nullptr : Field<const char*>(trainer, 0x5C);
  const std::int32_t playerId = Field<std::int32_t>(player, 0);
  const std::int32_t count = Field<std::int32_t>(action, 0x74);
  if (trainerProto == nullptr || playerId < 0 || playerId >= kPlayers || count <= 0) {
    return;
  }
  const std::int32_t first = std::max(0, count - added);
  for (std::int32_t i = first; i < count; ++i) {
    char* entry = EntryAt(action, i);
    const std::int32_t unit = entry == nullptr ? -1 : *reinterpret_cast<std::int32_t*>(entry);
    std::vector<int> matching;
    const WinnerInfo win = ChooseWinningTag(world, player, trainerProto, unit, &matching);
    for (int idx : matching) {  // a tag that is no longer the winner starts again when it wins again
      if (idx != win.tagIdx) {
        g_players[playerId].cursors.erase(static_cast<std::uint32_t>(idx));
      }
    }
    if (win.tagIdx < 0) {
      continue;
    }
    const RoundRobinTag& tag = g_tags[static_cast<std::size_t>(win.tagIdx)];
    TagCursor& cursor = g_players[playerId].cursors[static_cast<std::uint32_t>(win.tagIdx)];
    if (cursor.token != win.techSeq) {
      cursor.next = 0;
      cursor.token = win.techSeq;
      cursor.epoch = (cursor.epoch + 1) & kEpochMask;
      LogLine(L"roundRobinTrain: p%d tag #%d takes over: the cycle starts at its first unit", playerId,
              win.tagIdx);
    }
    const std::uint32_t seq = cursor.next++;
    const CycleStep& step = StepOf(tag, seq);
    ActionInfo& info = g_actions[action];
    info.building = UnitId(trainer);
    info.player = playerId;
    if (static_cast<std::int32_t>(info.entries.size()) < count) {
      info.entries.resize(static_cast<std::size_t>(count));
    }
    info.entries[static_cast<std::size_t>(i)] = {win.tagIdx, seq, cursor.epoch};
    const bool relabelled = step.protoId != unit && Relabel(player, entry, step.protoId);
    g_dirty = true;
    LogLine(L"roundRobinTrain: p%d %hs %d queued place %u/%u of tag #%d: %hs%hs", playerId, ProtoName(trainerProto),
            UnitId(trainer), seq % static_cast<std::uint32_t>(tag.steps.size()) + 1,
            static_cast<unsigned>(tag.steps.size()), win.tagIdx,
            ProtoName(kPlayerProto(player, *reinterpret_cast<std::int32_t*>(entry))),
            step.freeAfter.empty() ? (relabelled ? " (replaces the multipleblockunit)" : "")
                                   : " (with free units at its spawn)");
  }
}

void OnEntryCancelled(char* action, std::int32_t index) {
  const auto it = g_actions.find(action);
  const char* world = MainWorld();
  if (it == g_actions.end() || world == nullptr || index < 0 ||
      index >= static_cast<std::int32_t>(it->second.entries.size())) {
    return;
  }
  const Pend pend = it->second.entries[static_cast<std::size_t>(index)];
  const int playerId = it->second.player;
  it->second.entries.erase(it->second.entries.begin() + index);
  g_dirty = true;
  if (pend.tag >= 0) {
    LogLine(L"roundRobinTrain: p%d: a queued unit at place %u of tag #%d is cancelled", playerId,
            pend.seq % static_cast<std::uint32_t>(g_tags[static_cast<std::size_t>(pend.tag)].steps.size()) + 1,
            pend.tag);
    RemoveFromCycles(playerId, {pend});
  }
}

void OnActionCancelled(char* action) {
  const auto it = g_actions.find(action);
  const char* world = MainWorld();
  if (it == g_actions.end() || world == nullptr) {
    return;
  }
  std::vector<Pend> removed;
  for (const Pend& pend : it->second.entries) {
    if (pend.tag >= 0) {
      removed.push_back(pend);
    }
  }
  const int playerId = it->second.player;
  g_actions.erase(it);
  g_dirty = true;
  if (!removed.empty()) {
    LogLine(L"roundRobinTrain: p%d: a queued action with %u cycle unit(s) is cancelled", playerId,
            static_cast<unsigned>(removed.size()));
    RemoveFromCycles(playerId, removed);
  }
}

// liveBuildingWorkRate's refresh: an action whose first entry was rewritten keeps the multipleblockunit's points.
float PointsFilter(const char* action, float points) {
  if (g_actions.empty()) {
    return points;
  }
  const auto it = g_actions.find(const_cast<char*>(action));
  if (it == g_actions.end() || it->second.entries.empty() || it->second.entries[0].tag < 0) {
    return points;
  }
  const RoundRobinTag& tag = g_tags[static_cast<std::size_t>(it->second.entries[0].tag)];
  const char* trainer = Field<const char*>(action, 0x10);
  const char* player = trainer == nullptr ? nullptr : Field<const char*>(trainer, 0x44);
  const char* entry = EntryAt(action, 0);
  if (player == nullptr || entry == nullptr || *reinterpret_cast<const std::int32_t*>(entry) == tag.unitProtoId) {
    return points;
  }
  const char* proto = kPlayerProto(player, tag.unitProtoId);
  if (kUnitFlag(trainer, kForceBaseTrainPoints)) {
    if (const char* db = Database()) {
      if (const char* base = kProtoById(db, tag.unitProtoId)) {
        proto = base;
      }
    }
  }
  return proto == nullptr ? points : Field<float>(proto, 0x6C);
}

}  // namespace

// --- Hook entry points ----------------------------------------------------------------------------------------------

// The head of FUN_009EA5F8, for each finished entry: `offset` is the entry's byte offset (the caller's [esp+18h]).
extern "C" void __stdcall UhcRoundRobinOnSpawn(char* action, std::int32_t offset, IdList* spawned, std::int32_t a5) {
  if (g_actions.empty() || action == nullptr || spawned == nullptr || offset < 0 || offset % kEntrySize != 0) {
    return;
  }
  const auto it = g_actions.find(action);
  const std::int32_t index = offset / kEntrySize;
  if (it == g_actions.end() || index >= static_cast<std::int32_t>(it->second.entries.size())) {
    return;
  }
  Pend& pend = it->second.entries[static_cast<std::size_t>(index)];
  if (pend.tag < 0) {
    return;
  }
  const RoundRobinTag& tag = g_tags[static_cast<std::size_t>(pend.tag)];
  const CycleStep& step = StepOf(tag, pend.seq);
  pend.tag = -1;  // spawned: it no longer moves in its cycle
  g_dirty = true;
  if (step.freeAfter.empty()) {
    return;
  }
  char* trainer = Field<char*>(action, 0x10);
  char* player = trainer == nullptr ? nullptr : Field<char*>(trainer, 0x44);
  char* world = const_cast<char*>(MainWorld());
  if (player == nullptr || world == nullptr) {
    return;
  }
  // The stock order picks one gather point (economy or military) for the whole list from its first unit, and the
  // free units come first (this hook runs before the paid unit's spawn). So they go in a list of their own, with an
  // order of their own: a free Line Infantry goes to the military gather point, the Settler after it to the economy
  // one. Not when the trainer has flag 93h, whose spawn the caller gives no order (0x9EB7C9): they stay in its list.
  const bool ownOrder = !kUnitFlag(trainer, kSkipGatherFlag);
  IdList* into = spawned;
  if (ownOrder) {
    g_freeSpawned.count = 0;
    into = &g_freeSpawned;
  }
  int made = 0;
  for (const FreeSpawn& free : step.freeAfter) {
    for (std::int32_t c = 0; c < free.count; ++c) {
      made += SpawnOneUnit(world, action, player, trainer, nullptr, free.protoId, a5, into, false, false) ? 1 : 0;
    }
  }
  if (ownOrder && g_freeSpawned.count > 0) {
    kGatherOrder(action, &g_freeSpawned, 0);
    g_freeSpawned.count = 0;
  }
  LogLine(L"roundRobinTrain: p%d %d: %d free unit(s) with place %u of tag #%d%ls", Field<std::int32_t>(player, 0),
          UnitId(trainer), made, pend.seq % static_cast<std::uint32_t>(tag.steps.size()) + 1,
          static_cast<int>(&tag - g_tags.data()), ownOrder ? L", their own gather point order" : L"");
}

extern "C" void __stdcall UhcRoundRobinOnTechActive(const char* techNode, const char* player) {
  if (techNode == nullptr || player == nullptr) {
    return;
  }
  const char* world = MainWorld();
  if (world == nullptr) {
    return;
  }
  ResolveTags();
  if (g_relevantTechs.empty()) {
    return;
  }
  SyncWorld(world);
  const std::int32_t playerId = Field<std::int32_t>(player, 0);
  const char* techDef = Field<const char*>(techNode, 0);
  const std::int32_t techId = techDef == nullptr ? -1 : Field<std::int32_t>(techDef, 0);
  if (playerId < 0 || playerId >= kPlayers || g_relevantTechs.find(techId) == g_relevantTechs.end()) {
    return;
  }
  const std::uint32_t seq = g_players[playerId].nextTechSeq++;
  g_players[playerId].techSeq[techId] = seq;
  g_dirty = true;
  LogLine(L"roundRobinTrain: p%d tech %d active (research order %u)", playerId, techId, seq);
}

extern "C" void __stdcall UhcRoundRobinOnTechLost(const char* techNode, const char* player) {
  if (techNode == nullptr || player == nullptr) {
    return;
  }
  const char* world = MainWorld();
  if (world == nullptr) {
    return;
  }
  ResolveTags();
  if (g_relevantTechs.empty()) {
    return;
  }
  SyncWorld(world);
  const std::int32_t playerId = Field<std::int32_t>(player, 0);
  const char* techDef = Field<const char*>(techNode, 0);
  const std::int32_t techId = techDef == nullptr ? -1 : Field<std::int32_t>(techDef, 0);
  if (playerId < 0 || playerId >= kPlayers || g_relevantTechs.find(techId) == g_relevantTechs.end()) {
    return;
  }
  g_players[playerId].techSeq.erase(techId);
  for (std::size_t i = 0; i < g_tags.size(); ++i) {
    if (g_tags[i].techId == techId) {
      g_players[playerId].cursors.erase(static_cast<std::uint32_t>(i));
    }
  }
  g_dirty = true;
  LogLine(L"roundRobinTrain: p%d tech %d lost: its cycles start again", playerId, techId);
}

// The queue panels: a tracked Train action whose entries hold several units is shown as one item per run.
extern "C" std::int32_t __stdcall UhcRoundRobinBuildQueue(const char* actionMgr, QueueArray* arr) {
  const std::int32_t stockCount = kQueueBuilder(actionMgr, arr);
  if (g_actions.empty() || stockCount <= 0 || actionMgr == nullptr || arr == nullptr || arr->data == nullptr) {
    return stockCount;
  }
  const char* list = actionMgr + 0x14;
  const std::int32_t actions = Field<std::int32_t>(list, 0);
  struct Run {
    std::int32_t proto;
    std::int32_t count;
  };
  std::map<std::int32_t, std::vector<Run>> runsById;
  for (std::int32_t a = 0; a < actions; ++a) {
    char* action = kActionAt(list, a);
    if (action == nullptr || Field<std::uint8_t>(action, 0x60) != kTrainAction ||
        g_actions.find(action) == g_actions.end()) {
      continue;
    }
    std::vector<Run> runs;
    for (std::int32_t i = 0; i < Field<std::int32_t>(action, 0x74); ++i) {
      const char* entry = EntryAt(action, i);
      if (entry == nullptr || Field<std::uint8_t>(entry, 0x11) != 0) {
        continue;
      }
      const std::int32_t proto = *reinterpret_cast<const std::int32_t*>(entry);
      if (!runs.empty() && runs.back().proto == proto) {
        ++runs.back().count;
      } else {
        runs.push_back({proto, 1});
      }
    }
    if (!runs.empty()) {
      runsById[Field<std::int32_t>(action, 0x08)] = std::move(runs);
    }
  }
  if (runsById.empty()) {
    return stockCount;
  }
  bool split = false;
  for (std::int32_t i = 0; i < arr->count; ++i) {
    QueueItem& item = arr->data[i];
    const auto it = item.actionType == kTrainAction ? runsById.find(item.actionId) : runsById.end();
    if (it == runsById.end()) {
      continue;
    }
    if (it->second.size() == 1) {
      item.protoId = it->second[0].proto;
    } else {
      split = true;
    }
  }
  if (!split) {
    return arr->count;
  }
  std::vector<QueueItem> rebuilt;
  rebuilt.reserve(static_cast<std::size_t>(arr->count) + 4);
  for (std::int32_t i = 0; i < arr->count; ++i) {
    const QueueItem& item = arr->data[i];
    const auto it = item.actionType == kTrainAction ? runsById.find(item.actionId) : runsById.end();
    if (it == runsById.end() || it->second.size() < 2) {
      rebuilt.push_back(item);
      continue;
    }
    bool firstRun = true;
    for (const Run& run : it->second) {
      QueueItem part = item;
      part.protoId = run.proto;
      part.count = run.count;
      if (!firstRun) {
        part.progress = 0.0f;
      }
      firstRun = false;
      rebuilt.push_back(part);
    }
  }
  const auto newCount = static_cast<std::int32_t>(rebuilt.size());
  if (!kQueueResize(arr, newCount, 0) || arr->data == nullptr) {
    return arr->count;
  }
  for (std::int32_t i = 0; i < newCount; ++i) {
    arr->data[i] = rebuilt[static_cast<std::size_t>(i)];
  }
  arr->count = newCount;
  return newCount;
}

namespace uhc {

Outcome ApplyRoundRobinTrain(const Config& config) {
  const Config::Args* args = config.First("roundRobinTrain");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  g_log = false;
  g_logLines = 0;
  for (const std::string& arg : *args) {
    if (SameAsciiI(arg, "log")) {
      g_log = true;
    } else {
      Log(L"roundRobinTrain: ignoring unknown option \"%hs\"", arg.c_str());
    }
  }

  if (!VerifyAll("roundRobinTrain",
                 {&sites::kRoundRobinSpawnHead, &sites::kRoundRobinSpawnEntryOffset, &sites::kRoundRobinSpawnCall,
                  &sites::kRoundRobinTechActivateHead, &sites::kRoundRobinTechUnresearchHead,
                  &sites::kRoundRobinQueueBarCall, &sites::kRoundRobinTrainPanelCall,
                  &sites::kRoundRobinQueueBuilderHead, &sites::kRoundRobinQueueResize, &sites::kRoundRobinTrainCount,
                  &sites::kRoundRobinPlaceUnit, &sites::kRoundRobinDestroyUnit, &sites::kRoundRobinUnitStance,
                  &sites::kRoundRobinUnitBirth, &sites::kRoundRobinActionOrderId, &sites::kRoundRobinTrainNotify,
                  &sites::kRoundRobinTechNodeGet, &sites::kActionListAt, &sites::kKbQueuedAdd,
                  &sites::kKbQueuedRemove, &sites::kTechActive, &sites::kTechByName, &sites::kIdListAppend,
                  &sites::kGatherPointOrder, &sites::kPlayerProtoEntry, &sites::kProtoById, &sites::kUnitCreate})) {
    return Outcome::kFailed;
  }

  if (!AddCivTagNodeHandler("RoundRobinBlockTrain", ReadRoundRobinTag) || !AddWorldTick(OnWorldTick) ||
      !AddTrainEnqueueObserver("roundRobinTrain", OnEnqueued) ||
      !AddTrainEntryCancelObserver("roundRobinTrain", OnEntryCancelled) ||
      !AddTrainActionCancelObserver("roundRobinTrain", OnActionCancelled)) {
    return Outcome::kFailed;
  }
  AddTrainPointsFilter(PointsFilter);

  if (!WriteJmp(kSpawnHead, reinterpret_cast<const void*>(&UhcRoundRobinSpawnHook), 7) ||
      !WriteJmp(kTechActivateHead, reinterpret_cast<const void*>(&UhcRoundRobinTechActivateHook), 10) ||
      !WriteJmp(kTechUnresearchHead, reinterpret_cast<const void*>(&UhcRoundRobinTechUnresearchHook), 10) ||
      !WriteCall(kQueueBarCall, reinterpret_cast<const void*>(&UhcRoundRobinQueueBarHook)) ||
      !WriteCall(kTrainPanelCall, reinterpret_cast<const void*>(&UhcRoundRobinTrainPanelHook))) {
    return Outcome::kFailed;
  }

  Log(L"roundRobinTrain: applied%ls", g_log ? L" (log)" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
