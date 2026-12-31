// researchLimit [notext] [log]: a tech effect gives a player more uses of a tech, as a card's <maxcount>:
//
//   <Effect type="Data" subtype="ResearchLimit" amount="1" relativity="Absolute"><Target type="Tech">X</Target>
//
// Absolute adds `amount` uses of X for the player the effect reaches; Assign raises them to at least `amount` (never
// lowers them). Every tech some such effect names (a "limited" tech) starts a game with 0 uses for every player: a
// player can research it only while the researches he made and has queued are fewer than the uses he was given. A
// tech that no such effect names keeps the stock rules. <Flag>ShowResearchLimit</Flag> on a limited tech shows the
// uses left in the top-left corner of its button.
//
// Stock already counts: each player's node of a tech has a research count, the byte [node+21h] (bumped by the
// activation 0x94CF27 at 0x94D02F), and its definition a limit, the byte [def+32h] (<ResearchLimit>, 1 by default,
// set at 0x6236F9). Once a tech is active, the can-research test (0x4C6968, its cold chunk 0x68FDD4) and the
// activation (0x94CF80) let it be researched again only while that count is below the limit. The definition is
// shared by all players, so the key writes the limit in the player's private copy of it (src/techdefcopy.h, shared
// with techRenameEffect, techAgeRequirement and techIcon): both stock checks read the definition through the player's
// node. Stock skips the check for a tech that is not active yet, and for HomeCity (bit 18) and YPInfiniteTech (bit
// 29) techs: the key's filter of the shared can-research test (canresearch.h) refuses a limited tech for a unit of a
// player whose researches have reached his uses, active or not. A HomeCity or YPInfiniteTech tech is never limited
// (logged).
//
// The researches: the count byte, plus the researches paid and not activated yet (the shared research payment and
// its refund, researchpay.h): a queued research takes a use when it is paid, a cancelled one gives it back, and one
// whose unit dies before it ends keeps it (as the Ship it cost is not given back). A saved game keeps the count byte
// and the effects run again in the pass after the load (the shared tech subtype hook lets them through), which
// rebuilds the limits; a research queued at the save is not counted until it ends (see the guide).
//
// The counter and the rollover: a research button's click is researchByID(<tech ID>, ...) (formatted at 0x6967D0;
// the native and trade route panels alike); the shared button corner text (buttoncorners.h) asks this key on each
// draw for the local player's uses left: green, red at 0. The tech's rollover gets a line (techrollover.h).
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "../buttoncorners.h"
#include "../canresearch.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../researchpay.h"
#include "../techdefcopy.h"
#include "../techflags.h"
#include "../techrollover.h"
#include "../techsubtypes.h"
#include "../worldref.h"
#include "../worldtick.h"

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +140h database, +3C0h the local player ID
constexpr int kPlayers = 16;
constexpr std::size_t kDefLimit = 0x32;    // the definition's ResearchLimit byte
constexpr std::size_t kNodeCount = 0x21;   // the player's node: its research count byte
constexpr std::uint32_t kHomeCityBit = 18;
constexpr std::uint32_t kInfiniteBit = 29;
constexpr std::uint8_t kRelAbsolute = 1;
constexpr std::uint8_t kRelAssign = 3;
constexpr int kMaxLogLines = 400;
constexpr std::int32_t kMaxUses = 255;    // the limit is a byte

using XmlAttributeFn = bool(__thiscall*)(const void* node, const char* name, const void** out);
const auto kXmlAttribute = reinterpret_cast<XmlAttributeFn>(0x00598F37);
using EntryFn = char*(__thiscall*)(const void* root, std::int32_t player, std::int32_t tech);
const auto kEntry = reinterpret_cast<EntryFn>(0x0094ADAA);
using SetDirtyFn = void(__thiscall*)(char* root, std::int32_t playerId, bool dirty);
const auto kSetDirty = reinterpret_cast<SetDirtyFn>(0x00506A41);  // [tree+10h]: check every tech again

