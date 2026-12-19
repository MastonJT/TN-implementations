// trainTimeIncrease [log]: a unit takes longer to train, or to spawn from a Maintain action, the more of it the
// player already has.
//
//   <TrainTimeIncrease>10</TrainTimeIncrease>                       in a proto: +10 % per unit of it the player has
//   <TrainTimeIncrease max="100" unittype="AbstractInfantry">5</TrainTimeIncrease>
//
// The text is the increase in percent per counted unit (0 to 1000). The train time is
// TrainPoints x (1 + text / 100 x count), the increase capped at max percent when max is given. The count is the
// player's living units of the proto itself, or of `unittype` (an abstract type or another proto) when given; units
// still queued or in training do not count, so the unit being trained never counts itself. It comes from the
// player's KB count 0x4C846D(kb [player+80h], player ID, type, state 2 (alive), 0), the backend of XS kbUnitCount,
// which the tech prerequisite TypeCount also reads in the simulation.
//
// Where it acts.
//  - Train: every queued unit (or block) is its own Train action (vtable 0xB98388) and the enqueue stores its points
//    in [action+64h] once (trainqueue.h). At the enqueue's tail this key multiplies them by the factor of the moment.
//  - Maintain (a building that spawns units on its own): the cycle start FUN_009E2829 stores count x TrainPoints in
//    [action+6Ch] when a cycle begins; the hook at 0x9E2A42, where its paths join (hooks/traintimeincrease_hooks.asm),
//    multiplies them by the factor of the moment. A cycle begins after each spawn, so the unit just made counts.
// With liveBuildingWorkRate, whose refreshes ask the train and Maintain points filters on every tick of their update,
// the factor is the current one instead: a unit waiting in the queue, in training or in a cycle slows down as soon as
// the player gets another, and speeds up again when one dies. The progress is kept in points, so the bar moves back
// when the time grows, as it does for a TrainPoints tech under that key. Units that are not trained (shipments, free
// units) are not changed. The rollover's train time still shows the proto's TrainPoints.
//
// Order: the enqueue observers and the filters run in the order of kFeatures. This key goes after the other Train
// queue keys (roundRobinTrain, increasingTrainBlocks), so it scales the time they give: a block's whole time.
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdlib>
#include <cwchar>
#include <cwctype>
#include <string>
#include <unordered_map>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../prototags.h"
#include "../trainqueue.h"

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +140h the database
constexpr std::size_t kTypeNames = 0x190;           // the database's unit type name table (protos and abstract types)
constexpr std::int32_t kStateAlive = 2;
constexpr int kMaxLines = 400;

using XmlAttributeFn = bool(__thiscall*)(const void* node, const char* name, const void** out);
using XmlTextFn = const char*(__thiscall*)(const void* text);
using NameBucketFn = std::int32_t(__thiscall*)(const void* table, const char* name);
using NameFindFn = bool(__thiscall*)(const void* table, const char* name, std::int32_t bucket, std::int32_t* id);
using KbCountFn = std::int32_t(__thiscall*)(const void* kb, std::int32_t player, std::int32_t type,
                                            std::int32_t state, std::int32_t unique);

const auto kXmlAttribute = reinterpret_cast<XmlAttributeFn>(0x00598F37);
const auto kXmlText = reinterpret_cast<XmlTextFn>(0x00402733);
const auto kNameBucket = reinterpret_cast<NameBucketFn>(0x0058E685);
const auto kNameFind = reinterpret_cast<NameFindFn>(0x0040295B);
const auto kKbCount = reinterpret_cast<KbCountFn>(0x004C846D);

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

struct Tag {
  float percent = 0.0f;   // per counted unit
  float max = -1.0f;      // cap on the whole increase, in percent; < 0: none
  std::string typeName;   // empty: the proto itself
  std::int32_t type = -1; // the counted type, resolved on first use
  bool resolved = false;
};

// By proto ID, read with the protos: the same on every machine. The game reads its data once per run; a proto read
// again overwrites its entry. (No OnDatabaseLoad: another DLL may already hold its hook site.)
std::unordered_map<std::int32_t, Tag> g_tags;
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

const char* ProtoName(const char* proto) {
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name == nullptr ? "?" : name;
}

const char* Database() {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  return game == nullptr ? nullptr : Field<const char*>(game, 0x140);
}

