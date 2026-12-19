// An on/off switch per player for a passive ability that a proto tag gives (desperateFight, lowHitpointHeal): the tag
// says whether the proto starts with it, and a Data tech subtype turns it on or off on one player's copy of the proto
// (techsubtypes.h). Filled while the data loads and by the techs, which run again after a saved game loads; cleared on
// every data load.
#pragma once

#include <cstdint>
#include <unordered_map>

namespace uhc {

class ProtoSwitch {
 public:
  // The effect on the player's copy: `tagOn` is the tag's own state, the base of the effect. Returns the new state.
  bool Change(const char* proto, bool tagOn, float amount, std::uint8_t relativity, bool unapply) {
    using EffectValueFn = void(__cdecl*)(std::uint8_t, float*, float, float, bool);
    const std::int32_t id = Id(proto);
    const float base = tagOn ? 1.0f : 0.0f;
    auto [found, added] = copies_.try_emplace(proto, Copy{id, base});
    if (!added && found->second.id != id) {
      found->second = Copy{id, base};  // the address was another proto's copy before
    }
    reinterpret_cast<EffectValueFn>(0x007F892A)(relativity, &found->second.value, base, amount, unapply);
    return found->second.value > 0.0f;
  }

  bool On(const char* proto, bool tagOn) const {
    if (copies_.empty()) {
      return tagOn;
    }
    const auto found = copies_.find(proto);
    return found == copies_.end() || found->second.id != Id(proto) ? tagOn : found->second.value > 0.0f;
  }

  bool Empty() const { return copies_.empty(); }
  void Clear() { copies_.clear(); }

 private:
  struct Copy {
    std::int32_t id;  // the proto ID the copy had: a reused address with another ID is ignored
    float value;
  };
  static std::int32_t Id(const char* proto) { return *reinterpret_cast<const std::int32_t*>(proto + 8); }

  std::unordered_map<const char*, Copy> copies_;
};

}  // namespace uhc