template <typename T>
T& Field(const void* base, std::size_t offset) {
  return *reinterpret_cast<T*>(const_cast<char*>(static_cast<const char*>(base)) + offset);
}

bool g_log = false;
bool g_text = true;
int g_logLines = 0;

// Limited techs: names from the effects' targets while the techs load, IDs once the database has its names.
std::vector<std::wstring> g_pendingNames;
std::unordered_set<std::int32_t> g_limited;
std::unordered_set<std::int32_t> g_shown;  // <Flag>ShowResearchLimit</Flag>
std::set<std::int32_t> g_refusedKinds;     // HomeCity / YPInfiniteTech techs already logged
std::map<std::int32_t, std::int32_t> g_loggedLeft;  // with `log`: the uses left last logged per tech button

struct State {
  char* copy = nullptr;  // the player's private definition the limit was written in
  std::uint32_t generation = 0;
  std::vector<std::pair<float, std::uint8_t>> effects;  // applied, in order
  std::int32_t limit = 0;
};
std::map<std::pair<std::int32_t, std::int32_t>, State> g_states;  // (player ID, tech ID)

// The researches paid and not activated yet, per game.
struct Pending {
  std::int32_t pending = 0;
  std::int32_t lastCount = 0;  // the count byte when `pending` was last brought up to date
};
std::map<std::pair<std::int32_t, std::int32_t>, Pending> g_pending;
uhc::WorldRef g_world;
std::uint32_t g_lastTime = 0;
std::uint32_t g_lastStep = 0;

void Line(const wchar_t* format, ...) {
  if (!g_log || g_logLines >= kMaxLogLines) {
    return;
  }
  wchar_t text[512];
  va_list args;
  va_start(args, format);
  _vsnwprintf_s(text, _TRUNCATE, format, args);
  va_end(args);
  ++g_logLines;
  uhc::Log(L"researchLimit: %ls%ls", text, g_logLines == kMaxLogLines ? L" (no more lines are logged)" : L"");
}

char* Game() { return *reinterpret_cast<char**>(kGameGlobal); }

char* Database() {
  char* game = Game();
  return game == nullptr ? nullptr : Field<char*>(game, 0x140);
}

char* World() {
  char* game = Game();
  return game == nullptr ? nullptr : Field<char*>(game, 0x13C);
}

std::wstring TechName(std::int32_t tech) {
  const char* db = Database();
  if (db == nullptr) {
    return L"?";
  }
  const auto* names = Field<const wchar_t* const*>(db, 0x3824);
  const std::int32_t count = Field<std::int32_t>(db, 0x3828);
  if (names == nullptr || tech < 0 || tech >= count || names[tech] == nullptr) {
    return L"?";
  }
  return names[tech];
}

// The names the effects named, as tech IDs (once the database has its names).
void Resolve() {
  if (g_pendingNames.empty()) {
    return;
  }
  const char* db = Database();
  if (db == nullptr) {
    return;
  }
  const auto* names = Field<const wchar_t* const*>(db, 0x3824);
  const std::int32_t count = Field<std::int32_t>(db, 0x3828);
  if (names == nullptr || count <= 0) {
    return;
  }
  std::unordered_map<std::wstring, std::int32_t> byName;
  for (std::int32_t i = 0; i < count; ++i) {
    if (names[i] != nullptr) {
      std::wstring lower = names[i];
      for (wchar_t& c : lower) {
        c = static_cast<wchar_t>(towlower(c));
      }
      byName.emplace(std::move(lower), i);
    }
  }
  for (std::wstring name : g_pendingNames) {
    for (wchar_t& c : name) {
      c = static_cast<wchar_t>(towlower(c));
    }
    const auto found = byName.find(name);
    if (found == byName.end()) {
      uhc::Log(L"researchLimit: a ResearchLimit effect names %ls, which is not a tech; ignored", name.c_str());
      continue;
    }
    if (g_limited.insert(found->second).second) {
      Line(L"%ls (tech %d) is limited: 0 uses until an effect gives some", names[found->second], found->second);
    }
  }
  g_pendingNames.clear();
}

