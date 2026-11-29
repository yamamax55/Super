#include "vendor/doctest/doctest.h"
#include "books/goals.h"

namespace {

using sm::GoalCheck;
using sm::LedgerTotals;
using sm::MonthGoals;
using sm::Yen;

// A month with the given days on record, customers, revenue, gross margin and waste (the other columns play no part).
LedgerTotals monthOf(int days, long long customers, Yen revenue, Yen grossMargin, Yen waste) {
    LedgerTotals month;
    month.days = days;
    month.customers = customers;
    month.revenue = revenue;
    month.grossMargin = grossMargin;
    month.waste = waste;
    return month;
}

// A month to judge against the goals, and what the check must say of it: whether each goal is reached, how many, and the
// two rates it reports.
struct Row {
    const char* name;
    LedgerTotals month;
    bool grossMargin, customers, waste;
    int met;
    double customersPerDay, wasteRatePct;
};

}  // namespace

TEST_CASE("testGoalCheck") {
    // 24,000 customers over 30 days is 800 a day; a waste of 100,000 on a revenue of 10,000,000 is 1 percent.
    const MonthGoals goals{6500000, 800.0, 1.0};
    const Row rows[]{
        {"exactly the goals", monthOf(30, 24000, 10000000, 6500000, 100000), true, true, true, 3, 800.0, 1.0},
        {"gross margin one short", monthOf(30, 24000, 10000000, 6499999, 100000), false, true, true, 2, 800.0, 1.0},
        {"one customer short", monthOf(30, 23999, 10000000, 6500000, 100000), true, false, true, 2, 799.9666666667, 1.0},
        {"waste one over", monthOf(30, 24000, 10000000, 6500000, 100001), true, true, false, 2, 800.0, 1.00001},
        {"no revenue, no waste", monthOf(30, 24000, 0, 0, 0), false, true, true, 2, 800.0, 0.0},
        {"no revenue, some waste", monthOf(30, 24000, 0, 0, 1), false, true, false, 1, 800.0, 100.0},
        {"no day on record", LedgerTotals{}, false, false, false, 0, 0.0, 0.0},
    };
    // 23,999 / 30 and 100,001 / 10,000,000 x 100 are not exactly representable: the rates are compared within 1e-9.
    for (const Row& row : rows) {
        CAPTURE(row.name);
        const GoalCheck check = checkGoals(goals, row.month);
        CHECK(check.grossMargin == row.grossMargin);
        CHECK(check.customers == row.customers);
        CHECK(check.waste == row.waste);
        CHECK(check.met() == row.met);
        CHECK(check.customersPerDay == doctest::Approx(row.customersPerDay).epsilon(1e-9));
        CHECK(check.wasteRatePct == doctest::Approx(row.wasteRatePct).epsilon(1e-9));
    }

    // Exactly the goals counts as reached: the rates are the goals themselves, not a rounding below or above them.
    const GoalCheck exact = checkGoals(goals, rows[0].month);
    CHECK(exact.customersPerDay == 800.0);
    CHECK(exact.wasteRatePct == 1.0);

    // G (tasks/m1-sweep B16): a waste of exactly 0.7 percent of the revenue is reached, though as doubles it is just above
    // 0.7; one unit more is not reached.
    const MonthGoals sevenths{6500000, 800.0, 0.7};
    CHECK(checkGoals(sevenths, monthOf(30, 24000, 1000, 6500000, 7)).waste);
    CHECK_FALSE(checkGoals(sevenths, monthOf(30, 24000, 1000, 6500000, 8)).waste);
}
