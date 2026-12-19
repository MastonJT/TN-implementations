// See trainqueue.h. The stubs are in hooks/trainqueue_hooks.asm.
#include "trainqueue.h"

#include <cstddef>
#include <cstdint>

#include "generated/sites.h"
#include "log.h"
#include "patch.h"

extern "C" {
void UhcTrainEnqueueTailHook();
void UhcTrainEntryCancelHook();
void UhcTrainCancelRefundHook();
}

namespace {

constexpr std::size_t kMax = 4;

template <typename T>
struct List {
  T items[kMax] = {};
  std::size_t count = 0;
  bool installed = false;
};

List<uhc::TrainEnqueued> g_enqueued;
List<uhc::TrainEntryCancelled> g_entryCancelled;
List<uhc::TrainActionCancelled> g_actionCancelled;
List<uhc::TrainPointsFilter> g_filters;
List<uhc::MaintainPointsFilter> g_maintainFilters;

template <typename T>
bool Add(List<T>& list, const char* feature, T item, const uhc::Site& site, std::uint32_t va, const void* hook,
         std::size_t length) {
  if (list.count >= kMax) {
    uhc::Log(L"%hs: the Train queue observers are full", feature);
    return false;
  }
  if (!list.installed) {
    if (!uhc::VerifyAll(feature, {&site}) || !uhc::WriteJmp(va, hook, length)) {
      return false;
    }
    list.installed = true;
  }
  list.items[list.count++] = item;
  return true;
}

}  // namespace

extern "C" void __stdcall UhcTrainEnqueued(char* action, char* player, std::int32_t added) {
  for (std::size_t i = 0; i < g_enqueued.count; ++i) {
    g_enqueued.items[i](action, player, added);
  }
}

extern "C" void __stdcall UhcTrainEntryCancel(char* action, std::int32_t index) {
  const std::int32_t count = *reinterpret_cast<const std::int32_t*>(action + 0x74);
  if (index < 0 || index >= count) {
    index = count - 1;  // as FUN_009EB363 does
  }
  if (index < 0) {
    return;
  }
  for (std::size_t i = 0; i < g_entryCancelled.count; ++i) {
    g_entryCancelled.items[i](action, index);
  }
}

extern "C" void __stdcall UhcTrainCancelRefund(char* action) {
  for (std::size_t i = 0; i < g_actionCancelled.count; ++i) {
    g_actionCancelled.items[i](action);
  }
}

namespace uhc {

bool AddTrainEnqueueObserver(const char* feature, TrainEnqueued observer) {
  return Add(g_enqueued, feature, observer, sites::kTrainEnqueueTail, 0x009EB2F6,
             reinterpret_cast<const void*>(&UhcTrainEnqueueTailHook), 6);
}

bool AddTrainEntryCancelObserver(const char* feature, TrainEntryCancelled observer) {
  return Add(g_entryCancelled, feature, observer, sites::kTrainEntryCancelHead, 0x009EB363,
             reinterpret_cast<const void*>(&UhcTrainEntryCancelHook), 5);
}

bool AddTrainActionCancelObserver(const char* feature, TrainActionCancelled observer) {
  return Add(g_actionCancelled, feature, observer, sites::kTrainCancelRefundLoop, 0x009EB56B,
             reinterpret_cast<const void*>(&UhcTrainCancelRefundHook), 7);
}

void AddTrainPointsFilter(TrainPointsFilter filter) {
  if (g_filters.count < kMax) {
    g_filters.items[g_filters.count++] = filter;
  }
}

float FilterTrainPoints(const char* action, float points) {
  for (std::size_t i = 0; i < g_filters.count; ++i) {
    points = g_filters.items[i](action, points);
  }
  return points;
}

void AddMaintainPointsFilter(MaintainPointsFilter filter) {
  if (g_maintainFilters.count < kMax) {
    g_maintainFilters.items[g_maintainFilters.count++] = filter;
  }
}

float FilterMaintainPoints(const char* action, float points) {
  for (std::size_t i = 0; i < g_maintainFilters.count; ++i) {
    points = g_maintainFilters.items[i](action, points);
  }
  return points;
}

}  // namespace uhc
