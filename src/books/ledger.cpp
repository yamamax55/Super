#include "books/ledger.h"

namespace sm {
namespace {

bool inMonth(const Date& date, int year, int month) { return date.year == year && date.month == month; }

}  // namespace

LedgerTotals ledgerTotals(const ObsLog& log, int fromDay, int toDay) {
    LedgerTotals totals;
    for (const DaySummary& summary : log.days) {   // the log is in day order
        if (summary.day < fromDay || summary.day > toDay) continue;
        totals.days += 1;
        totals.customers += summary.customers[0] + summary.customers[1] + summary.customers[2];
        totals.revenue += summary.revenue;
        totals.grossMargin += summary.grossMargin;
        totals.waste += summary.waste;
        totals.labor += summary.labor;
        totals.utilities += summary.utilities;
        totals.rent += summary.rent;
        totals.flyer += summary.flyer;
    }
    return totals;
}

WeekLedger weekLedger(const ObsLog& log) {
    WeekLedger week;
    if (log.days.empty()) return week;
    const int last = log.days.back().day;
    week.latest = ledgerTotals(log, last - 6, last);
    week.before = ledgerTotals(log, last - 13, last - 7);
    return week;
}

std::vector<MonthLedger> monthLedgers(const Calendar& cal, const ObsLog& log) {
    std::vector<MonthLedger> months;
    if (log.days.empty()) return months;
    const int lastOnRecord = log.days.back().day;
    // Walk the calendar month by month, from the first day on record to the last one.
    int first = log.days.front().day;
    while (first <= lastOnRecord) {
        MonthLedger month;
        const Date date = dateOfDay(cal, first);
        month.year = date.year;
        month.month = date.month;
        month.firstDay = first;   // day 0 when the game starts in the middle of a month
        month.lastDay = first;
        // The month ends where the next day is in another month.
        while (inMonth(dateOfDay(cal, month.lastDay + 1), month.year, month.month)) ++month.lastDay;
        month.totals = ledgerTotals(log, month.firstDay, month.lastDay);
        // A month without a day on record is not listed.
        if (month.totals.days > 0) {
            month.complete = log.summary(month.lastDay) != nullptr;
            months.push_back(month);
        }
        first = month.lastDay + 1;
    }
    return months;
}

}  // namespace sm
