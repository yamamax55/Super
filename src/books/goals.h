#pragma once
// The monthly goals (docs/requirements.md F17, tasks/m1-goals): whether a closed month's totals reached the scenario's goals.
#include "books/ledger.h"

namespace sm {

struct MonthGoals {
    Yen grossMargin = 0;            // at least this gross margin in the month
    double customersPerDay = 0.0;   // at least this mean of customers a day (over the days on record)
    double wasteRatePct = 0.0;      // at most this waste, as a percent of the revenue
};
struct GoalCheck {
    bool grossMargin = false, customers = false, waste = false;
    double customersPerDay = 0.0;   // the month's mean of customers a day
    double wasteRatePct = 0.0;      // the month's waste as a percent of its revenue
    int met() const { return (grossMargin ? 1 : 0) + (customers ? 1 : 0) + (waste ? 1 : 0); }
};
// The three goals are judged one by one: gross margin >= goal, customers a day >= goal, waste rate <= goal (exactly the goal
// counts as reached). customers a day = customers / days. waste rate = waste / revenue x 100; with no revenue it is 0 when
// there is no waste and 100 otherwise. A month with no day on record (days 0): nothing is reached and both rates are 0.
GoalCheck checkGoals(const MonthGoals& goals, const LedgerTotals& month);

}  // namespace sm
