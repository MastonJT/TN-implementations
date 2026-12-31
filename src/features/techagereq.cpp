// techAgeRequirement [log]: a tech effect changes, for the player it reaches, the age another tech requires.
//
//   <Effect type="Data" subtype="AgeRequirement" amount="-1" relativity="Absolute"><Target type="Tech">X</Target>
//
// Absolute shifts X's age by `amount` ages; Assign sets it. The ages are those of ages.xml and kbGetAge, as the
// stock AllowedAge of a unit: 0 Discovery, 1 Colonial, 2 Fortress, 3 Industrial, 4 Imperial (5 a sixth age, when
// ages.xml has one); -1 (or 0) means no age requirement. subtype="AllowedAge" on a Tech target, which stock ignores, does
// the same. A card's own <age> in the deck is not this.
//
// A tech's age is a prerequisite <TechStatus status="Active">Colonialize</TechStatus>, the indicator tech of an age
// in ages.xml. Every civ's age-up activates those (European, Asian, native, African alike), and the engine turns a
// prerequisite into an age through the same table ([db+0], the indicator tech at +20h; 0x4C5DDA), so the key does
// too. The definition holding the prerequisites is shared by all players; the key gives the player's node of X a
// private copy (src/techdefcopy.h, shared with techRenameEffect) whose prerequisite array is the database's with the
// age prerequisites removed and, for an age above 0, one new TechStatus prerequisite on that age's indicator tech.
// Every reader takes the definition through the player's node: the research gate (0x5094D8), the command panel's
// age index and mark and the rollover's red line (0x4C5DDA, 0x4C737C), LastInLine (0x94BC1D).
//
// The value is recomputed from the database's age and the effects still applied, in order, each step clamped to the
// ages of ages.xml; a removed effect (the tech's effects removed by the game) takes its entry off. A tech with
// <Flag>OrPrereqs</Flag> is left alone (an age among OR prerequisites is "or that age"). After a change the
// player's tree is set dirty, so the next world update checks every tech of that player again.
//
// A loaded game rebuilds the nodes from the database; the effect runs again in the pass after the load (the shared
// tech subtype hook lets it through), which makes the copy again.
#include <windows.h>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../techdefcopy.h"
#include "../techsubtypes.h"

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +140h database
constexpr std::uint32_t kTechStatusVtable = 0x00B9F3EC;
constexpr std::size_t kPrereqs = 0x1C;      // in a definition: the prerequisite array, its length in the byte +20h
constexpr std::size_t kPrereqCount = 0x20;
constexpr std::uint8_t kPrereqTechStatus = 1;
constexpr std::uint8_t kStatusActive = 2;
constexpr std::uint8_t kRelAbsolute = 1;
constexpr std::uint8_t kRelAssign = 3;
constexpr std::uint32_t kOrPrereqsBit = 21;
constexpr int kMaxLogLines = 400;

// The stock TechStatus prerequisite (factory 0x62156C, type 1): 10h bytes.
struct TechStatusPrereq {
  std::uint32_t vtable;
  std::uint8_t op;      // +4, 0
  std::uint8_t type;    // +5, 1
  std::uint8_t pad[2];
  std::int32_t tech;    // +8
  std::uint8_t status;  // +0Ch, 2 = active
  std::uint8_t pad2[3];
};
static_assert(sizeof(TechStatusPrereq) == 0x10, "TechStatus prerequisite");

using SetDirtyFn = void(__thiscall*)(char* root, std::int32_t playerId, bool dirty);
const auto kSetDirty = reinterpret_cast<SetDirtyFn>(0x00506A41);            // [tree+10h]: check every tech again
const auto kSetLastInLineDirty = reinterpret_cast<SetDirtyFn>(0x0094AE8C);  // [tree+11h]: LastInLine again

struct State {
  std::uint32_t generation = 0;
  std::vector<std::pair<float, std::uint8_t>> effects;  // applied, in order
  std::vector<void*> prereqs;                           // the copy's prerequisite array
  std::unique_ptr<TechStatusPrereq> agePrereq;          // ours, in that array
};
std::map<std::pair<std::int32_t, std::int32_t>, State> g_states;

bool g_log = false;
int g_logLines = 0;
std::map<std::int32_t, bool> g_orLogged;

