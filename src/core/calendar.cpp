// The calendar of the game (calendar.h, docs/detail-world-model.md section 2.1).
#include "core/calendar.h"

#include <algorithm>
#include <cstdint>

namespace sm {

namespace {

// a / b rounded towards minus infinity (b > 0).
constexpr std::int64_t floorDiv(std::int64_t a, std::int64_t b) {
    return a >= 0 ? a / b : -((-a + b - 1) / b);
}

constexpr bool isLeapYear(int year) {
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

constexpr int daysInMonth(int year, int month) {
    constexpr int table[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2 && isLeapYear(year)) return 29;
    return table[month - 1];
}

// Days since 1970-01-01 of a proleptic Gregorian date. Negative for dates before 1970.
// The year is counted from March, so that the leap day is the last day of the year.
std::int64_t toDays(const Date& date) {
    const std::int64_t y = date.year - (date.month <= 2 ? 1 : 0);
    const std::int64_t era = floorDiv(y, 400);
    const std::int64_t yoe = y - era * 400;                                   // [0, 399]
    const std::int64_t m = date.month <= 2 ? date.month + 9 : date.month - 3;  // 0 = March .. 11 = February
    const std::int64_t doy = (153 * m + 2) / 5 + date.day - 1;                // [0, 365]
    const std::int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;           // [0, 146096]
    return era * 146097 + doe - 719468;
}

// The inverse of toDays.
Date toDate(std::int64_t days) {
    const std::int64_t z = days + 719468;
    const std::int64_t era = floorDiv(z, 146097);
    const std::int64_t doe = z - era * 146097;                                        // [0, 146096]
    const std::int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;  // [0, 399]
    const std::int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);                // [0, 365]
    const std::int64_t mp = (5 * doy + 2) / 153;                                      // [0, 11], 0 = March
    Date date;
    date.day = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
    date.month = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
    date.year = static_cast<int>(yoe + era * 400 + (date.month <= 2 ? 1 : 0));
    return date;
}

// 0 Monday .. 6 Sunday. 1970-01-01 was a Thursday.
int weekdayOf(std::int64_t days) {
    return static_cast<int>(((days % 7) + 7 + 3) % 7);
}

std::string twoDigits(int value) {
    std::string text = std::to_string(value);
    if (text.size() < 2) text.insert(text.begin(), '0');
    return text;
}

}  // namespace

Date dateOfDay(const Calendar& cal, int day) {
    return toDate(toDays(cal.start) + day);
}

int weekdayOfDay(const Calendar& cal, int day) {
    return weekdayOf(toDays(cal.start) + day);
}

bool isWeekend(const Calendar& cal, int day) {
    const int weekday = weekdayOfDay(cal, day);
    return weekday == 5 || weekday == 6;
}

bool isPaydayEffect(const Calendar& cal, int day) {
    const std::int64_t today = toDays(cal.start) + day;
    Date payday = toDate(today);
    // A payday beyond the end of the month is its last day.
    payday.day = std::max(1, std::min(cal.paydayOfMonth, daysInMonth(payday.year, payday.month)));
    std::int64_t effect = toDays(payday);
    while (weekdayOf(effect) >= 5) --effect;  // back to the previous weekday (a Friday)
    return today == effect || today == effect + 1;
}

std::string dateText(const Calendar& cal, int day) {
    static const char* const kWeekday[7] = {"月", "火", "水", "木", "金", "土", "日"};
    const Date date = dateOfDay(cal, day);
    return std::to_string(date.year) + "-" + twoDigits(date.month) + "-" + twoDigits(date.day) + "（" +
           kWeekday[weekdayOfDay(cal, day)] + "）";
}

}  // namespace sm
