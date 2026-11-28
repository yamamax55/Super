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
};
struct ProductDay { int day = 0; std::string productId; std::array<int, 3> sold{}; std::array<bool, 3> stockout{}; Yen revenue = 0; int discarded = 0; };
struct DayCauses { int day = 0; Causes causes; };   // observable causes only

struct ObsLog {
    std::vector<DaySummary> days;          // day order
    std::vector<ProductDay> products;      // day, then productId order
    std::vector<DayCauses> causes;         // day order
    const DaySummary* summary(int day) const;
    const DayCauses* causesOf(int day) const;
};

}  // namespace sm
