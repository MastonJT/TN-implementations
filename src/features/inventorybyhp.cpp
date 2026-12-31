// inventoryByHitpoints: a unit made by the transform command (uiTransformSelectedUnit) whose proto has the tag
// <InventoryByHitpoints/> holds its InitialResource times the share of hit points of the unit it replaces.
//
// The command's per-unit execute FUN_007D64F7 creates the new unit (0x498ACC, which seeds the inventory from the
// proto: inventory at [[unit+B4h]+94h], its resource list at +4), completes it when the old one was built, then
// reads the old unit's share of hit points (0x45F295, 0x7D66C4) and gives it to the new one (0x9C738B, the call at
// 0x7D66D6), and only then removes the old unit. The hook replaces that last call: the stock function first, then,
// for a tagged proto, the resource list scaled by the same share with the game's own 0x480B94. A building whose
// construction is not finished has few hit points, so it gives little. More than all the hit points counts as all.
//
// The proto IDs are read once, while protos load, and are the same for every player. The amount is in the unit's
// own inventory, which a saved game keeps. It runs inside the network command, on every machine alike.
#include <cstdint>
#include <cstring>
#include <string>
#include <unordered_set>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../prototags.h"

namespace {

constexpr int kMaxLogLines = 200;

using SetHpShareFn = void(__thiscall*)(char* unit, float share);
using ResListScaleFn = void(__thiscall*)(char* list, float factor);
const auto kSetHpShare = reinterpret_cast<SetHpShareFn>(0x009C738B);
const auto kResListScale = reinterpret_cast<ResListScaleFn>(0x00480B94);

std::unordered_set<std::int32_t> g_protos;  // filled while protos load, read-only after
bool g_log = false;
int g_logLines = 0;

template <typename T>
T Field(const char* base, std::size_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

bool __cdecl ReadTag(void*, const char*, char* proto) {
  const std::int32_t id = Field<std::int32_t>(proto, 0x08);
  g_protos.insert(id);
  if (g_log) {
    uhc::Log(L"inventoryByHitpoints: proto %d has the tag", id);
  }
  return true;
}

// Replaces the call at 0x7D66D6: ECX the new unit, the old unit's share of hit points on the stack.
void __fastcall SetHpShare(char* unit, void*, float share) {
  static bool reached = false;
  if (!reached) {
    reached = true;
    uhc::Log(L"hook reached: inventoryByHitpoints transform command (0x7D66D6)");
  }
  kSetHpShare(unit, share);
  const char* proto = Field<const char*>(unit, 0x5C);
  if (proto == nullptr || g_protos.count(Field<std::int32_t>(proto, 0x08)) == 0) {
    return;
  }
  const char* block = Field<const char*>(unit, 0xB4);
  char* inventory = block == nullptr ? nullptr : Field<char*>(block, 0x94);
  if (inventory != nullptr && share < 1.0f) {
    kResListScale(inventory + 4, share < 0.0f ? 0.0f : share);
  }
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    uhc::Log(L"inventoryByHitpoints: unit %d of proto %d holds %.4g of its resources%ls",
             Field<std::int32_t>(unit, 0x10), Field<std::int32_t>(proto, 0x08),
             static_cast<double>(share < 1.0f ? share : 1.0f), inventory == nullptr ? L" (it has none)" : L"");
  }
}

}  // namespace

namespace uhc {

Outcome ApplyInventoryByHitpoints(const Config& config) {
  const Config::Args* args = config.First("inventoryByHitpoints");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") != 0) {
      Log(L"inventoryByHitpoints: unknown option %hs; feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
    g_log = true;
  }
  if (!VerifyAll("inventoryByHitpoints",
                 {&sites::kXformHpShareRead, &sites::kXformHpShareCall, &sites::kResListScale}) ||
      !AddProtoTagHandler("InventoryByHitpoints", &ReadTag) ||
      !WriteCall(sites::kXformHpShareCall.va, reinterpret_cast<const void*>(&SetHpShare))) {
    return Outcome::kFailed;
  }
  Log(L"inventoryByHitpoints: a unit of a proto with the tag InventoryByHitpoints, made by the transform command, "
      L"holds its resources times the hit points left (every player needs the same line)");
  return Outcome::kApplied;
}

}  // namespace uhc
