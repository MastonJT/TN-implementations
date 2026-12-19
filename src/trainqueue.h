// The Train queue, shared by the keys that change what a queued unit is or what a block costs in time
// (roundRobinTrain, increasingTrainBlocks). Three hooks in the Train action (vtable 0xB98388), each written the first
// time a key asks for it, after checking the stock bytes:
//  - the enqueue FUN_009EAC35's tail, after its entry loop (0x9EB2F6): the entries it just added;
//  - the head of the one-entry cancel FUN_009EB363 (one caller, 0x9CA58A: a queue item cancelled from a Train action
//    that is not a block), before the entry is refunded and removed;
//  - the Train setState's refund of every entry (new state 13h, from a queued or running action: a block cancelled,
//    or a queue the update cancels), at 0x9EB56B, before the refunds.
// And the train points filters, asked by liveBuildingWorkRate's refresh of [action+64h] (workrate.cpp), and the
// Maintain points filters, asked by its refresh of a Maintain action's [action+6Ch].
#pragma once

#include <cstdint>

namespace uhc {

// After the enqueue added `added` entries (the last ones of [action+70h], count [action+74h]) for `player`, the
// trainer's owner. The action's points [+64h] are set (for its first entry); `added` may be 0.
using TrainEnqueued = void (*)(char* action, char* player, std::int32_t added);
bool AddTrainEnqueueObserver(const char* feature, TrainEnqueued observer);

// Before entry `index` (already clamped as the game does: out of range means the last) of `action` is cancelled.
using TrainEntryCancelled = void (*)(char* action, std::int32_t index);
bool AddTrainEntryCancelObserver(const char* feature, TrainEntryCancelled observer);

// Before every entry of `action` is refunded because the action is cancelled (state 13h from a running action).
using TrainActionCancelled = void (*)(char* action);
bool AddTrainActionCancelObserver(const char* feature, TrainActionCancelled observer);

// A Train action's points [+64h]: `points` is what the stock rule gives now for its first entry (one unit's
// TrainPoints); return the points to use. Asked in the order added, each with the previous result.
using TrainPointsFilter = float (*)(const char* action, float points);
void AddTrainPointsFilter(TrainPointsFilter filter);
float FilterTrainPoints(const char* action, float points);

// The same for a Maintain action's cycle points [+6Ch] (count [+68h] x TrainPoints of proto [+64h]), asked by
// liveBuildingWorkRate's refresh of them on every tick of the Maintain update.
using MaintainPointsFilter = float (*)(const char* action, float points);
void AddMaintainPointsFilter(MaintainPointsFilter filter);
float FilterMaintainPoints(const char* action, float points);

}  // namespace uhc
