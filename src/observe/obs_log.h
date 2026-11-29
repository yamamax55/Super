#pragma once
// The observations (docs/detail-observation-belief.md section 2.1, MVP columns). What the store manager can know: no true
// coefficient, no expected value, no visitors by segment, no lost demand.
#include <array>
#include <map>
#include <string>
#include <vector>
#include "core/game_data.h"
#include "model/effects.h"

namespace sm {

struct DaySummary {
    int day = 0; bool rain = false; int maxTemp = 0; bool weekend = false; bool payday = false;
    std::array<int, 3> customers{};
    Yen revenue = 0, grossMargin = 0, waste = 0, costs = 0, cashEnd = 0;
    Yen labor = 0, utilities = 0, rent = 0, flyer = 0;   // the parts of costs (tasks/m1-books)
    std::array<double, 3> waitMinutes{};   // the mean wait at the registers by band (tasks/m1-staff)
    int waitedTooLong = 0;                 // visitors who waited too long or found no register (what the staff hear)
};
struct ProductDay {
    int day = 0; std::string productId; std::array<int, 3> sold{}; std::array<bool, 3> stockout{}; Yen revenue = 0; int discarded = 0;
    int markdownSold = 0;   // sold before closing at the markdown (tasks/m1-markdown)
};
struct DayCauses { int day = 0; Causes causes; };   // observable causes only
// A hint from 「聞き込み」 (tasks/m2): the revealed effect is the real hidden one or a decoy; the log cannot tell which.
struct Hint { int day = 0; std::string effectId; std::string text; };

// The shown reputation level for the observations: the five stars of the desk (1..5) as 0.2..1.0, from the inner level 0..1.
inline double reputationShown(double innerLevel) {
    int stars = 1 + static_cast<int>(innerLevel * 1000.0) / 200;
    stars = stars < 1 ? 1 : (stars > 5 ? 5 : stars);
    return stars / 5.0;
}

struct ObsLog {
    std::vector<DaySummary> days;          // day order
    std::vector<ProductDay> products;      // day, then productId order
    std::vector<DayCauses> causes;         // day order
    std::vector<Hint> hints;               // day order
    const DaySummary* summary(int day) const;
    const DayCauses* causesOf(int day) const;
};

}  // namespace sm
