#include "takedamage.h"

#include <cstddef>

#include "generated/sites.h"
#include "log.h"
#include "patch.h"

namespace {

constexpr std::size_t kMax = 8;

using StockFn = float(__fastcall*)(char* unit, void* unused, std::int32_t player, std::int32_t proto, char* action,
                                   std::int32_t attacker, float multiplier, float damage, float cap, std::int32_t p8,
                                   std::int32_t p9, std::int32_t p10, std::int32_t p11, std::int32_t p12,
                                   std::int32_t p13);

uhc::TakeDamageHandler g_handlers[kMax] = {};
std::size_t g_handlerCount = 0;
uhc::TakeDamageObserver g_observers[kMax] = {};
std::size_t g_observerCount = 0;
uhc::TakeDamageGuard g_guards[kMax] = {};
std::size_t g_guardCount = 0;
bool g_installed = false;

}  // namespace

extern "C" {
void UhcTakeDamageStock();  // hooks/takedamage_hooks.asm: the stolen sub esp,8Ch, then the stock body
void UhcTakeDamageHook();

// Same frame as the stock thiscall: ECX = the unit hit, the 13 stack arguments, ret 34h.
float __fastcall UhcTakeDamage(char* unit, void*, std::int32_t player, std::int32_t proto, char* action,
                               std::int32_t attacker, float multiplier, float damage, float cap, std::int32_t p8,
                               std::int32_t p9, std::int32_t p10, std::int32_t p11, std::int32_t p12,
                               std::int32_t p13) {
  const uhc::TakeDamageArgs args{player, proto, action, attacker, multiplier, damage, cap,
                                 p8,     p9,    p10,    p11,      p12,        p13};
  float dealt = 0.0f;
  bool handled = false;
  for (std::size_t i = 0; i < g_handlerCount && !handled; ++i) {
    handled = g_handlers[i](unit, args, &dealt);
  }
  if (!handled) {
    dealt = uhc::TakeDamageStock(unit, args);
  }
  for (std::size_t i = 0; i < g_observerCount; ++i) {
    g_observers[i](unit, args, dealt);
  }
  return dealt;
}

void* g_uhcTakeDamage = reinterpret_cast<void*>(&UhcTakeDamage);
}

namespace {

bool Install() {
  if (g_installed) {
    return true;
  }
  // sub esp,8Ch at 0x49B3D9; the trampoline re-executes it and goes on at 0x49B3DF.
  if (!uhc::VerifyAll("TakeDamage", {&uhc::sites::kTakeDamageEntry}) ||
      !uhc::WriteJmp(uhc::sites::kTakeDamageEntry.va, reinterpret_cast<const void*>(&UhcTakeDamageHook), 6)) {
    return false;
  }
  g_installed = true;
  return true;
}

}  // namespace

namespace uhc {

float TakeDamageStock(char* unit, const TakeDamageArgs& a) {
  for (std::size_t i = 0; i < g_guardCount; ++i) {
    if (g_guards[i](unit, a)) {
      return 0.0f;
    }
  }
  return reinterpret_cast<StockFn>(&UhcTakeDamageStock)(unit, nullptr, a.player, a.proto, a.action, a.attacker,
                                                         a.multiplier, a.damage, a.cap, a.p8, a.p9, a.p10, a.p11,
                                                         a.p12, a.p13);
}

bool AddTakeDamageHandler(TakeDamageHandler handler) {
  if (g_handlerCount == kMax) {
    Log(L"TakeDamage: more than %u handlers", static_cast<unsigned>(kMax));
    return false;
  }
  if (!Install()) {
    return false;
  }
  g_handlers[g_handlerCount++] = handler;
  return true;
}

bool AddTakeDamageObserver(TakeDamageObserver observer) {
  if (g_observerCount == kMax) {
    Log(L"TakeDamage: more than %u observers", static_cast<unsigned>(kMax));
    return false;
  }
  if (!Install()) {
    return false;
  }
  g_observers[g_observerCount++] = observer;
  return true;
}

bool AddTakeDamageGuard(TakeDamageGuard guard) {
  if (g_guardCount == kMax) {
    Log(L"TakeDamage: more than %u guards", static_cast<unsigned>(kMax));
    return false;
  }
  if (!Install()) {
    return false;
  }
  g_guards[g_guardCount++] = guard;
  return true;
}

}  // namespace uhc
