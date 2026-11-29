#pragma once
// The seasons of the categories and the yearly events (docs/requirements.md F15): values by month and by day that are
// added to the log rates of the model. Pure data and functions; nothing here reads files.
#include <array>
#include <map>
#include <string>
#include <vector>

#include "core/calendar.h"

namespace sm {

// A yearly event (docs/requirements.md F15, tasks/m3-season): from one month and day to another, both included. A range
// that ends before it starts runs over the new year (12/29 - 1/3). visit: added to the log visit rate on its days;
// categories: category id -> added to the log rate of buying the category.
struct MonthDay { int month = 1, day = 1; };
struct SeasonEvent {
    std::string id, label;                       // label: UTF-8, shown to the player
    MonthDay from, to;
    double visit = 0.0;
    std::map<std::string, double> categories;
};
struct SeasonData {
    std::map<std::string, std::array<double, 12>> monthSeason;   // category id -> the log rate by month (index 0 = January)
    std::vector<SeasonEvent> events;                            // id order
};
// Whether the date is within the event (both ends included; over the new year when to is before from).
bool eventOn(const SeasonEvent& event, const Date& date);
// The events on the date, in id order.
std::vector<const SeasonEvent*> eventsOn(const SeasonData& data, const Date& date);
// The month's season value of the category (0 when the category is not listed).
double monthSeason(const SeasonData& data, const std::string& categoryId, int month);
// The sums over the events on the date: the visit value, and the value of each category (only categories with a value).
struct EventDay { double visit = 0.0; std::map<std::string, double> categories; std::vector<std::string> labels; };
EventDay eventDay(const SeasonData& data, const Date& date);
// The problems of the data: a month outside 1..12, a day outside 1..31 (and 2/30, 2/31, 4/31, 6/31, 9/31, 11/31),
// a duplicate or empty event id, an empty label, an unknown category (in monthSeason or an event), a value outside
// -1.0..1.0. Each problem is one English line. Empty: none.
std::vector<std::string> seasonProblems(const SeasonData& data, const std::vector<std::string>& categoryIds);

}  // namespace sm