bool Number(const char* text, double low, double high, float* out) {
  if (text == nullptr) {
    return false;
  }
  char* end = nullptr;
  const double value = std::strtod(text, &end);
  while (end != nullptr && (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n')) {
    ++end;
  }
  if (end == text || end == nullptr || *end != '\0' || !std::isfinite(value) || value < low || value > high) {
    return false;
  }
  *out = static_cast<float>(value);
  return true;
}

const char* Attribute(const char* node, const char* name) {
  const void* text = nullptr;
  return kXmlAttribute(node, name, &text) && text != nullptr ? kXmlText(text) : nullptr;
}

bool __cdecl ReadTag(void*, const char* node, char* proto) {
  std::string value;
  for (const wchar_t* c = Field<const wchar_t*>(node, 0x14); c != nullptr && *c != L'\0'; ++c) {
    if (!std::iswspace(*c)) {
      value += static_cast<char>(*c);
    }
  }
  Tag tag;
  const char* max = Attribute(node, "max");
  const char* type = Attribute(node, "unittype");
  if (!Number(value.c_str(), 0.0, 1000.0, &tag.percent) || (max != nullptr && !Number(max, 0.0, 100000.0, &tag.max))) {
    uhc::Log(L"trainTimeIncrease: proto %hs: expected <TrainTimeIncrease max=\"percent\" unittype=\"type\">percent"
             L"</TrainTimeIncrease>, a percent per unit from 0 to 1000; the tag is ignored",
             ProtoName(proto));
    return true;
  }
  if (type != nullptr) {
    tag.typeName = type;
  }
  g_tags[Field<std::int32_t>(proto, 8)] = tag;
  Line(L"trainTimeIncrease: proto %hs trains %g %% slower per %hs the player has%ls", ProtoName(proto),
       static_cast<double>(tag.percent), tag.typeName.empty() ? ProtoName(proto) : tag.typeName.c_str(),
       tag.max >= 0.0f ? L" (capped)" : L"");
  return true;
}

// The counted type: the proto itself, or the unittype attribute through the database's name table.
std::int32_t CountedType(std::int32_t protoId, Tag& tag) {
  if (!tag.resolved) {
    tag.resolved = true;
    tag.type = protoId;
    if (!tag.typeName.empty()) {
      const char* db = Database();
      std::int32_t id = -1;
      const char* names = db == nullptr ? nullptr : db + kTypeNames;
      if (names == nullptr ||
          !kNameFind(names, tag.typeName.c_str(), kNameBucket(names, tag.typeName.c_str()), &id) || id < 0) {
        uhc::Log(L"trainTimeIncrease: unknown unittype \"%hs\" on proto %d; it counts the proto itself",
                 tag.typeName.c_str(), protoId);
        id = protoId;
      }
      tag.type = id;
    }
  }
  return tag.type;
}

// The factor for a unit of protoId made by `trainer`, or 1 when it is not tagged. `count` receives the counted units.
float Factor(const char* trainer, std::int32_t protoId, std::int32_t* count) {
  *count = 0;
  const char* player = trainer == nullptr ? nullptr : Field<const char*>(trainer, 0x44);
  if (g_tags.empty() || player == nullptr) {
    return 1.0f;
  }
  const auto found = g_tags.find(protoId);
  const void* kb = Field<const void*>(player, 0x80);
  if (found == g_tags.end() || kb == nullptr) {
    return 1.0f;
  }
  Tag& tag = found->second;
  *count = kKbCount(kb, Field<std::int32_t>(player, 0), CountedType(protoId, tag), kStateAlive, 0);
  if (*count <= 0) {
    return 1.0f;
  }
  float increase = tag.percent * static_cast<float>(*count);
  if (tag.max >= 0.0f && increase > tag.max) {
    increase = tag.max;
  }
  return 1.0f + increase / 100.0f;
}

// A Train action: its first entry's proto ([[a+70h]], entry count [a+74h]) and its trainer [a+10h].
float TrainFactor(const char* action, std::int32_t* proto, std::int32_t* count) {
  *count = 0;
  const std::int32_t* entries = Field<const std::int32_t*>(action, 0x70);
  if (Field<std::int32_t>(action, 0x74) <= 0 || entries == nullptr) {
    return 1.0f;
  }
  *proto = entries[0];
  return Factor(Field<const char*>(action, 0x10), entries[0], count);
}

// A Maintain action: the proto [a+64h], units per cycle [a+68h], the trainer [a+10h].
float MaintainFactor(const char* action, std::int32_t* count) {
  *count = 0;
  if (Field<std::int32_t>(action, 0x68) <= 0) {
    return 1.0f;  // stock stores 0 points for an empty cycle (done at once): left alone
  }
  return Factor(Field<const char*>(action, 0x10), Field<std::int32_t>(action, 0x64), count);
}

const char* Owner(const char* action) {
  const char* trainer = Field<const char*>(action, 0x10);
  return trainer == nullptr ? nullptr : Field<const char*>(trainer, 0x44);
}

void OnEnqueued(char* action, char* player, std::int32_t added) {
  if (added <= 0) {
    return;
  }
  std::int32_t proto = -1;
  std::int32_t count = 0;
  const float factor = TrainFactor(action, &proto, &count);
  if (factor == 1.0f) {
    return;
  }
  const float before = Field<float>(action, 0x64);
  *reinterpret_cast<float*>(action + 0x64) = before * factor;
  Line(L"trainTimeIncrease: p%d queued proto %d with %d counted: %.1f train points, not %.1f (x%.3f)",
       Field<std::int32_t>(player, 0), proto, count, static_cast<double>(before * factor),
       static_cast<double>(before), static_cast<double>(factor));
}

float PointsFilter(const char* action, float points) {
  std::int32_t proto = -1;
  std::int32_t count = 0;
  return points * TrainFactor(action, &proto, &count);
}

float MaintainFilter(const char* action, float points) {
  std::int32_t count = 0;
  return points * MaintainFactor(action, &count);
}

}  // namespace

