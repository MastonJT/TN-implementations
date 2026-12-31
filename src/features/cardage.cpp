// cardAge [log]: a tech effect changes, for the player it reaches, the age in which a home city card can be sent.
//
//   <Effect type="Data" subtype="CardAge" amount="-1" relativity="Absolute"><Target type="Tech">HCxxx</Target>
//
// Absolute shifts the card's age by `amount` ages; Assign sets it. The scale is 0-based (0 Age I / Discovery .. 3
// Age IV / Industrial, or 4 Age V / Imperial when ageFiveShipments is on). Each step is clamped to 0..3 (or 0..4
// with ageFiveShipments).
//
// Each player has their own home city (hc = [player+84h]), and each card's age ([card+18h]) lives in three copies:
// the master card list (hc+204h, count +208h), the in-game list (hc+228h, data +1Ch, count +20h), and each deck's
// card list ([hc+210h][i], count +214h). All three are updated for every card of the target tech, so the send gate,
// the shipment panel row and grey state, both card rollovers, "View All Cards" (including its By Age tabs) and the AI
// card functions all follow automatically. The shared card panel placement hooks (agefiveshipments.cpp /
// agefive_hooks.asm) move a card to its new age's row even though the game list cannot be re-sorted mid-game.
//
// Saved games already save the changed ages inside the home city, which loads before the tech tree replays its
// effects. In the post-load replay pass (loadPass = true), the handler records the effect without overwriting the
// saved age and recovers the base age if a later effect is applied or removed.
#include <windows.h>

#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../techsubtypes.h"
#include "../worldref.h"

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +140h database
constexpr std::size_t kPlayerHomeCity = 0x84;
constexpr std::size_t kHcCards = 0x204;            // master cards array, count at +208h
constexpr std::size_t kHcDecks = 0x210;            // array of deck pointers, count at +214h
constexpr std::size_t kHcGameList = 0x228;         // embedded card list: data at +1Ch, count at +20h
constexpr std::size_t kListData = 0x1C;
constexpr std::size_t kListCount = 0x20;
constexpr std::size_t kCardSize = 0x28;
constexpr std::size_t kCardTech = 0x00;
constexpr std::size_t kCardAge = 0x18;
constexpr std::uint8_t kRelAbsolute = 1;
constexpr std::uint8_t kRelAssign = 3;
constexpr int kMaxLogLines = 400;

struct State {
  const char* hc = nullptr;
  const char* cards = nullptr;
  std::int32_t baseAge = 0;
  std::int32_t savedAge = 0;
  bool loadedFromSave = false;
  std::vector<std::pair<float, std::uint8_t>> effects;
};

std::map<std::pair<std::int32_t, std::int32_t>, State> g_states;
uhc::WorldRef g_lastWorld;
std::uint32_t g_lastStep = 0;
bool g_inLoadPass = false;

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

std::int32_t Clamp(std::int32_t age, std::int32_t maxAge) {
  if (age < 0) {
    return 0;
  }
  return age > maxAge ? maxAge : age;
}

std::int32_t Evaluate(std::int32_t baseAge, const std::vector<std::pair<float, std::uint8_t>>& effects,
                      std::int32_t maxAge) {
  std::int32_t value = baseAge;
  for (const auto& effect : effects) {
    const auto n = static_cast<std::int32_t>(std::lround(effect.first));
    value = Clamp(effect.second == kRelAssign ? n : value + n, maxAge);
  }
  return value;
}

// Recover the pre-effect base age that reproduces `savedAge` under the effects replayed from a saved game.
std::int32_t RecoverBaseAge(std::int32_t savedAge, const std::vector<std::pair<float, std::uint8_t>>& effects,
                            std::int32_t maxAge) {
  std::int32_t deltaSum = 0;
  for (const auto& effect : effects) {
    if (effect.second == kRelAbsolute) {
      deltaSum += static_cast<std::int32_t>(std::lround(effect.first));
    }
  }
  const std::int32_t guess = Clamp(savedAge - deltaSum, maxAge);
  if (Evaluate(guess, effects, maxAge) == savedAge) {
    return guess;
  }
  for (std::int32_t candidate = 0; candidate <= maxAge; ++candidate) {
    if (Evaluate(candidate, effects, maxAge) == savedAge) {
      return candidate;
    }
  }
  return Clamp(savedAge, maxAge);
}

