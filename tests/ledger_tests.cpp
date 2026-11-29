#include "vendor/doctest/doctest.h"
#include <initializer_list>
#include <vector>
#include "books/ledger.h"

namespace {

using sm::DaySummary;
using sm::ObsLog;

// A summary whose values tell the day and the band apart: day d has d + 1, d + 2 and d + 4 customers in the bands, a revenue of
// 1000 + d, and one more in every other column.
DaySummary summaryOf(int day) {
    DaySummary summary;
    summary.day = day;
    summary.customers = {day + 1, day + 2, day + 4};
    summary.revenue = 1000 + day;
    summary.grossMargin = 700 + day;
    summary.waste = 50 + day;
    summary.labor = 200 + day;
    summary.utilities = 100 + day;
    summary.rent = 10 + day;
    summary.flyer = 5 + day;
    return summary;
}

// The summaries of the days firstDay .. lastDay, in day order.
ObsLog logOf(int firstDay, int lastDay) {
    ObsLog log;
    for (int day = firstDay; day <= lastDay; ++day) log.days.push_back(summaryOf(day));
    return log;
}

bool allZero(const sm::LedgerTotals& totals) {
    return totals.days == 0 && totals.customers == 0 && totals.revenue == 0 && totals.grossMargin == 0 && totals.waste == 0
        && totals.labor == 0 && totals.utilities == 0 && totals.rent == 0 && totals.flyer == 0 && totals.costOfGoods() == 0
        && totals.expenses() == 0 && totals.operatingProfit() == 0;
}

// A month as the books list it: the game days firstDay .. lastDay, whether it is complete, and its days on record and revenue.
struct MonthRow {
    int year, month;
    int firstDay, lastDay;
    bool complete;
    int days;
    long long revenue;
};

void checkMonths(const sm::Calendar& cal, const ObsLog& log, std::initializer_list<MonthRow> rows) {
    const std::vector<sm::MonthLedger> months = sm::monthLedgers(cal, log);
    REQUIRE(months.size() == rows.size());
    size_t i = 0;
    for (const MonthRow& row : rows) {
        const sm::MonthLedger& month = months[i++];
        INFO("the month " << row.year << '-' << row.month);
        CHECK(month.year == row.year);
        CHECK(month.month == row.month);
        CHECK(month.firstDay == row.firstDay);
        CHECK(month.lastDay == row.lastDay);
        CHECK(month.complete == row.complete);
        CHECK(month.totals.days == row.days);
        CHECK(month.totals.revenue == row.revenue);
    }
}

}  // namespace

TEST_CASE("testLedgerTotals") {
    const sm::Calendar cal{};   // day 0 is 2027-04-01: the days 0 .. 29 are April and the day 30 is May 1

    // The empty log: no day and no month.
    CHECK(allZero(sm::ledgerTotals(ObsLog(), 0, 29)));
    CHECK(sm::monthLedgers(cal, ObsLog()).empty());

    // A range of the days 0 .. 9 on record. Both ends of the range are in; a range without a day on record is all 0.
    {
        struct RangeRow {
            int fromDay, toDay;
            int days;
            long long customers;
            long long revenue, grossMargin, waste, labor, utilities, rent, flyer;
        };
        const ObsLog log = logOf(0, 9);
        const RangeRow ranges[] = {
            {3, 5, 3, 57, 3012, 2112, 162, 612, 312, 42, 27},   // the days 3, 4 and 5
            {4, 4, 1, 19, 1004, 704, 54, 204, 104, 14, 9},     // one day
            {5, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0},                 // toDay < fromDay
            {100, 110, 0, 0, 0, 0, 0, 0, 0, 0, 0},             // no day on record
        };
        for (const RangeRow& row : ranges) {
            const sm::LedgerTotals totals = sm::ledgerTotals(log, row.fromDay, row.toDay);
            INFO("the days " << row.fromDay << " .. " << row.toDay);
            CHECK(totals.days == row.days);
            CHECK(totals.customers == row.customers);
            CHECK(totals.revenue == row.revenue);
            CHECK(totals.grossMargin == row.grossMargin);
            CHECK(totals.waste == row.waste);
            CHECK(totals.labor == row.labor);
            CHECK(totals.utilities == row.utilities);
            CHECK(totals.rent == row.rent);
            CHECK(totals.flyer == row.flyer);
        }
    }

    // The weekly report (independent review P2, 2 x 3 = 6): the latest 7 days and the 7 before, at the bounds.
    {
        const struct { int firstDay, lastDay; int latest, before; long long latestRevenue; } weeks[] = {
            {0, 2, 3, 0, 3003},      // fewer than 7 days: those only, no earlier week
            {0, 6, 7, 0, 7021},      // exactly 7
            {0, 13, 7, 7, 7070},     // exactly 14: both full
            {0, 14, 7, 7, 7077},     // 15: the first day falls out
        };
        for (const auto& w : weeks) {
            const sm::WeekLedger week = sm::weekLedger(logOf(w.firstDay, w.lastDay));
            INFO("the days " << w.firstDay << " .. " << w.lastDay);
            CHECK(week.latest.days == w.latest);
            CHECK(week.before.days == w.before);
            CHECK(week.latest.revenue == w.latestRevenue);
        }
        CHECK(sm::weekLedger(ObsLog()).latest.days == 0);
    }

    // The derived values follow their formulas.
    {
        const sm::LedgerTotals totals = sm::ledgerTotals(logOf(3, 5), 3, 5);
        CHECK(totals.costOfGoods() == 900);       // 3012 - 2112
        CHECK(totals.expenses() == 1155);         // 162 + 612 + 312 + 42 + 27
        CHECK(totals.operatingProfit() == 957);   // 2112 - 1155
    }

    // The days 0 .. 34 on record: April (the days 0 .. 29) and the first 5 days of May (the days 30 .. 60).
    checkMonths(cal, logOf(0, 34), {
        {2027, 4, 0, 29, true, 30, 30435},
        {2027, 5, 30, 60, false, 5, 5160},
    });

    // The record ends on the last day of April: one month, complete. One day earlier: not complete.
    checkMonths(cal, logOf(0, 29), {{2027, 4, 0, 29, true, 30, 30435}});
    checkMonths(cal, logOf(0, 28), {{2027, 4, 0, 29, false, 29, 29406}});

    // The days 10 .. 12 are missing: April has the days on record.
    {
        ObsLog log = logOf(0, 9);
        for (int day = 13; day <= 34; ++day) log.days.push_back(summaryOf(day));
        checkMonths(cal, log, {
            {2027, 4, 0, 29, true, 27, 27402},
            {2027, 5, 30, 60, false, 5, 5160},
        });
    }

    // No day on record in May and June: the two months are not listed.
    {
        ObsLog log = logOf(0, 9);
        for (int day = 91; day <= 100; ++day) log.days.push_back(summaryOf(day));
        checkMonths(cal, log, {
            {2027, 4, 0, 29, false, 10, 10045},
            {2027, 7, 91, 121, false, 10, 10955},
        });
    }

    // Day 0 is the 15th of April: the first month starts at day 0 and ends on the last day of April (the day 15).
    {
        sm::Calendar mid;
        mid.start.day = 15;
        checkMonths(mid, logOf(0, 20), {
            {2027, 4, 0, 15, true, 16, 16120},
            {2027, 5, 16, 46, false, 5, 5090},
        });
    }
}