bool IsLimited(std::int32_t tech) {
  Resolve();
  return g_limited.count(tech) != 0;
}

bool HasBit(const char* node, std::uint32_t bit) {
  const auto* bits = Field<const std::uint8_t*>(node, 4);
  return bits != nullptr && Field<std::uint32_t>(node, 8) > bit && (bits[bit / 8] & (1u << (bit % 8))) != 0;
}

std::int32_t TechOf(const char* node) {
  const char* def = node == nullptr ? nullptr : Field<const char*>(node, 0);
  return def == nullptr ? -1 : Field<std::int32_t>(def, 0);
}

// A limited tech the stock checks skip: HomeCity and YPInfiniteTech. Logged once per tech.
bool OutsideTheRule(const char* node, std::int32_t tech) {
  const bool homeCity = HasBit(node, kHomeCityBit);
  const bool infinite = HasBit(node, kInfiniteBit);
  if (!homeCity && !infinite) {
    return false;
  }
  if (g_refusedKinds.insert(tech).second) {
    uhc::Log(L"researchLimit: %ls (tech %d) is a %ls tech, which ResearchLimit does not limit; its effects are ignored",
             TechName(tech).c_str(), tech, homeCity ? L"HomeCity" : L"YPInfiniteTech");
  }
  return true;
}

// --- The game, the pending researches -----------------------------------------------------------------------

void Sync() {
  const char* world = World();
  if (world == nullptr) {
    return;
  }
  const std::uint32_t now = Field<std::uint32_t>(world, 0x108);
  const std::uint32_t step = Field<std::uint32_t>(world, 0xF8);
  const bool sameGame = world == g_world && now >= g_lastTime && step - g_lastStep <= 1;
  if (!sameGame) {
    g_world = world;
    g_pending.clear();
  }
  g_lastTime = now;
  g_lastStep = step;
}

// Sync takes a jump of more than one step for another game, so it has to run at every step: asked only by the panel and
// the payments, it would forget the queued researches whenever nothing asked for two steps, and differently per machine.
void Tick(char*, std::int32_t) { Sync(); }

std::int32_t CountOf(const char* node) { return Field<std::uint8_t>(node, kNodeCount); }

// The player's researches of the tech: activated (the count byte) and paid but not activated yet.
std::int32_t Used(std::int32_t player, std::int32_t tech, const char* node) {
  Sync();
  const std::int32_t count = CountOf(node);
  const auto found = g_pending.find({player, tech});
  if (found == g_pending.end()) {
    return count;
  }
  Pending& pending = found->second;
  if (count > pending.lastCount) {  // researches ended since: they were the pending ones
    pending.pending = std::max(0, pending.pending - (count - pending.lastCount));
  }
  pending.lastCount = count;
  return count + pending.pending;
}

// The player's uses of the tech: what its effects gave, while the player's node holds the definition they wrote.
std::int32_t LimitOf(std::int32_t player, std::int32_t tech, char* node) {
  const auto found = g_states.find({player, tech});
  if (found == g_states.end() || found->second.copy == nullptr || Field<char*>(node, 0) != found->second.copy) {
    return 0;
  }
  const uhc::TechDefinitionCopy copy = uhc::PrivateTechDefinition(player, tech, node);  // the node holds it: no change
  return copy.generation == found->second.generation ? found->second.limit : 0;
}

char* NodeOf(std::int32_t player, std::int32_t tech) {
  const char* world = World();
  const char* root = world == nullptr ? nullptr : Field<const char*>(world, 0x7C);
  return root == nullptr ? nullptr : kEntry(root, player, tech);
}

