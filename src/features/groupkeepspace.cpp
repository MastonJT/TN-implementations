// groupKeepsPace: a group of the listed units walks on after an order instead of forming up again first.
//
// Stock: after every order the group takes its formation again, turned to its new direction, so after a turn of 90
// degrees a line of units walks round itself to be a line again. The game hands the slots out so that every member walks
// about as far as the others (FUN_004FB634: the least spread of the distances, not the least distance), and they cross
// each other. While a member is more than about 2 m behind its slot (bit 7 of [[group+4]]), the group's pace is
// multiplied by 0.8333 (0x4FAAA5 in FUN_004FAA5D); a member whose slot lies behind it walks at 0.6 of that (0x6A9DAF in
// FUN_004FA03B) until the slot reaches it. A unit with a large radius has far slots and a slow one takes long to cover
// them, so a group that turns twice crawls all the way.
//
// groupKeepsPace: when every member of the group is listed, each takes the slot near it, the formation also may lie a
// quarter turn round (UhcGroupNearSlots), the group is not slowed, and a member that is ahead waits at 0.7 of its pace.
// When two members cross on their own ways, stock holds one for 0.5 s (FUN_009DF2FD); here for 0.1 s, and again while
// the way is not free. That matters most when the orders follow each other: with a turn every 3 s a camel stood still 9
// to 10 % of the time, now 2 to 3 %. A group with any other unit moves as stock. Measured in game (12 of each round
// three corners, until all walk in step again after a turn of 90 degrees): 3.2 to 3.3 s before for the gatling camels,
// 0.3 to 2.6 s now; MEZamburak 1.8 to 2.1 s before, 0.4 to 1.5 s now; Jamal, for comparison, 1.7 to 2.8 s or not before
// the next order.
// A unit with a tactic Limber counts as listed only while it is in it: deployed, it moves in a group as the game's own cannons do,
// in every respect, and so does the whole group while one of its members is deployed.
// A listed unit with one tactic starts its attack 2 m before its range, as infantry does, and goes the rest by itself. Stock
// waits until artillery is 0.1 m inside it (FUN_00943ACD), which is for a cannon that deploys where it stands; a walk that ends
// a little short of that leaves a unit that has nothing to deploy standing there for good. Of 56 one-mode Cohetes and
// Mussaks, each sent to a House 85 m away, 9 never hit it; with this all did.
// A group with a team in it that stands ahead of its unit (towTurn, or `inTow` for a team that is one model with its piece)
// keeps its rows farther apart while that unit is in tow, also beside other units: SpreadRows.
// Hooks: hooks/grouppace_hooks.asm.
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "../evenpace.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../unittypes.h"
#include "towbend.h"
#include "towturn.h"

extern "C" {
void UhcGroupWaitPaceHook();
void UhcGroupAheadPaceHook();
void UhcGroupAssignHook();
void UhcGroupPlacedHook();
void UhcGroupHoldHook();
void UhcGroupStartsWorkHook();
float g_groupAheadFactor = 0.7f;  // stock 0.6; read by the hook
float g_groupHold = 0.1f;         // stock 0.5 s; read by the hook
}

