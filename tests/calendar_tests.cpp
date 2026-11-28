// Tests of the calendar (src/core/calendar.h).
#include "vendor/doctest/doctest.h"

#include "core/calendar.h"

#include <string>

namespace {

bool sameDate(const sm::Date& date, int year, int month, int day) {
    return date.year == year && date.month == month && date.day == day;
}

}  // namespace

TEST_CASE("testCalendarPayday") {
    const sm::Calendar cal{sm::Date{2027, 4, 1}, 25};  // day 0 is Thursday 2027-04-01

    // Weekdays: 0 Monday .. 6 Sunday.
    CHECK(sm::weekdayOfDay(cal, 0) == 3);
    CHECK(sm::weekdayOfDay(cal, 1) == 4);
    CHECK(sm::weekdayOfDay(cal, 2) == 5);
    CHECK(sm::weekdayOfDay(cal, 3) == 6);
    CHECK(sm::weekdayOfDay(cal, 4) == 0);
    CHECK(sm::weekdayOfDay(cal, 5) == 1);
    CHECK(sm::weekdayOfDay(cal, 6) == 2);
    CHECK(sm::weekdayOfDay(cal, 7) == 3);
    CHECK(sm::isWeekend(cal, 2));
    CHECK(sm::isWeekend(cal, 3));
    CHECK_FALSE(sm::isWeekend(cal, 0));
    CHECK_FALSE(sm::isWeekend(cal, 1));
    CHECK_FALSE(sm::isWeekend(cal, 4));

    // Dates across the ends of months and of the year (2028 is a leap year).
    CHECK(sameDate(sm::dateOfDay(cal, 0), 2027, 4, 1));
    CHECK(sameDate(sm::dateOfDay(cal, 29), 2027, 4, 30));
    CHECK(sameDate(sm::dateOfDay(cal, 30), 2027, 5, 1));
    CHECK(sameDate(sm::dateOfDay(cal, 274), 2027, 12, 31));
    CHECK(sameDate(sm::dateOfDay(cal, 275), 2028, 1, 1));
    CHECK(sameDate(sm::dateOfDay(cal, 306), 2028, 2, 1));
    CHECK(sameDate(sm::dateOfDay(cal, 333), 2028, 2, 28));
    CHECK(sameDate(sm::dateOfDay(cal, 334), 2028, 2, 29));
    CHECK(sameDate(sm::dateOfDay(cal, 335), 2028, 3, 1));
    CHECK(sameDate(sm::dateOfDay(cal, 365), 2028, 3, 31));
    CHECK(sm::weekdayOfDay(cal, 334) == 1);  // 2028-02-29 is a Tuesday
    CHECK(sm::dateText(cal, 0) == "2027-04-01（木）");

    // R: the payday (the 25th) moves to the previous Friday when it is a Saturday or Sunday.
    // The effect is true on that day and the next day, and on no other day of the year.
    struct Payday {
        int day;
        const char* text;
    };
    const Payday paydays[] = {
        {22, "2027-04-23（金）"},   // the 25th is a Sunday
        {54, "2027-05-25（火）"},
        {85, "2027-06-25（金）"},
        {113, "2027-07-23（金）"},  // the 25th is a Sunday
        {146, "2027-08-25（水）"},
        {176, "2027-09-24（金）"},  // the 25th is a Saturday
        {207, "2027-10-25（月）"},
        {238, "2027-11-25（木）"},
        {267, "2027-12-24（金）"},  // the 25th is a Saturday
        {299, "2028-01-25（火）"},
        {330, "2028-02-25（金）"},
        {358, "2028-03-24（金）"},  // the 25th is a Saturday
    };
    int effectDays = 0;
    for (int day = 0; day <= 365; ++day) {
        if (sm::isPaydayEffect(cal, day)) ++effectDays;
    }
    CHECK(effectDays == 24);  // 12 months, 2 days each
    for (const Payday& payday : paydays) {
        CHECK(sm::dateText(cal, payday.day) == payday.text);
        CHECK(sm::isPaydayEffect(cal, payday.day));
        CHECK(sm::isPaydayEffect(cal, payday.day + 1));
        CHECK_FALSE(sm::isPaydayEffect(cal, payday.day - 1));
        CHECK_FALSE(sm::isPaydayEffect(cal, payday.day + 2));
    }

    // Another start: Monday 2024-01-01 (a leap year).
    const sm::Calendar leap{sm::Date{2024, 1, 1}, 25};
    CHECK(sm::weekdayOfDay(leap, 0) == 0);
    CHECK(sm::dateText(leap, 0) == "2024-01-01（月）");
    CHECK(sm::dateText(leap, 1) == "2024-01-02（火）");
    CHECK(sm::dateText(leap, 2) == "2024-01-03（水）");
    CHECK(sm::dateText(leap, 3) == "2024-01-04（木）");
    CHECK(sm::dateText(leap, 4) == "2024-01-05（金）");
    CHECK(sm::dateText(leap, 5) == "2024-01-06（土）");
    CHECK(sm::dateText(leap, 6) == "2024-01-07（日）");
    CHECK(sameDate(sm::dateOfDay(leap, 59), 2024, 2, 29));
    CHECK(sm::isPaydayEffect(leap, 24));  // Thursday 2024-01-25
    CHECK(sm::isPaydayEffect(leap, 25));
    CHECK_FALSE(sm::isPaydayEffect(leap, 23));
    CHECK_FALSE(sm::isPaydayEffect(leap, 26));
    CHECK(sm::dateText(leap, 53) == "2024-02-23（金）");  // the 25th of February is a Sunday
    CHECK(sm::isPaydayEffect(leap, 53));
    CHECK(sm::isPaydayEffect(leap, 54));
    CHECK_FALSE(sm::isPaydayEffect(leap, 52));
    CHECK_FALSE(sm::isPaydayEffect(leap, 55));

    // The leap day of the Gregorian calendar: 1900 and 2100 have none, 2000 has one.
    CHECK(sameDate(sm::dateOfDay(sm::Calendar{sm::Date{1900, 2, 27}, 25}, 1), 1900, 2, 28));
    CHECK(sameDate(sm::dateOfDay(sm::Calendar{sm::Date{1900, 2, 27}, 25}, 2), 1900, 3, 1));
    CHECK(sameDate(sm::dateOfDay(sm::Calendar{sm::Date{2000, 2, 27}, 25}, 2), 2000, 2, 29));
    CHECK(sameDate(sm::dateOfDay(sm::Calendar{sm::Date{2000, 2, 27}, 25}, 3), 2000, 3, 1));
    CHECK(sameDate(sm::dateOfDay(sm::Calendar{sm::Date{2100, 2, 27}, 25}, 1), 2100, 2, 28));
    CHECK(sameDate(sm::dateOfDay(sm::Calendar{sm::Date{2100, 2, 27}, 25}, 2), 2100, 3, 1));
}