// Finds the current age of the first card matching `techId` in the player's home city (master list, then game list,
// then decks). Returns false if the player's home city has no card for that tech.
bool FindCurrentCardAge(const char* hc, std::int32_t techId, std::int32_t* outAge) {
  const char* cards = Field<const char*>(hc, kHcCards);
  const std::int32_t count = Field<std::int32_t>(hc, kHcCards + 4);
  if (cards != nullptr && count > 0) {
    for (std::int32_t i = 0; i < count; ++i) {
      const char* card = cards + i * kCardSize;
      if (Field<std::int32_t>(card, kCardTech) == techId) {
        *outAge = Field<std::int32_t>(card, kCardAge);
        return true;
      }
    }
  }
  const char* gameList = hc + kHcGameList;
  const char* gameData = Field<const char*>(gameList, kListData);
  const std::int32_t gameCount = Field<std::int32_t>(gameList, kListCount);
  if (gameData != nullptr && gameCount > 0) {
    for (std::int32_t i = 0; i < gameCount; ++i) {
      const char* card = gameData + i * kCardSize;
      if (Field<std::int32_t>(card, kCardTech) == techId) {
        *outAge = Field<std::int32_t>(card, kCardAge);
        return true;
      }
    }
  }
  char* const* decks = Field<char* const*>(hc, kHcDecks);
  const std::int32_t deckCount = Field<std::int32_t>(hc, kHcDecks + 4);
  if (decks != nullptr && deckCount > 0) {
    for (std::int32_t d = 0; d < deckCount; ++d) {
      const char* deck = decks[d];
      if (deck == nullptr) {
        continue;
      }
      const char* data = Field<const char*>(deck, kListData);
      const std::int32_t n = Field<std::int32_t>(deck, kListCount);
      for (std::int32_t i = 0; i < n && data != nullptr; ++i) {
        const char* card = data + i * kCardSize;
        if (Field<std::int32_t>(card, kCardTech) == techId) {
          *outAge = Field<std::int32_t>(card, kCardAge);
          return true;
        }
      }
    }
  }
  return false;
}

int WriteCardAgeInArray(char* data, std::int32_t count, std::int32_t techId, std::int32_t newAge) {
  int updated = 0;
  if (data == nullptr || count <= 0) {
    return 0;
  }
  for (std::int32_t i = 0; i < count; ++i) {
    char* card = data + i * kCardSize;
    if (Field<std::int32_t>(card, kCardTech) == techId) {
      Field<std::int32_t>(card, kCardAge) = newAge;
      ++updated;
    }
  }
  return updated;
}

int WriteAllCardCopies(char* hc, std::int32_t techId, std::int32_t newAge) {
  int updated = 0;
  updated += WriteCardAgeInArray(Field<char*>(hc, kHcCards), Field<std::int32_t>(hc, kHcCards + 4), techId, newAge);
  char* gameList = hc + kHcGameList;
  updated += WriteCardAgeInArray(Field<char*>(gameList, kListData), Field<std::int32_t>(gameList, kListCount), techId,
                                 newAge);
  char* const* decks = Field<char* const*>(hc, kHcDecks);
  const std::int32_t deckCount = Field<std::int32_t>(hc, kHcDecks + 4);
  if (decks != nullptr && deckCount > 0) {
    for (std::int32_t d = 0; d < deckCount; ++d) {
      char* deck = decks[d];
      if (deck == nullptr) {
        continue;
      }
      updated +=
          WriteCardAgeInArray(Field<char*>(deck, kListData), Field<std::int32_t>(deck, kListCount), techId, newAge);
    }
  }
  return updated;
}

