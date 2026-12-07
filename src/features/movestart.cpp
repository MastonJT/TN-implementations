#include "../features.h"

#include <Windows.h>
#include <intrin.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../worldtick.h"

namespace {

constexpr std::uintptr_t kGame = 0x00C66234;
constexpr std::uintptr_t kMoveReturn = 0x00833670;
constexpr std::uintptr_t kUiMoveReturn = 0x008461BC;
constexpr std::uint8_t kIdle = 7;
constexpr std::uint8_t kMove = 8;
constexpr std::uint8_t kMoveByGroup = 9;
constexpr std::uint8_t kCinematic = 0x26;
constexpr std::int32_t kStartTimeoutMs = 1200;
constexpr std::int32_t kEndTimeoutMs = 8000;

using QueueFn = void(__fastcall*)(void* queue, void*, char* command, std::int32_t a, std::int32_t b);
using UnitByIdFn = char*(__thiscall*)(char* world, std::int32_t id);
using StringFromFn = void(__thiscall*)(void** string, const wchar_t* text);
using StringFreeFn = void(__thiscall*)(void** string);
using ResolveFn = std::int32_t(__thiscall*)(const char* unit, void* const* name);
using SendAnimFn = void(__thiscall*)(char* game, std::int32_t player, std::int32_t unit,
                                     std::int32_t animation, std::int32_t variant, std::int32_t loop,
                                     std::int32_t event, std::int32_t noIdlePop);
using DeleteCommandFn = void(__thiscall*)(char* command, int deleteMemory);

extern "C" void UhcMoveStartQueueStock();
extern "C" void UhcMoveStartQueueHook();

const auto kUnitById = reinterpret_cast<UnitByIdFn>(uhc::sites::kUnitById.va);
const auto kStringFrom = reinterpret_cast<StringFromFn>(uhc::sites::kBStringFromWide.va);
const auto kStringFree = reinterpret_cast<StringFreeFn>(uhc::sites::kBStringFree.va);
const auto kResolve = reinterpret_cast<ResolveFn>(uhc::sites::kMoveStartResolveAnim.va);
const auto kSendAnim = reinterpret_cast<SendAnimFn>(uhc::sites::kMoveStartSendAnim.va);

template <class T>
T Field(const void* object, std::size_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(object) + offset);
}

struct Actor {
  std::int32_t id;
  std::int32_t animation;
  bool started = false;
};

struct PendingMove {
  char* world;
  void* queue;
  char* command;
  std::int32_t a;
  std::int32_t b;
  std::int32_t player;
  std::int32_t time;
  std::vector<Actor> actors;
};

struct Arrival {
  char* world;
  std::int32_t player;
  std::int32_t id;
  std::int32_t time;
  float x;
  float z;
  bool moved = false;
};

std::string g_proto;
std::wstring g_tactic;
std::wstring g_animation;
std::wstring g_arrivalAnimation;
std::vector<PendingMove> g_pending;
std::vector<Arrival> g_arrivals;
std::atomic<DWORD> g_gameThread = 0;

void QueueStock(void* queue, char* command, std::int32_t a, std::int32_t b) {
  reinterpret_cast<QueueFn>(&UhcMoveStartQueueStock)(queue, nullptr, command, a, b);
}

void ReleaseCommand(char* command) {
  const void* table = Field<const void*>(command, 0);
  Field<DeleteCommandFn>(table, 8)(command, 1);
}

bool IsLiveOwned(const char* unit, std::int32_t player) {
  if (unit == nullptr || Field<float>(unit, 0x64) <= 0.0f || Field<std::int32_t>(unit, 0x6C) != -1) {
    return false;
  }
  const char* owner = Field<const char*>(unit, 0x44);
  return owner != nullptr && Field<std::int32_t>(owner, 0) == player;
}

std::uint8_t ActionType(const char* mgr) {
  const char* action = Field<const char*>(mgr, 0x24);
  return action == nullptr ? kIdle : Field<std::uint8_t>(action, 0x60);
}

bool ConfiguredTactic(const char* database, const char* set, const char* mgr) {
  const auto index = Field<std::int32_t>(mgr, 0xA8);
  const auto count = Field<std::int32_t>(set, 0x14);
  const auto* tactics = Field<const char* const*>(set, 0x10);
  if (tactics == nullptr || index < 0 || index >= count || tactics[index] == nullptr) {
    return false;
  }
  const auto nameId = Field<std::int32_t>(tactics[index], 8);
  const auto* names = Field<const wchar_t* const*>(database, 0x1FF0);
  const auto namesCount = Field<std::int32_t>(database, 0x1FF4);
  return names != nullptr && nameId >= 0 && nameId < namesCount && names[nameId] != nullptr &&
         _wcsicmp(names[nameId], g_tactic.c_str()) == 0;
}

bool SharesActors(const PendingMove& pending, const std::int32_t* ids, std::int32_t count) {
  return std::any_of(pending.actors.begin(), pending.actors.end(), [=](const Actor& actor) {
    return std::find(ids, ids + count, actor.id) != ids + count;
  });
}