template <typename T>
T& Field(const char* base, std::size_t offset) {
  return *reinterpret_cast<T*>(const_cast<char*>(base) + offset);
}

char* Game() { return *reinterpret_cast<char**>(kGameGlobal); }

std::wstring TechName(const char* db, std::int32_t tech) {
  const auto* names = Field<const wchar_t* const*>(db, 0x3824);
  const std::int32_t count = Field<std::int32_t>(db, 0x3828);
  if (names == nullptr || tech < 0 || tech >= count || names[tech] == nullptr) {
    return L"?";
  }
  return names[tech];
}

// The ages table of ages.xml: [db+0] the ages, [db+4] their count, each age's indicator tech at +20h.
std::int32_t AgeCount(const char* db) { return Field<std::int32_t>(db, 4); }

std::int32_t Indicator(const char* db, std::int32_t age) {
  const char* const* ages = Field<const char* const*>(db, 0);
  if (ages == nullptr || age < 0 || age >= AgeCount(db) || ages[age] == nullptr) {
    return -1;
  }
  return Field<std::int32_t>(ages[age], 0x20);
}

// The age a prerequisite stands for, or -1 when it is not "TechStatus active <an age's indicator tech>".
std::int32_t PrereqAge(const char* db, const char* prereq) {
  if (prereq == nullptr || Field<std::uint8_t>(prereq, 5) != kPrereqTechStatus ||
      Field<std::uint8_t>(prereq, 0x0C) != kStatusActive) {
    return -1;
  }
  const std::int32_t tech = Field<std::int32_t>(prereq, 8);
  for (std::int32_t age = 1; age < AgeCount(db); ++age) {
    if (Indicator(db, age) == tech) {
      return age;
    }
  }
  return -1;
}

bool HasBit(const char* node, std::uint32_t bit) {
  const auto* bits = Field<const std::uint8_t*>(node, 4);
  return bits != nullptr && Field<std::uint32_t>(node, 8) > bit && (bits[bit / 8] & (1u << (bit % 8))) != 0;
}

std::int32_t Clamp(std::int32_t age, std::int32_t count) {
  if (age < 0) {
    return 0;
  }
  return age >= count ? count - 1 : age;
}

