// techIcon [log]: a tech effect changes, for the player it reaches, the icon of another tech (or home city card).
//
//   <Effect type="Data" subtype="TechIcon" icon="path\to\icon" amount="0" relativity="Assign">
//     <Target type="Tech">X</Target>
//   </Effect>
//
// A tech definition's icon ([def+14h]) is an ID in the texture manager's name table, set once from <Icon> while the
// techs load via FUN_0058E3EB([0xC66044]+6A8h, path, loadNow=0, 0, -1). Our parse callback resolves `icon="..."`
// through the same call at load time and stores the ID in effect+10h, which the tech apply/unapply routines pass on.
//
// Applying the effect gives the player a private copy of the target tech's definition (src/techdefcopy.h, shared with
// techRenameEffect and techAgeRequirement) and writes the new icon ID to [copy+14h]. Unapplying drops that entry and
// restores the previous applied icon or the database's original icon. After a change during a live game, the player's
// tech tree is marked dirty (0x506A41) so an already-open command panel refreshes on the next update.
//
// Every in-game screen that draws a tech icon reads [[entry]+14h] through the player's node of the tech, and each takes
// the OWNER's entry: the command panel (normal and minimised), the native and trade route panels, the selection
// panel's shipment and research queues, "trains and contains", and the home city deck panel FUN_009A5658, own or
// another player's (the player summary's "View HC" passes the viewed player, 0x9A5786; 0x511924 on it at 0x9A5A0F).
// So the owner and anyone viewing the owner's home city see the changed icon with no hook of this key. The help
// dialog (base node), "View All Cards", "Build a Deck" and the deck editor (the database's base node TT0, outside a
// game only: no player tech effect exists there) keep the database's icon.
#include <windows.h>

#include <cstdint>
#include <map>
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

constexpr std::uint32_t kAppGlobal = 0x00C66044;   // app; +6A8h texture manager
constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +140h database
constexpr std::size_t kTextureMgrOffset = 0x6A8;
constexpr std::size_t kEffectField = 0x10;
constexpr std::size_t kDefIconId = 0x14;
constexpr int kMaxLogLines = 400;

using XmlAttributeFn = bool(__thiscall*)(const void* node, const char* name, const void** out);
const auto kXmlAttribute = reinterpret_cast<XmlAttributeFn>(0x00598F37);
using TextureByNameFn = std::int32_t(__thiscall*)(void* mgr, const wchar_t* path, std::uint32_t loadNow,
                                                  std::uint32_t a3, std::int32_t a4);
const auto kTextureByName = reinterpret_cast<TextureByNameFn>(0x0058E3EB);
using SetDirtyFn = void(__thiscall*)(char* root, std::int32_t playerId, bool dirty);
const auto kSetDirty = reinterpret_cast<SetDirtyFn>(0x00506A41);

struct State {
  std::uint32_t generation = 0;
  std::vector<std::int32_t> icons;  // applied icon IDs, in order; last wins
};

std::map<std::pair<std::int32_t, std::int32_t>, State> g_states;
std::map<std::int32_t, std::wstring> g_iconPaths;

bool g_log = false;
int g_logLines = 0;

template <typename T>
T& Field(const char* base, std::size_t offset) {
  return *reinterpret_cast<T*>(const_cast<char*>(base) + offset);
}

char* Game() { return *reinterpret_cast<char**>(kGameGlobal); }