void Paid(const char* action, int delta, const wchar_t* what) {
  const std::int32_t player = Field<std::int32_t>(action, 0x64);
  const std::int32_t tech = Field<std::int32_t>(action, 0x68);
  if (player < 0 || player >= kPlayers || !IsLimited(tech)) {
    return;
  }
  char* node = NodeOf(player, tech);
  if (node == nullptr) {
    return;
  }
  Used(player, tech, node);  // brings `pending` up to date first
  const auto made = g_pending.try_emplace({player, tech});
  Pending& pending = made.first->second;
  if (made.second) {
    pending.lastCount = CountOf(node);
  }
  pending.pending = std::max(0, pending.pending + delta);
  Line(L"player %d %ls %ls (tech %d): %d of %d uses", player, what, TechName(tech).c_str(), tech,
       Used(player, tech, node), LimitOf(player, tech, node));
}

bool Claim(const char*, const char*, const char*, float*, bool) { return false; }

void Started(char* action, float, bool) { Paid(action, 1, L"paid a research of"); }

void Refunded(const char* action) { Paid(action, -1, L"cancelled a research of"); }

// --- The rule -----------------------------------------------------------------------------------------------

bool Refuse(const char* status, const char* unit) {
  if (unit == nullptr || (g_limited.empty() && g_pendingNames.empty())) {
    return false;
  }
  const std::int32_t tech = TechOf(status);
  if (tech < 0 || !IsLimited(tech) || OutsideTheRule(status, tech)) {
    return false;
  }
  const char* owner = Field<const char*>(unit, 0x44);
  const std::int32_t player = owner == nullptr ? -1 : Field<std::int32_t>(owner, 0);
  if (player < 0 || player >= kPlayers) {
    return false;
  }
  char* node = const_cast<char*>(status);
  return Used(player, tech, node) >= LimitOf(player, tech, node);
}

// --- The effect ---------------------------------------------------------------------------------------------

const wchar_t* NodeName(const char* node) {
  const std::int32_t index = Field<std::int32_t>(node, 0x18);
  const char* names = Field<const char*>(node, 0x04);
  if (names == nullptr || index < 0) {
    return nullptr;
  }
  const auto* table = Field<const wchar_t* const*>(names, 0x18);
  return table == nullptr ? nullptr : table[index];
}

// While the techs load: the tech the effect's <Target type="Tech"> names joins the limited ones.
bool ParseLimit(void*, char* effect, const char* node) {
  if (effect == nullptr || node == nullptr) {
    return false;
  }
  const std::int32_t count = Field<std::int32_t>(node, 0x0C);
  const char* const* children = Field<const char* const*>(node, 0x08);
  for (std::int32_t i = 0; children != nullptr && i < count; ++i) {
    const char* child = children[i];
    const wchar_t* name = child == nullptr ? nullptr : NodeName(child);
    if (name == nullptr || _wcsicmp(name, L"Target") != 0) {
      continue;
    }
    const void* type = nullptr;
    const wchar_t* typeText = kXmlAttribute(child, "type", &type) && type != nullptr
                                  ? *static_cast<const wchar_t* const*>(type)
                                  : nullptr;
    const wchar_t* text = Field<const wchar_t*>(child, 0x14);
    if (typeText == nullptr || _wcsicmp(typeText, L"Tech") != 0 || text == nullptr || *text == L'\0') {
      uhc::Log(L"researchLimit: a ResearchLimit effect whose target is not <Target type=\"Tech\">name</Target>; "
               L"effect dropped");
      return false;
    }
    std::wstring trimmed = text;
    const auto first = trimmed.find_first_not_of(L" \t\r\n");
    const auto last = trimmed.find_last_not_of(L" \t\r\n");
    g_pendingNames.push_back(first == std::wstring::npos ? L"" : trimmed.substr(first, last - first + 1));
    return true;
  }
  uhc::Log(L"researchLimit: a ResearchLimit effect with no <Target>; effect dropped");
  return false;
}

