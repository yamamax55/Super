#pragma once
// The books (docs/basic-design.md B09, tasks/m1-books): totals of the day summaries of the log, by a range of days and by
// calendar month. Pure functions of the ObsLog and the calendar: the screens list these and never add up themselves.
#include <vector>
#include "core/calendar.h"
#include "observe/obs_log.h"

namespace sm {

struct LedgerTotals {
    int days = 0;                 // the days on record in the range
    long long customers = 0;      // the bands' customers added up
    Yen revenue = 0, grossMargin = 0, waste = 0, labor = 0, utilities = 0, rent = 0, flyer = 0;
    Yen costOfGoods() const { return revenue - grossMargin; }
    Yen expenses() const { return waste + labor + utilities + rent + flyer; }
    Yen operatingProfit() const { return grossMargin - expenses(); }
};
// The totals of the day summaries with fromDay <= day <= toDay. No day on record in the range (or toDay < fromDay): all 0.
LedgerTotals ledgerTotals(const ObsLog& log, int fromDay, int toDay);

// The weekly report (tasks/m1-books): the 7 days up to the latest day on record (that day included) and the 7 days before them.
// Without a day on record both are empty (days 0); without a day in the earlier 7, that one is.
struct WeekLedger { LedgerTotals latest, before; };
WeekLedger weekLedger(const ObsLog& log);

struct MonthLedger {
    int year = 0, month = 0;      // the calendar month
    int firstDay = 0, lastDay = 0;  // its first and last game day (game day 0 is cal.start; the first month starts at day 0)
    bool complete = false;        // the log has a summary of lastDay
    LedgerTotals totals;
};
// One entry per calendar month with at least one day summary on record, in time order.
std::vector<MonthLedger> monthLedgers(const Calendar& cal, const ObsLog& log);

}  // namespace sm
