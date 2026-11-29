// The seasons of the categories and the yearly events (core/seasons.h). Pure functions over SeasonData: the events are
// taken in the order of data.events (id order) and the categories of each event in the order of their ids, so every sum
// is made in one fixed order.
#include "core/seasons.h"

#include <algorithm>
#include <string>
#include <vector>

namespace sm {

namespace {

// The place of the month and day in a year: a later date has a greater value.
int orderOfDay(int month, int day) { return month * 100 + day; }

// The latest day of the month that the data may name, for the months 1..12 (February 29 is a date in a leap year; which
// years are leap is the calendar's concern).
int lastDayOf(int month) {
    static const int days[12] = {31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return days[month - 1];
}

// Whether the value is within -1.0..1.0 (false for a value that is not a number).
bool inRange(double value) { return value >= -1.0 && value <= 1.0; }

// Whether the category is one of the known categories.
bool isKnown(const std::vector<std::string>& categoryIds, const std::string& categoryId) {
    return std::find(categoryIds.begin(), categoryIds.end(), categoryId) != categoryIds.end();
}

// Adds the problems of one end (from or to) of the range of the event.
void addDateProblems(const std::string& where, const char* end, const MonthDay& md, std::vector<std::string>& problems) {
    const std::string place = where + end + " ";
    if (md.month < 1 || md.month > 12)
        problems.push_back(place + "month " + std::to_string(md.month) + " is outside 1..12");
    if (md.day < 1 || md.day > 31)
        problems.push_back(place + "day " + std::to_string(md.day) + " is outside 1..31");
    else if (md.month >= 1 && md.month <= 12 && md.day > lastDayOf(md.month))
        problems.push_back(place + std::to_string(md.month) + "/" + std::to_string(md.day) + " is not a date");
}

}  // namespace

bool eventOn(const SeasonEvent& event, const Date& date) {
    const int day = orderOfDay(date.month, date.day);
    const int from = orderOfDay(event.from.month, event.from.day);
    const int to = orderOfDay(event.to.month, event.to.day);
    if (from <= to) return from <= day && day <= to;
    return day >= from || day <= to;   // over the new year
}

std::vector<const SeasonEvent*> eventsOn(const SeasonData& data, const Date& date) {
    std::vector<const SeasonEvent*> found;
    for (const SeasonEvent& event : data.events)
        if (eventOn(event, date)) found.push_back(&event);
    return found;
}

double monthSeason(const SeasonData& data, const std::string& categoryId, int month) {
    const auto it = data.monthSeason.find(categoryId);
    if (it == data.monthSeason.end() || month < 1 || month > 12) return 0.0;
    return it->second[static_cast<size_t>(month - 1)];
}

EventDay eventDay(const SeasonData& data, const Date& date) {
    EventDay day;
    for (const SeasonEvent* event : eventsOn(data, date)) {
        day.visit += event->visit;
        for (const auto& category : event->categories) day.categories[category.first] += category.second;
        day.labels.push_back(event->label);
    }
    return day;
}

std::vector<std::string> seasonProblems(const SeasonData& data, const std::vector<std::string>& categoryIds) {
    std::vector<std::string> problems;
    // The month seasons: in the order of the category ids, then of the months.
    for (const auto& season : data.monthSeason) {
        const std::string where = "monthSeason '" + season.first + "'";
        if (!isKnown(categoryIds, season.first)) problems.push_back("monthSeason: unknown category '" + season.first + "'");
        for (size_t month = 0; month < season.second.size(); ++month)
            if (!inRange(season.second[month]))
                problems.push_back(where + ": month " + std::to_string(month + 1) + " value "
                                  + std::to_string(season.second[month]) + " is outside -1.0..1.0");
    }
    // The events: in their order.
    std::vector<std::string> ids;
    for (size_t index = 0; index < data.events.size(); ++index) {
        const SeasonEvent& event = data.events[index];
        const std::string where = "event '" + event.id + "': ";
        if (event.id.empty()) problems.push_back("events[" + std::to_string(index) + "]: empty id");
        else if (std::find(ids.begin(), ids.end(), event.id) != ids.end()) problems.push_back(where + "duplicate id");
        ids.push_back(event.id);
        if (event.label.empty()) problems.push_back(where + "empty label");
        addDateProblems(where, "from", event.from, problems);
        addDateProblems(where, "to", event.to, problems);
        if (!inRange(event.visit))
            problems.push_back(where + "visit " + std::to_string(event.visit) + " is outside -1.0..1.0");
        for (const auto& category : event.categories) {
            if (!isKnown(categoryIds, category.first))
                problems.push_back(where + "unknown category '" + category.first + "'");
            if (!inRange(category.second))
                problems.push_back(where + "value " + std::to_string(category.second) + " of category '"
                                  + category.first + "' is outside -1.0..1.0");
        }
    }
    return problems;
}

}  // namespace sm
