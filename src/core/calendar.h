#pragma once
// The calendar of the game (docs/detail-world-model.md section 2.1). day 0 is the scenario's start date.
#include <string>

namespace sm {

struct Date { int year = 2027, month = 4, day = 1; };

struct Calendar {
    Date start;   // the date of day 0
    int paydayOfMonth = 25;
};

Date dateOfDay(const Calendar& cal, int day);           // proleptic Gregorian
int weekdayOfDay(const Calendar& cal, int day);         // 0 Monday .. 6 Sunday
bool isWeekend(const Calendar& cal, int day);           // Saturday or Sunday (MVP: no holidays)
// The payday of the month moved to the previous weekday when it falls on a weekend; true on that day and the next day.
bool isPaydayEffect(const Calendar& cal, int day);
std::string dateText(const Calendar& cal, int day);     // "2027-04-01（木）" (UTF-8)

}  // namespace sm