void TickArrivals(char* world, std::int32_t now) {
  for (auto it = g_arrivals.begin(); it != g_arrivals.end();) {
    const auto& arrival = *it;
    const char* unit = arrival.world == world && now >= arrival.time ? kUnitById(world, arrival.id) : nullptr;
    const char* mgr = IsLiveOwned(unit, arrival.player) ? Field<const char*>(unit, 0x58) : nullptr;
    if (mgr == nullptr) {
      it = g_arrivals.erase(it);
      continue;
    }
    const auto type = ActionType(mgr);
    if (type == kMove || type == kMoveByGroup) {
      const float dx = Field<float>(unit, 0x14) - arrival.x;
      const float dz = Field<float>(unit, 0x1C) - arrival.z;
      it->moved |= dx * dx + dz * dz > 0.01f;
      ++it;
      continue;
    }
    if (type == kIdle && !arrival.moved && now - arrival.time < kStartTimeoutMs) {
      ++it;
      continue;
    }
    if (type == kIdle && arrival.moved) {
      char* game = *reinterpret_cast<char**>(kGame);
      const char* db = game == nullptr ? nullptr : Field<const char*>(game, 0x140);
      const char* proto = Field<const char*>(unit, 0x5C);
      const char* set = proto == nullptr ? nullptr : Field<const char*>(proto, 0x44);
      if (db != nullptr && set != nullptr && ConfiguredTactic(db, set, mgr)) {
        void* name = nullptr;
        kStringFrom(&name, g_arrivalAnimation.c_str());
        const auto animation = kResolve(unit, &name);
        kStringFree(&name);
        if (animation >= 0) {
          uhc::Log(L"moveStartAnimation: unit %d playing %ls on arrival at %d ms",
                   arrival.id, g_arrivalAnimation.c_str(), now);
          kSendAnim(game, arrival.player, arrival.id, animation, 0, 0, -1, 0);
        }
      }
    }
    it = g_arrivals.erase(it);
  }
}

void Tick(char* world, std::int32_t) {
  g_gameThread.store(GetCurrentThreadId(), std::memory_order_relaxed);
  const auto now = Field<std::int32_t>(world, 0x108);
  if (!g_arrivals.empty()) {
    TickArrivals(world, now);
  }
  for (auto it = g_pending.begin(); it != g_pending.end();) {
    auto& move = *it;
    bool valid = move.world == world && move.queue == Field<void*>(world, 8) && now >= move.time;
    bool busy = false;
    if (valid) {
      bool anyLive = false;
      for (Actor& actor : move.actors) {
        const char* unit = kUnitById(world, actor.id);
        if (!IsLiveOwned(unit, move.player) || Field<const char*>(unit, 0x58) == nullptr) {
          continue;
        }
        anyLive = true;
        const auto type = ActionType(Field<const char*>(unit, 0x58));
        actor.started |= type == kCinematic;
        busy |= type == kCinematic || (!actor.started && now - move.time < kStartTimeoutMs);
      }
      valid = anyLive;
    }
    if (valid && busy && now - move.time < kEndTimeoutMs) {
      ++it;
      continue;
    }
    if (valid) {
      uhc::Log(L"moveStartAnimation: %u unit(s), submitting original move at %d ms", move.actors.size(), now);
      if (!g_arrivalAnimation.empty()) {
        for (const auto& actor : move.actors) {
          const char* unit = kUnitById(world, actor.id);
          if (IsLiveOwned(unit, move.player)) {
            g_arrivals.push_back({world, move.player, actor.id, now,
                                  Field<float>(unit, 0x14), Field<float>(unit, 0x1C)});
          }
        }
      }
      QueueStock(move.queue, move.command, move.a, move.b);
    } else {
      ReleaseCommand(move.command);
    }
    it = g_pending.erase(it);
  }
}

bool DeferMove(char* game, char* world, void* queue, char* command, std::int32_t a, std::int32_t b,
               std::int32_t player, const std::int32_t* ids, std::int32_t count) {
  const auto* points = Field<const float*>(command, 0x4C);
  const char* db = Field<const char*>(game, 0x140);
  if (points == nullptr || Field<std::int32_t>(command, 0x50) <= 0 || db == nullptr || queue != Field<void*>(world, 8)) {
    return false;
  }

  PendingMove pending{world, queue, command, a, b, player, Field<std::int32_t>(world, 0x108), {}};
  void* name = nullptr;
  kStringFrom(&name, g_animation.c_str());
  for (std::int32_t i = 0; i < count; ++i) {
    const char* unit = kUnitById(world, ids[i]);
    const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
    const char* mgr = unit == nullptr ? nullptr : Field<const char*>(unit, 0x58);
    const char* protoName = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
    const char* set = proto == nullptr ? nullptr : Field<const char*>(proto, 0x44);
    if (!IsLiveOwned(unit, player) || protoName == nullptr || _stricmp(protoName, g_proto.c_str()) != 0 ||
        mgr == nullptr || set == nullptr || ActionType(mgr) != kIdle || !ConfiguredTactic(db, set, mgr)) {
      break;
    }
    const float dx = points[0] - Field<float>(unit, 0x14);
    const float dz = points[2] - Field<float>(unit, 0x1C);
    const auto animation = kResolve(unit, &name);
    if (animation < 0 || dx * dx + dz * dz < 0.01f) {
      break;
    }
    pending.actors.push_back({ids[i], animation});
  }
  kStringFree(&name);
  if (pending.actors.size() != static_cast<std::size_t>(count)) {
    return false;
  }

  uhc::Log(L"moveStartAnimation: %d unit(s), playing %ls at %d ms", count, g_animation.c_str(), pending.time);
  for (const auto& actor : pending.actors) {
    // This queue is on the issuing machine. Stock sends both the clip and the preserved move through the network.
    kSendAnim(game, player, actor.id, actor.animation, 0, 0, -1, 0);
  }
  g_pending.push_back(std::move(pending));
  return true;
}