void OnLimit(char* player, char* node, std::int32_t, float amount, std::uint8_t relativity, bool unapply,
             bool loadPass) {
  const char* def = Field<const char*>(node, 0);
  char* world = World();
  if (def == nullptr || world == nullptr) {
    return;
  }
  const std::int32_t playerId = Field<std::int32_t>(player, 0);
  const std::int32_t techId = Field<std::int32_t>(def, 0);
  Resolve();
  if (OutsideTheRule(node, techId)) {
    return;
  }
  if (relativity != kRelAbsolute && relativity != kRelAssign) {
    uhc::Log(L"researchLimit: an effect on %ls with relativity %u (only Absolute or Assign); ignored",
             TechName(techId).c_str(), relativity);
    return;
  }
  const uhc::TechDefinitionCopy copy = uhc::PrivateTechDefinition(playerId, techId, node);
  if (copy.copy == nullptr) {
    return;
  }
  State& state = g_states[{playerId, techId}];
  if (state.generation != copy.generation || state.copy != copy.copy) {  // a new or loaded game
    state.generation = copy.generation;
    state.copy = copy.copy;
    state.effects.clear();
  }
  if (unapply) {
    const auto it = std::find(state.effects.begin(), state.effects.end(), std::make_pair(amount, relativity));
    if (it == state.effects.end()) {
      return;
    }
    state.effects.erase(it);
  } else {
    state.effects.emplace_back(amount, relativity);
  }
  const std::int32_t before = state.limit;
  std::int32_t limit = 0;
  for (const auto& effect : state.effects) {
    const auto n = static_cast<std::int32_t>(std::lround(effect.first));
    limit = effect.second == kRelAssign ? std::max(limit, n) : limit + n;
    limit = std::clamp(limit, 0, kMaxUses);
  }
  state.limit = limit;
  Field<std::uint8_t>(copy.copy, kDefLimit) = static_cast<std::uint8_t>(limit);
  uhc::CommitTechDefinition(node, copy);
  if (!loadPass) {
    char* root = Field<char*>(world, 0x7C);
    if (root != nullptr) {
      kSetDirty(root, playerId, true);  // the panels ask the tech again
    }
  }
  Line(L"player %d: %ls (tech %d) %ls %+d %ls: %d -> %d uses (%d used)%ls", playerId, TechName(techId).c_str(),
       techId, unapply ? L"removed" : L"applied", static_cast<int>(std::lround(amount)),
       relativity == kRelAssign ? L"at least" : L"Absolute", loadPass ? limit : before, limit,
       Used(playerId, techId, node), loadPass ? L", after a load" : L"");
}

// --- The flag, the counter, the rollover --------------------------------------------------------------------

bool ReadFlag(char* record, const char* name) {
  if (_stricmp(name, "ShowResearchLimit") != 0) {
    return false;
  }
  const char* def = *reinterpret_cast<const char* const*>(record);
  const std::int32_t tech = def == nullptr ? -1 : Field<std::int32_t>(def, 0);
  if (tech >= 0) {
    g_shown.insert(tech);
  }
  return true;
}

// The uses left of the tech for the local player; false when the button shows nothing.
bool UsesLeft(std::int32_t tech, std::int32_t* left) {
  char* game = Game();
  if (game == nullptr || g_shown.count(tech) == 0 || !IsLimited(tech)) {
    return false;
  }
  const std::int32_t player = Field<std::int32_t>(game, 0x3C0);
  char* node = player < 0 || player >= kPlayers ? nullptr : NodeOf(player, tech);
  if (node == nullptr || OutsideTheRule(node, tech)) {
    return false;
  }
  *left = std::max(0, LimitOf(player, tech, node) - Used(player, tech, node));
  return true;
}