extern "C" {
void UhcTtiMaintainCycleStartHook();

// From the hook at the end of the Maintain cycle start: [action+6Ch] holds the cycle's stock points.
void __stdcall UhcTtiMaintainCycleStart(char* action) {
  std::int32_t count = 0;
  const float factor = MaintainFactor(action, &count);
  if (factor == 1.0f) {
    return;
  }
  const float before = Field<float>(action, 0x6C);
  *reinterpret_cast<float*>(action + 0x6C) = before * factor;
  const char* player = Owner(action);
  Line(L"trainTimeIncrease: p%d Maintain cycle of %d proto %d with %d counted: %.1f train points, not %.1f (x%.3f)",
       player == nullptr ? -1 : Field<std::int32_t>(player, 0), Field<std::int32_t>(action, 0x68),
       Field<std::int32_t>(action, 0x64), count, static_cast<double>(before * factor), static_cast<double>(before),
       static_cast<double>(factor));
}
}

namespace {

// xor edx,edx / mov [esi+70h],edx / mov [esi+74h],edx: the join after the Maintain cycle start sets [esi+6Ch].
// Also in tools/gen_sites.py as MaintainCycleStartTail; read here from a modded build's exe (code identical to the stock
// MaintainPointsSet before it) until sites.h is regenerated from the stock exe, then use sites::kMaintainCycleStartTail.
constexpr std::uint8_t kCycleStartTailBytes[] = {0x33, 0xD2, 0x89, 0x56, 0x70, 0x89, 0x56, 0x74};
constexpr uhc::Site kCycleStartTail{"MaintainCycleStartTail", 0x009E2A42, kCycleStartTailBytes,
                                    sizeof(kCycleStartTailBytes)};

}  // namespace

namespace uhc {

Outcome ApplyTrainTimeIncrease(const Config& config) {
  const Config::Args* args = config.First("trainTimeIncrease");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") != 0) {
      Log(L"trainTimeIncrease: unexpected argument %hs (only \"log\"); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
    g_log = true;
  }
  if (!VerifyAll("trainTimeIncrease", {&sites::kXmlAttribute, &sites::kXmlText, &kCycleStartTail}) ||
      !AddProtoTagHandler("TrainTimeIncrease", &ReadTag) ||
      !AddTrainEnqueueObserver("trainTimeIncrease", &OnEnqueued) ||
      !WriteJmp(kCycleStartTail.va, reinterpret_cast<const void*>(&UhcTtiMaintainCycleStartHook), 5)) {
    return Outcome::kFailed;
  }
  AddTrainPointsFilter(&PointsFilter);
  AddMaintainPointsFilter(&MaintainFilter);
  Log(L"trainTimeIncrease: units with <TrainTimeIncrease> train and spawn (Maintain) slower the more of them the player has%ls "
      L"(multiplayer unverified)",
      g_log ? L", logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
