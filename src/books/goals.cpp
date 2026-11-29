#include "books/goals.h"

#include <cmath>

namespace sm {

GoalCheck checkGoals(const MonthGoals& goals, const LedgerTotals& month) {
    // Without a day on record there is no mean of customers a day: nothing is reached and both rates stay 0.
    if (month.days <= 0) return GoalCheck{};

    GoalCheck check;
    check.customersPerDay = static_cast<double>(month.customers) / static_cast<double>(month.days);
    if (month.revenue == 0)
        check.wasteRatePct = month.waste == 0 ? 0.0 : 100.0;  // no revenue: 0 without waste, 100 with any
    else
        check.wasteRatePct = static_cast<double>(month.waste) / static_cast<double>(month.revenue) * 100.0;

    check.grossMargin = month.grossMargin >= goals.grossMargin;
    check.customers = check.customersPerDay >= goals.customersPerDay;
    // The waste rate is judged as whole numbers, in hundredths of a percent (tasks/m1-sweep B16): 7 on 1,000 is 0.7 percent
    // exactly, which as doubles is just above 0.7. Without revenue: reached without waste, not with any.
    const long long bp = std::llround(goals.wasteRatePct * 100.0);
    check.waste = month.waste * 10000 <= bp * month.revenue;
    return check;
}

}  // namespace sm