void OnAgeRequirement(char* player, char* node, float amount, std::uint8_t relativity, bool unapply) {
  char* game = Game();
  char* db = game == nullptr ? nullptr : Field<char*>(game, 0x140);
  char* world = game == nullptr ? nullptr : Field<char*>(game, 0x13C);
  const char* def = Field<const char*>(node, 0);
  if (db == nullptr || world == nullptr || def == nullptr || AgeCount(db) < 2) {
    return;
  }
  const std::int32_t playerId = Field<std::int32_t>(player, 0);
  const std::int32_t techId = Field<std::int32_t>(def, 0);
  if (HasBit(node, kOrPrereqsBit)) {
    if (!g_orLogged[techId]) {
      g_orLogged[techId] = true;
      uhc::Log(L"techAgeRequirement: %ls (tech %d) has OrPrereqs; its age requirement is left alone", TechName(db, techId).c_str(),
               techId);
    }
    return;
  }
  if (relativity != kRelAbsolute && relativity != kRelAssign) {
    uhc::Log(L"techAgeRequirement: an effect on %ls with relativity %u (only Absolute or Assign); ignored",
             TechName(db, techId).c_str(), relativity);
    return;
  }

  const uhc::TechDefinitionCopy copy = uhc::PrivateTechDefinition(playerId, techId, node);
  if (copy.copy == nullptr || copy.base == nullptr) {
    return;
  }
  State& state = g_states[{playerId, techId}];
  if (state.generation != copy.generation) {  // a new or loaded game: what was applied belongs to an older one
    state.generation = copy.generation;
    state.effects.clear();
  }
  if (unapply) {
    bool removed = false;
    for (auto it = state.effects.begin(); it != state.effects.end(); ++it) {
      if (it->first == amount && it->second == relativity) {
        state.effects.erase(it);
        removed = true;
        break;
      }
    }
    if (!removed) {
      return;  // nothing of it here (removed already, or applied in an older game)
    }
  } else {
    state.effects.emplace_back(amount, relativity);
  }

  // The database's prerequisites, without their age ones; the highest of those is the database's age.
  const auto* basePrereqs = Field<char* const*>(copy.base, kPrereqs);
  const std::uint8_t baseCount = Field<std::uint8_t>(copy.base, kPrereqCount);
  std::vector<void*> next;
  std::int32_t baseAge = 0;
  for (std::uint8_t i = 0; i < baseCount && basePrereqs != nullptr; ++i) {
    const std::int32_t age = PrereqAge(db, basePrereqs[i]);
    if (age < 0) {
      next.push_back(basePrereqs[i]);
    } else if (age > baseAge) {
      baseAge = age;
    }
  }
  const std::int32_t count = AgeCount(db);
  std::int32_t value = baseAge;
  for (const auto& effect : state.effects) {
    const auto n = static_cast<std::int32_t>(std::lround(effect.first));
    value = Clamp(effect.second == kRelAssign ? n : value + n, count);
  }

  const std::int32_t oldAge = [&] {
    const auto* prereqs = Field<char* const*>(copy.copy, kPrereqs);
    std::int32_t age = 0;
    for (std::uint8_t i = 0; i < Field<std::uint8_t>(copy.copy, kPrereqCount) && prereqs != nullptr; ++i) {
      const std::int32_t a = PrereqAge(db, prereqs[i]);
      age = a > age ? a : age;
    }
    return age;
  }();

  if (state.effects.empty()) {  // back to the database's prerequisites
    Field<char* const*>(copy.copy, kPrereqs) = basePrereqs;
    Field<std::uint8_t>(copy.copy, kPrereqCount) = baseCount;
    state.prereqs.clear();
  } else {
    if (value > 0) {
      if (!state.agePrereq) {
        state.agePrereq = std::make_unique<TechStatusPrereq>();
      }
      TechStatusPrereq& prereq = *state.agePrereq;
      std::memset(&prereq, 0, sizeof(prereq));
      prereq.vtable = kTechStatusVtable;
      prereq.type = kPrereqTechStatus;
      prereq.tech = Indicator(db, value);
      prereq.status = kStatusActive;
      next.push_back(&prereq);
    }
    if (next.size() > 0xFF) {
      uhc::Log(L"techAgeRequirement: %ls has too many prerequisites; left alone", TechName(db, techId).c_str());
      return;
    }
    Field<void**>(copy.copy, kPrereqs) = next.empty() ? nullptr : next.data();
    Field<std::uint8_t>(copy.copy, kPrereqCount) = static_cast<std::uint8_t>(next.size());
    state.prereqs.swap(next);  // the copy points at the new buffer; the old one goes with `next`
  }
  uhc::CommitTechDefinition(node, copy);

  char* root = Field<char*>(world, 0x7C);
  if (root != nullptr) {
    kSetDirty(root, playerId, true);
    kSetLastInLineDirty(root, playerId, true);
  }
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    uhc::Log(L"techAgeRequirement: player %d: %ls (tech %d) %ls %+d %ls: age %d -> %d (database %d, %u effect(s))",
             playerId, TechName(db, techId).c_str(), techId, unapply ? L"removed" : L"applied",
             static_cast<int>(std::lround(amount)), relativity == kRelAssign ? L"Assign" : L"Absolute", oldAge, value,
             baseAge, static_cast<unsigned>(state.effects.size()));
  }
}

}  // namespace

namespace uhc {

Outcome ApplyTechAgeRequirement(const Config& config) {
  const char* key = "techAgeRequirement";
  const Config::Args* args = config.First(key);
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else {
      Log(L"%hs: unexpected argument %hs (expected: [log]); feature not applied", key, arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll(key, {&sites::kTechStatusPrereqVtable, &sites::kTechTreeSetDirty,
                       &sites::kTechTreeSetLastInLineDirty, &sites::kTechAgeTableRead}) ||
      !AddTechTechSubtype("AgeRequirement", &OnAgeRequirement, "AllowedAge")) {
    return Outcome::kFailed;
  }
  Log(L"%hs: the Data subtype AgeRequirement (and AllowedAge) on a Tech target changes that tech's age for the "
      L"player it reaches%ls (every player needs the same line)",
      key, g_log ? L", every change logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