// The tech of a research button: its click researchByID(<tech>, ...) when it is enabled; a disabled one has no
// click, and the command panel's button ID (tech | kTechButtonId) names it. -1 for any other button.
std::int32_t ButtonTech(const char* click, unsigned id) {
  static const char kCommand[] = "researchByID(";
  if (std::strncmp(click, kCommand, sizeof(kCommand) - 1) == 0) {
    const char* start = click + sizeof(kCommand) - 1;
    char* end = nullptr;
    const long tech = std::strtol(start, &end, 10);
    return end == start ? -1 : static_cast<std::int32_t>(tech);
  }
  if (click[0] == '\0' && (id & 0xF0000000u) == uhc::kTechButtonId) {
    return static_cast<std::int32_t>(id & 0x0FFFFFFFu);
  }
  return -1;
}

bool CornerText(const char* click, unsigned id, bool refresh, std::wstring* text, float* rgb) {
  const std::int32_t tech = ButtonTech(click, id);
  std::int32_t left = 0;
  if (tech < 0 || !UsesLeft(tech, &left)) {
    return false;
  }
  *text = std::to_wstring(left);
  // The rollover line's colours: green with uses left, red at 0.
  rgb[0] = left > 0 ? 0.4f : 1.0f;
  rgb[1] = left > 0 ? 1.0f : 0.35f;
  rgb[2] = left > 0 ? 0.4f : 0.35f;
  if (refresh) {
    const auto last = g_loggedLeft.find(tech);
    if (last == g_loggedLeft.end() || last->second != left) {
      g_loggedLeft[tech] = left;
      Line(L"button of %ls (tech %d, %ls): %d uses left", TechName(tech).c_str(), tech,
           click[0] != 0 ? L"enabled" : L"disabled", left);
    }
  }
  return true;
}

void RolloverLine(const char* entry, const char* player, const char*, void* rollover, char*) {
  const std::int32_t tech = TechOf(entry);
  if (player == nullptr || tech < 0 || !IsLimited(tech) || OutsideTheRule(entry, tech)) {
    return;
  }
  const std::int32_t id = Field<std::int32_t>(player, 0);
  if (id < 0 || id >= kPlayers) {
    return;
  }
  char* node = const_cast<char*>(entry);
  const std::int32_t limit = LimitOf(id, tech, node);
  const std::int32_t left = std::max(0, limit - Used(id, tech, node));
  wchar_t line[160];
  if (limit == 0) {
    swprintf_s(line, L"\n<color=1, 0.35, 0.35>Not available yet: no uses given</color>");
  } else if (left == 0) {
    swprintf_s(line, L"\n<color=1, 0.35, 0.35>Uses left: 0 of %d</color>", limit);
  } else {
    swprintf_s(line, L"\n<color=0.4, 1, 0.4>Uses left: %d of %d</color>", left, limit);
  }
  uhc::AppendTechRollover(rollover, line);
}

}  // namespace

namespace uhc {

Outcome ApplyResearchLimit(const Config& config) {
  const char* key = "researchLimit";
  const Config::Args* args = config.First(key);
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else if (_stricmp(arg.c_str(), "notext") == 0) {
      g_text = false;
    } else if (arg != "1") {
      Log(L"%hs: unexpected argument %hs (expected: [notext] [log]); feature not applied", key, arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll(key, {&sites::kTechEntryLookup, &sites::kTechTreeSetDirty, &sites::kResearchLimitCheck,
                       &sites::kResearchLimitActivate}) ||
      !AddTechTechSubtype("ResearchLimit", &ParseLimit, &OnLimit) || !AddTechFlagHandler(key, &ReadFlag) ||
      !AddResearchPayer(key, &Claim, &Started) || !AddResearchRefundObserver(key, &Refunded) ||
      !AddCanResearchFilter(key, &Refuse) || !AddWorldTick(&Tick) || !AddButtonCornerText(key, &CornerText, true) ||
      (g_text && !AddTechRolloverLine(key, &RolloverLine))) {
    return Outcome::kFailed;
  }
  Log(L"%hs: the Data subtype ResearchLimit on a Tech target gives uses of that tech; <Flag>ShowResearchLimit</Flag> "
      L"shows them on its button%ls%ls (every player needs the same line)",
      key, g_text ? L" and in its rollover" : L"", g_log ? L"; logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
