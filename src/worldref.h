// Which match a feature's memory belongs to: `uhc::WorldRef g_world;`, compared with and assigned from the world's
// pointer as a plain `const char*` would be.
//
// The pointer alone does not tell two matches apart. A multiplayer match starts with a world that is updated once at
// time 0 and is then built again: the second one lands at the first one's address on one PC and somewhere else on
// another, by chance of the heap. A feature that forgot what it knew only when the pointer changed did so on one PC
// and not on the other, so its scans ran at different steps and the match went out of sync. A match loaded over
// another has the same problem. The data is loaded for every world, on every PC, so the number of loads tells.
// startup.cpp calls CountDatabaseLoads() once, after the features: without it the number stays at 0.
#pragma once

#include <cstdint>

#include "unittypes.h"

namespace uhc {

class WorldRef {
 public:
  WorldRef() = default;
  WorldRef(const void* world) : world_(world), load_(DatabaseLoads()) {}  // NOLINT: assigned as a pointer is

  friend bool operator==(const WorldRef& ref, const void* world) {
    return ref.world_ == world && (world == nullptr || ref.load_ == DatabaseLoads());
  }

 private:
  const void* world_ = nullptr;
  std::uint32_t load_ = 0;
};

}  // namespace uhc
