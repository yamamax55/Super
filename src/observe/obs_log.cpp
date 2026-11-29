// The observations' lookups by day (docs/detail-observation-belief.md section 2.1).
#include "observe/obs_log.h"

namespace sm {

const DaySummary* ObsLog::summary(int day) const {
    for (const DaySummary& s : days) {
        if (s.day == day) return &s;
    }
    return nullptr;
}

const DayCauses* ObsLog::causesOf(int day) const {
    for (const DayCauses& c : causes) {
        if (c.day == day) return &c;
    }
    return nullptr;
}

}  // namespace sm