std::wstring TechName(const char* db, std::int32_t tech) {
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

const wchar_t* IconPath(std::int32_t id) {
  const auto it = g_iconPaths.find(id);
  return it == g_iconPaths.end() ? L"?" : it->second.c_str();
}

bool ParseTechIcon(void*, char* effect, const char* node) {
  if (effect == nullptr || node == nullptr) {
    return false;
  }
  const void* attribute = nullptr;
  if (!kXmlAttribute(node, "icon", &attribute) || attribute == nullptr) {
    uhc::Log(L"techIcon: a TechIcon effect has no icon='...' attribute; effect dropped");
    return false;
  }
  const wchar_t* path = *static_cast<const wchar_t* const*>(attribute);
  if (path == nullptr || *path == L'\0') {
    uhc::Log(L"techIcon: a TechIcon effect has an empty icon='...' attribute; effect dropped");
    return false;
  }
  char* app = *reinterpret_cast<char**>(kAppGlobal);
  if (app == nullptr) {
    uhc::Log(L"techIcon: texture manager unavailable while reading icon '%ls'; effect dropped", path);
    return false;
  }
  const std::int32_t iconId = kTextureByName(app + kTextureMgrOffset, path, 0, 0, -1);
  if (iconId < 0) {
    uhc::Log(L"techIcon: could not register icon '%ls'; effect dropped", path);
    return false;
  }
  Field<std::int32_t>(effect, kEffectField) = iconId;
  g_iconPaths[iconId] = path;
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    uhc::Log(L"techIcon: read TechIcon icon='%ls' -> texture ID %d", path, iconId);
  }
  return true;
}

void OnTechIcon(char* player, char* node, std::int32_t iconId, float, std::uint8_t, bool unapply, bool loadPass) {
  char* game = Game();
  char* db = game == nullptr ? nullptr : Field<char*>(game, 0x140);
  char* world = game == nullptr ? nullptr : Field<char*>(game, 0x13C);
  const char* def = Field<const char*>(node, 0);
  if (db == nullptr || world == nullptr || def == nullptr || iconId < 0) {
    return;
  }
  const std::int32_t playerId = Field<std::int32_t>(player, 0);
  const std::int32_t techId = Field<std::int32_t>(def, 0);

  const uhc::TechDefinitionCopy copy = uhc::PrivateTechDefinition(playerId, techId, node);
  if (copy.copy == nullptr || copy.base == nullptr) {
    return;
  }
  State& state = g_states[{playerId, techId}];
  if (state.generation != copy.generation) {
    state.generation = copy.generation;
    state.icons.clear();
  }
  const std::int32_t oldIconId = Field<std::int32_t>(copy.copy, kDefIconId);
  const std::int32_t baseIconId = Field<std::int32_t>(copy.base, kDefIconId);
  if (unapply) {
    bool removed = false;
    for (auto it = state.icons.rbegin(); it != state.icons.rend(); ++it) {
      if (*it == iconId) {
        state.icons.erase(std::next(it).base());
        removed = true;
        break;
      }
    }
    if (!removed) {
      return;
    }
  } else {
    state.icons.push_back(iconId);
  }

  const std::int32_t newIconId = state.icons.empty() ? baseIconId : state.icons.back();
  Field<std::int32_t>(copy.copy, kDefIconId) = newIconId;
  uhc::CommitTechDefinition(node, copy);

  if (!loadPass) {
    char* root = Field<char*>(world, 0x7C);
    if (root != nullptr) {
      kSetDirty(root, playerId, true);  // triggers 0x509618 -> 0x68FDC0 to refresh an open command panel
    }
  }
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    uhc::Log(L"techIcon: player %d: %ls (tech %d) %ls icon %d (%ls): %d -> %d (base %d, %u effect(s))", playerId,
             TechName(db, techId).c_str(), techId, unapply ? L"removed" : L"applied", iconId, IconPath(iconId),
             oldIconId, newIconId, baseIconId, static_cast<unsigned>(state.icons.size()));
  }
}

}  // namespace

namespace uhc {

Outcome ApplyTechIcon(const Config& config) {
  const char* key = "techIcon";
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
  if (!VerifyAll(key, {&sites::kTextureByName, &sites::kTechIconTagApply, &sites::kTechTreeSetDirty}) ||
      !AddTechTechSubtype("TechIcon", &ParseTechIcon, &OnTechIcon)) {
    return Outcome::kFailed;
  }
  Log(L"%hs: the Data subtype TechIcon (icon='...') on a Tech target changes that tech's icon for the player it "
      L"reaches (the owner and every player viewing the owner's home city see it)%ls (every player needs the same line)",
      key, g_log ? L", every change logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
