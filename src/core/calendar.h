#pragma once
// The calendar of the game (docs/detail-world-model.md section 2.1). day 0 is the scenario's start date.
#include <string>

namespace sm {

struct Date { int year = 2027, month = 4, day = 1; };

struct Calendar {
    Date start;   // the date of day 0
    int paydayOfMonth = 25;
    // Weather normals by month (index 0 = January; tools/ bakes them from JMA data later). MVP: Tokyo-like defaults.
    double rainRate[12] = {0.17,0.20,0.33,0.33,0.33,0.40,0.37,0.27,0.40,0.37,0.27,0.17};
    double tempMean[12] = {9.8,10.9,14.2,19.4,23.6,26.1,29.9,31.3,27.5,22.0,16.7,12.0};
    double tempSd = 3.0;
};

Date dateOfDay(const Calendar& cal, int day);           // proleptic Gregorian
int weekdayOfDay(const Calendar& cal, int day);         // 0 Monday .. 6 Sunday
bool isWeekend(const Calendar& cal, int day);           // Saturday or Sunday (MVP: no holidays)
// The payday of the month moved to the previous weekday when it falls on a weekend; true on that day and the next day.
bool isPaydayEffect(const Calendar& cal, int day);
std::string dateText(const Calendar& cal, int day);     // "2027-04-01（木）" (UTF-8)

}  // namespace sm