void __fastcall Queue(void* queue, void*, char* command, std::int32_t a, std::int32_t b) {
  char* game = *reinterpret_cast<char**>(kGame);
  char* world = game == nullptr ? nullptr : Field<char*>(game, 0x13C);
  if (command != nullptr && world != nullptr && GetCurrentThreadId() == g_gameThread.load(std::memory_order_relaxed)) {
    const auto type = Field<std::uint8_t>(command, 0x81);
    const auto player = Field<std::int32_t>(command, 0x20);
    const auto* ids = Field<const std::int32_t*>(command, 0x40);
    const auto count = Field<std::int32_t>(command, 0x44);
    if ((type == 0 || type == 9 || type == 0x19) && player == Field<std::int32_t>(game, 0x3C0) &&
        ids != nullptr && count > 0 && count <= 256) {
      const auto caller = reinterpret_cast<std::uintptr_t>(_ReturnAddress());
      const auto* flags = Field<const std::uint8_t*>(command, 0x58);
      const bool groundMove = type == 0 && (caller == kMoveReturn || caller == kUiMoveReturn) &&
                              Field<std::int32_t>(command, 0x8C) == -1 && flags != nullptr && (flags[2] & 4) == 0;
      for (auto it = g_pending.begin(); it != g_pending.end();) {
        if (it->world != world) {
          ReleaseCommand(it->command);
          it = g_pending.erase(it);
        } else if (!SharesActors(*it, ids, count)) {
          ++it;
        } else if (groundMove && it->actors.size() == static_cast<std::size_t>(count) &&
                   std::all_of(it->actors.begin(), it->actors.end(), [=](const Actor& actor) {
                     return std::find(ids, ids + count, actor.id) != ids + count;
                   })) {
          ReleaseCommand(it->command);
          it->command = command;
          it->a = a;
          it->b = b;
          return;
        } else {
          std::erase_if(it->actors, [=](const Actor& actor) {
            return std::find(ids, ids + count, actor.id) != ids + count;
          });
          if (it->actors.empty()) {
            ReleaseCommand(it->command);
            it = g_pending.erase(it);
          } else {
            auto* remaining = Field<std::int32_t*>(it->command, 0x40);
            for (const Actor& actor : it->actors) {
              *remaining++ = actor.id;
            }
            *reinterpret_cast<std::int32_t*>(it->command + 0x44) = static_cast<std::int32_t>(it->actors.size());
            ++it;
          }
        }
      }
      if (groundMove && DeferMove(game, world, queue, command, a, b, player, ids, count)) {
        return;
      }
    }
  }
  QueueStock(queue, command, a, b);
}

}  // namespace

extern "C" {
void* g_uhcMoveStartQueue = reinterpret_cast<void*>(&Queue);
}

namespace uhc {

Outcome ApplyMoveStart(const Config& config) {
  const auto* args = config.First("moveStartAnimation");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  if ((args->size() != 3 && args->size() != 4) ||
      std::any_of(args->begin(), args->end(), [](const std::string& name) { return name.empty(); })) {
    Log(L"moveStartAnimation: expected <proto> <tactic> <animation> [arrivalAnimation]");
    return Outcome::kFailed;
  }
  g_proto = (*args)[0];
  g_tactic.assign((*args)[1].begin(), (*args)[1].end());
  g_animation.assign((*args)[2].begin(), (*args)[2].end());
  if (args->size() == 4) {
    g_arrivalAnimation.assign((*args)[3].begin(), (*args)[3].end());
  }
  if (!VerifyAll("moveStartAnimation", {&sites::kNetCommandQueue, &sites::kUnitById, &sites::kBStringFromWide,
                                      &sites::kBStringFree, &sites::kMoveStartResolveAnim,
                                      &sites::kMoveStartSendAnim, &sites::kMoveStartQueueCall,
                                      &sites::kMoveStartUiQueueCall}) ||
      !AddWorldTick(&Tick) || !WriteJmp(sites::kNetCommandQueue.va,
                                      reinterpret_cast<const void*>(&UhcMoveStartQueueHook), 8)) {
    return Outcome::kFailed;
  }
  Log(L"moveStartAnimation: %hs in %ls uses %ls before beginning a move (multiplayer unverified)",
      g_proto.c_str(), g_tactic.c_str(), g_animation.c_str());
  return Outcome::kApplied;
}

}  // namespace uhc