namespace {

constexpr std::int32_t kMaxSlots = 96;             // the engine's own limit in FUN_004FB634
constexpr std::uint32_t kSlotSize = 0x3C;          // +0 member, +4 kind of unit, +18h place
constexpr int kMaxPasses = 16;
constexpr float kInPlace = 0.25f;                  // square metres a member: nearer than this, nobody changes slots
constexpr float kSwapGain = 0.25f;                 // square metres two members must gain by changing slots
constexpr float kTurnedShare = 0.7f;               // the quarter turn must be this much better
constexpr float kLongTeam = 1.0f;                  // metres ahead of its unit: a team that reaches the row before it
constexpr float kNose = 1.5f, kTail = 2.6f;        // metres: the horse ahead of that point, and the piece behind its unit
constexpr float kBody = 0.7f, kRoom = 0.4f;        // the same for any other unit, and the air between two rows
constexpr float kRow = 0.8f;                       // metres: places nearer to each other than this are in one row
constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world

// How far a unit's model goes from the unit's spot: ahead of it and behind it. ahead 0: any unit without a team.
struct Length {
  float ahead, behind;
};
struct Tow {
  std::string proto;
  Length length;
};

std::vector<std::string> g_protos;
std::vector<Tow> g_tows;                          // the units with inTow
std::unordered_map<std::int32_t, bool> g_listed;  // proto ID -> in the list

template <typename T>
T Field(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

void ResetForDataLoad(char*) { g_listed.clear(); }

bool Listed(const char* unit) {
  const char* proto = Field<const char*>(unit, 0x5C);
  if (proto == nullptr) {
    return false;
  }
  const auto [entry, added] = g_listed.try_emplace(Field<std::int32_t>(proto, 0x04), false);
  if (added) {
    const char* name = Field<const char*>(proto, 0x10);
    for (const std::string& listed : g_protos) {
      entry->second = entry->second || (name != nullptr && _stricmp(listed.c_str(), name) == 0);
    }
  }
  return entry->second;
}

// In its tactic Limber, or in any if it has none of that name.
bool InTow(const char* unit) {
  const char* manager = Field<const char*>(unit, 0x58);
  return manager != nullptr && uhc::towbend::InTow(unit, manager);
}

// The units of a group that the key moves its own way: listed, and not deployed.
bool AllListed(const std::int32_t* ids, std::int32_t count) {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  const char* world = game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
  if (world == nullptr || ids == nullptr) {
    return false;
  }
  bool any = false;
  for (std::int32_t i = 0; i < count; ++i) {
    const std::int32_t id = ids[i];
    if (id < 0 || (id & 0x3FFFF) >= Field<std::int32_t>(world, 0x10)) {
      continue;
    }
    const char* unit = Field<const char* const*>(world, 0x0C)[id & 0x3FFFF];
    if (unit == nullptr || Field<std::int32_t>(unit, 0x10) != id) {
      continue;  // a dead member, not yet out of the list
    }
    if (!Listed(unit) || !InTow(unit)) {
      return false;
    }
    any = true;
  }
  return any;
}

// The model of a unit with its team, towTurn's or that of inTow; 0 ahead for any other unit, and for a deployed one.
Length TeamLength(const char* unit) {
  if (!InTow(unit)) {
    return {0.0f, kBody};
  }
  const float reach = uhc::towturn::Reach(unit);
  if (reach > kLongTeam) {
    return {reach + kNose, kTail};
  }
  const char* proto = g_tows.empty() ? nullptr : Field<const char*>(unit, 0x5C);
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  for (const Tow& tow : g_tows) {
    if (name != nullptr && _stricmp(tow.proto.c_str(), name) == 0) {
      return tow.length;
    }
  }
  return {0.0f, kBody};
}

struct Place {
  float x, z;
};

// The rows of a group with teams in it, far enough apart: the game puts them some 3.2 m from each other, a piece with its
// horse is 6.5 m long, and the horse would walk in the piece before it. `deep` is each place along the group's way and
// `length` the model of the unit in it; the answer is how far each place goes forward.
void SpreadRows(const float* deep, const Length* length, std::int32_t count, float* forward) {
  std::int32_t order[kMaxSlots];
  for (std::int32_t i = 0; i < count; ++i) {
    std::int32_t at = i;
    for (; at > 0 && deep[order[at - 1]] > deep[i]; --at) {
      order[at] = order[at - 1];
    }
    order[at] = i;
  }
  float more = 0.0f, sum = 0.0f, ahead = 0.0f;  // of the row that is being read: its longest team
  for (std::int32_t begin = 0, end; begin < count; begin = end) {
    float longest = 0.0f, behind = kBody;
    for (end = begin; end < count && deep[order[end]] - deep[order[begin]] < kRow; ++end) {
      const Length& its = length[order[end]];
      longest = its.ahead > longest ? its.ahead : longest;
      behind = its.behind > behind ? its.behind : behind;
    }
    if (begin > 0 && ahead > 0.0f) {
      const float gap = deep[order[begin]] - deep[order[begin - 1]], need = ahead + kRoom + behind;
      more += need > gap ? need - gap : 0.0f;
    }
    for (std::int32_t i = begin; i < end; ++i) {
      forward[order[i]] = more;
      sum += more;
    }
    ahead = longest;
  }
  for (std::int32_t i = 0; i < count; ++i) {
    forward[i] -= sum / static_cast<float>(count);  // about the same spot
  }
}

}  // namespace

// 1: every member of the group is listed and none is deployed.
extern "C" int __stdcall UhcGroupKeepsPace(const char* group) {
  return AllListed(Field<const std::int32_t*>(group, 0x98), Field<std::int32_t>(group, 0x9C)) ? 1 : 0;
}

// 1: a listed unit with one tactic, for the range at which its attack starts.
extern "C" int __stdcall UhcGroupSoonAttacks(const char* unit) {
  const char* proto = Field<const char*>(unit, 0x5C);
  const char* tactics = proto == nullptr ? nullptr : Field<const char*>(proto, 0x44);
  return tactics != nullptr && Field<std::int32_t>(tactics, 0x14) == 1 && Listed(unit) ? 1 : 0;
}

// The slots of a listed group, once they were handed out or put in place (every update of a group that walks). Stock
// turns the formation with the group, so after a turn of 90 degrees a line of camels walks round itself to be a line
// again. Here the formation also may lie a quarter turn round, and the members change slots two by two, while that
// shortens their ways (the sum of the squares, so nobody is left with a long one): after such a turn they all just walk
// on. Nothing is kept from one update to the next: the members' own places decide, and they come nearer to the choice.
extern "C" void __stdcall UhcGroupNearSlots(char* group) {
  const bool listed = UhcGroupKeepsPace(group) != 0;
  char* plan = Field<char*>(group, 0xB4);
  char* placed = Field<char*>(group, 0xC0);
  const std::int32_t count = Field<std::int32_t>(group, 0xB8);
  if (plan == nullptr || placed == nullptr || count < 2 || count > kMaxSlots || count != Field<std::int32_t>(group, 0xC4)) {
    return;
  }
  const char* world = Field<const char*>(*reinterpret_cast<const char* const*>(kGameGlobal), 0x13C);
  Place at[kMaxSlots];         // the member that holds the slot at entry
  Place slots[2][kMaxSlots];   // as placed, and a quarter turn round the group's spot
  std::int32_t holds[2][kMaxSlots];
  const Place centre = {Field<float>(group, 0x14), Field<float>(group, 0x1C)};
  const Place ahead = {Field<float>(group, 0x20), Field<float>(group, 0x28)};  // the group's way
  float deep[kMaxSlots];
  Length length[kMaxSlots];
  bool teams = false;
  for (std::int32_t i = 0; i < count; ++i) {
    const std::int32_t id = Field<std::int32_t>(placed, i * kSlotSize);
    const char* unit = id < 0 || (id & 0x3FFFF) >= Field<std::int32_t>(world, 0x10)
                           ? nullptr
                           : Field<const char* const*>(world, 0x0C)[id & 0x3FFFF];
    if (unit == nullptr || Field<std::int32_t>(unit, 0x10) != id || Field<std::int32_t>(plan, i * kSlotSize) != id) {
      return;  // not handed out yet: this runs again when they are
    }
    at[i] = {Field<float>(unit, 0x14), Field<float>(unit, 0x1C)};
    slots[0][i] = {Field<float>(placed, i * kSlotSize + 0x18), Field<float>(placed, i * kSlotSize + 0x20)};
    slots[1][i] = {centre.x + (slots[0][i].z - centre.z), centre.z - (slots[0][i].x - centre.x)};
    holds[0][i] = holds[1][i] = i;
    deep[i] = (slots[0][i].x - centre.x) * ahead.x + (slots[0][i].z - centre.z) * ahead.z;
    length[i] = TeamLength(unit);
    teams = teams || length[i].ahead > 0.0f;
  }
  if (!listed && !teams) {
    return;
  }
  if (teams) {  // always in rows that face the way, never as a column
    float forward[kMaxSlots];
    SpreadRows(deep, length, count, forward);
    for (std::int32_t i = 0; i < count; ++i) {
      slots[0][i].x += ahead.x * forward[i];
      slots[0][i].z += ahead.z * forward[i];
    }
  }
  const auto way = [&](int turned, std::int32_t slot, std::int32_t member) {
    const float dx = slots[turned][slot].x - at[member].x;
    const float dz = slots[turned][slot].z - at[member].z;
    return dx * dx + dz * dz;
  };
  float sum[2] = {0.0f, 0.0f};
  const auto total = [&](int turned) {
    sum[turned] = 0.0f;
    for (std::int32_t i = 0; i < count; ++i) {
      sum[turned] += way(turned, i, holds[turned][i]);
    }
  };
  total(0);
  total(1);
  if (listed && (sum[0] < sum[1] ? sum[0] : sum[1]) > kInPlace * static_cast<float>(count)) {
    for (int turned = 0; turned < 2; ++turned) {
      std::int32_t* held = holds[turned];
      bool changed = true;
      for (int pass = 0; changed && pass < kMaxPasses; ++pass) {
        changed = false;
        for (std::int32_t i = 0; i < count; ++i) {
          for (std::int32_t j = i + 1; j < count; ++j) {
            if (way(turned, i, held[i]) + way(turned, j, held[j]) >
                    way(turned, i, held[j]) + way(turned, j, held[i]) + kSwapGain &&
                Field<std::int32_t>(plan, i * kSlotSize + 0x04) == Field<std::int32_t>(plan, j * kSlotSize + 0x04) &&
                Field<std::int32_t>(plan, i * kSlotSize + 0x30) == Field<std::int32_t>(plan, j * kSlotSize + 0x30)) {
              std::swap(held[i], held[j]);  // both slots are for the same kind of unit
              changed = true;
            }
          }
        }
      }
      total(turned);
    }
  }
  const int turned = listed && !teams && sum[1] < kTurnedShare * sum[0] ? 1 : 0;
  std::int32_t ids[kMaxSlots];
  for (std::int32_t i = 0; i < count; ++i) {
    ids[i] = Field<std::int32_t>(placed, holds[turned][i] * kSlotSize);
  }
  for (std::int32_t i = 0; i < count; ++i) {
    *reinterpret_cast<std::int32_t*>(plan + i * kSlotSize) = ids[i];
    *reinterpret_cast<std::int32_t*>(placed + i * kSlotSize) = ids[i];
    *reinterpret_cast<float*>(placed + i * kSlotSize + 0x18) = slots[turned][i].x;
    *reinterpret_cast<float*>(placed + i * kSlotSize + 0x20) = slots[turned][i].z;
  }
}

namespace uhc {

Outcome ApplyGroupKeepsPace(const Config& config) {
  const auto* entries = config.All("groupKeepsPace");
  if (entries == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const auto& line : *entries) {
    std::size_t protos = 0;
    while (protos < line.size() && _stricmp(line[protos].c_str(), "inTow") != 0) {
      ++protos;
    }
    if (protos < line.size()) {
      const bool whole = line.size() == protos + 3;
      const Length length = {whole ? std::strtof(line[protos + 1].c_str(), nullptr) : 0.0f,
                             whole ? std::strtof(line[protos + 2].c_str(), nullptr) : 0.0f};
      if (!(length.ahead > 0.0f && length.ahead <= 20.0f) || !(length.behind > 0.0f && length.behind <= 20.0f)) {
        Log(L"groupKeepsPace: expected inTow <metres ahead of the unit> <metres behind it>, above 0 and up to 20");
        return Outcome::kFailed;
      }
      for (std::size_t i = 0; i < protos; ++i) {
        g_tows.push_back({line[i], length});
      }
    }
    g_protos.insert(g_protos.end(), line.begin(), line.begin() + protos);
  }
  if (g_protos.empty()) {
    Log(L"groupKeepsPace: expected <proto> [<proto> ...] [inTow <metres ahead> <metres behind>]");
    return Outcome::kFailed;
  }
  if (!VerifyAll("groupKeepsPace", {&sites::kGroupWaitPace, &sites::kGroupAheadPace, &sites::kGroupAssignSlots,
                                   &sites::kGroupPlaceSlots, &sites::kGroupHoldMember, &sites::kGroupStartsWork}) ||
      !OnDatabaseLoad(&ResetForDataLoad) || !AddEvenPace("groupKeepsPace", &Listed) ||
      !WriteJmp(0x004FAAA5, reinterpret_cast<const void*>(&UhcGroupWaitPaceHook), 0x10) ||
      !WriteJmp(0x006A9DAF, reinterpret_cast<const void*>(&UhcGroupAheadPaceHook), 6) ||
      !WriteCall(0x004FB50F, reinterpret_cast<const void*>(&UhcGroupAssignHook)) ||
      !WriteJmp(0x004FBBED, reinterpret_cast<const void*>(&UhcGroupPlacedHook), 5) ||
      !WriteJmp(0x009DF2FD, reinterpret_cast<const void*>(&UhcGroupHoldHook), 8) ||
      !WriteJmp(0x00943E3A, reinterpret_cast<const void*>(&UhcGroupStartsWorkHook), 0x0E)) {
    return Outcome::kFailed;
  }
  for (const std::string& proto : g_protos) {
    Log(L"groupKeepsPace: %hs", proto.c_str());
  }
  for (const Tow& tow : g_tows) {
    Log(L"groupKeepsPace: %hs in tow is %.1f m ahead of its spot and %.1f m behind it", tow.proto.c_str(), tow.length.ahead,
        tow.length.behind);
  }
  return Outcome::kApplied;
}

}  // namespace uhc
