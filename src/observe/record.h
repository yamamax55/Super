#pragma once
// The only writer of ObsLog (docs/detail-observation-belief.md section 1). Reads the day's result and the state after closing.
#include "observe/obs_log.h"
#include "world/day.h"

namespace sm {
void recordDay(const GameData& data, const DayResult& result, const WorldState& afterClose, ObsLog& log);
}