void OnCardAge(char* player, char* node, std::int32_t, float amount, std::uint8_t relativity, bool unapply,
               bool loadPass) {
  char* game = Game();
  char* db = game == nullptr ? nullptr : Field<char*>(game, 0x140);
  char* world = game == nullptr ? nullptr : Field<char*>(game, 0x13C);
  const char* def = Field<const char*>(node, 0);
  if (db == nullptr || world == nullptr || def == nullptr) {
    return;
  }
  const std::uint32_t step = Field<std::uint32_t>(world, 0xF8);
  if (loadPass) {
    if (!g_inLoadPass) {
      g_inLoadPass = true;
      g_states.clear();
      g_lastWorld = world;
    }
  } else {
    g_inLoadPass = false;
    if (world != g_lastWorld || step < g_lastStep) {
      g_states.clear();
      g_lastWorld = world;
    }
  }
  g_lastStep = step;

  const std::int32_t playerId = Field<std::int32_t>(player, 0);
  const std::int32_t techId = Field<std::int32_t>(def, 0);
  if (relativity != kRelAbsolute && relativity != kRelAssign) {
    uhc::Log(L"cardAge: an effect on %ls with relativity %u (only Absolute or Assign); ignored",
             TechName(db, techId).c_str(), relativity);
    return;
  }
  char* hc = Field<char*>(player, kPlayerHomeCity);
  if (hc == nullptr) {
    return;
  }
  std::int32_t currentAge = 0;
  if (!FindCurrentCardAge(hc, techId, &currentAge)) {
    return;  // this player's home city does not have a card for this tech
  }
  const std::int32_t maxAge = uhc::AgeFiveShipmentsActive() ? 4 : 3;
  const char* cardsPtr = Field<const char*>(hc, kHcCards);
  State& state = g_states[{playerId, techId}];
  if (state.hc != hc || state.cards != cardsPtr) {
    state.hc = hc;
    state.cards = cardsPtr;
    state.baseAge = currentAge;
    state.savedAge = currentAge;
    state.loadedFromSave = loadPass;
    state.effects.clear();
  }

  if (loadPass) {
    if (!unapply) {
      state.loadedFromSave = true;
      state.savedAge = currentAge;
      state.effects.emplace_back(amount, relativity);
      if (g_log && g_logLines < kMaxLogLines) {
        ++g_logLines;
        uhc::Log(L"cardAge: player %d: %ls (tech %d) replayed after load (%+d %ls): kept saved age %d (%u effect(s))",
                 playerId, TechName(db, techId).c_str(), techId, static_cast<int>(std::lround(amount)),
                 relativity == kRelAssign ? L"Assign" : L"Absolute", currentAge,
                 static_cast<unsigned>(state.effects.size()));
      }
    }
    return;
  }

  if (state.loadedFromSave) {
    state.baseAge = RecoverBaseAge(state.savedAge, state.effects, maxAge);
    state.loadedFromSave = false;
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
      return;
    }
  } else {
    state.effects.emplace_back(amount, relativity);
  }

  const std::int32_t newAge = Evaluate(state.baseAge, state.effects, maxAge);
  const int updated = WriteAllCardCopies(hc, techId, newAge);
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    uhc::Log(L"cardAge: player %d: %ls (tech %d) %ls %+d %ls: age %d -> %d (base %d, clamp 0..%d, %d copies, "
             L"%u effect(s))",
             playerId, TechName(db, techId).c_str(), techId, unapply ? L"removed" : L"applied",
             static_cast<int>(std::lround(amount)), relativity == kRelAssign ? L"Assign" : L"Absolute", currentAge,
             newAge, state.baseAge, maxAge, updated, static_cast<unsigned>(state.effects.size()));
  }
}

}  // namespace

namespace uhc {

Outcome ApplyCardAge(const Config& config) {
  const char* key = "cardAge";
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
  if (!VerifyAll(key, {&sites::kHomeCityCardByTech, &sites::kHomeCityDeckByIndex, &sites::kCardSendAgeCheck}) ||
      !InstallCardPanelPlacement(key, false, true) ||
      !AddTechTechSubtype("CardAge", nullptr, &OnCardAge)) {
    return Outcome::kFailed;
  }
  Log(L"%hs: the Data subtype CardAge on a Tech target changes that home city card's sending age for the player it "
      L"reaches (clamped to 0..%d)%ls (every player needs the same line)",
      key, AgeFiveShipmentsActive() ? 4 : 3, g_log ? L", every change logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
