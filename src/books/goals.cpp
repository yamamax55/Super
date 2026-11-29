#include "books/goals.h"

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
    check.waste = check.wasteRatePct <= goals.wasteRatePct;
    return check;
}

}  // namespace sm
