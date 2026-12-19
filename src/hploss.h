// Every loss of hit points that goes through the engine's "add hit points" (0x4823A3): hits of any kind, area damage,
// poison. One hook, shared with overhealSources and overhealDecay (overhealsources.cpp).
#pragma once

namespace uhc {

// Called with the unit and the negative amount before the loss is applied, so it may still kill the unit, in the order
// the keys added them. It can run inside an update over the unit's own actions: change nothing on the unit here.
using HpLossObserver = void (*)(const char* unit, float amount);

// The key also calls InstallOverhealAddHook, after checking OverhealAddHookInstalled() ? kHpSetter : kOverhealAddEntry.
bool AddHpLossObserver(HpLossObserver observer);

bool InstallOverhealAddHook();
bool OverhealAddHookInstalled();

}  // namespace uhc
