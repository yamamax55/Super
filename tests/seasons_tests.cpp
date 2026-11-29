#include "vendor/doctest/doctest.h"
#include "core/seasons.h"
#include "test_paths.h"
#include "world/day.h"

#include <array>
#include <map>
#include <string>
#include <vector>

namespace {

using sm::Date;
using sm::EventDay;
using sm::MonthDay;
using sm::SeasonData;
using sm::SeasonEvent;

// The categories the data of this test may name.
const std::vector<std::string> categories{"fish", "meat", "deli"};

// An event of the given id and label over the given range, with the given visit value and no categories.
SeasonEvent eventOf(const std::string& id, const std::string& label, MonthDay from, MonthDay to, double visit) {
    SeasonEvent event;
    event.id = id;
    event.label = label;
    event.from = from;
    event.to = to;
    event.visit = visit;
    return event;
}

// A date of the given month and day in 2027.
Date dateOf(int month, int day) { return Date{2027, month, day}; }

// The ids of the events, in their order.
std::vector<std::string> idsOf(const std::vector<const sm::SeasonEvent*>& events) {
    std::vector<std::string> ids;
    for (const sm::SeasonEvent* event : events) ids.push_back(event->id);
    return ids;
}

// A month season with the same value in every month.
std::array<double, 12> monthsOf(double value) {
    std::array<double, 12> months{};
    months.fill(value);
    return months;
}

// Whether the map has exactly the expected categories with the expected values (within 1e-12), in the same order.
bool sameCategories(const std::map<std::string, double>& found, const std::map<std::string, double>& expected) {
    if (found.size() != expected.size()) return false;
    auto foundIt = found.begin();
    for (const auto& wanted : expected) {
        if (foundIt->first != wanted.first || doctest::Approx(foundIt->second).epsilon(1e-12) != wanted.second) return false;
        ++foundIt;
    }
    return true;
}

// Data without a problem: fish has a month season (-1.0 and 1.0 are allowed) and there is one event of one day.
SeasonData cleanData() {
    SeasonData data;
    data.monthSeason["fish"] = {0.0, 0.1, 0.2, 0.3, -0.3, -0.2, -0.1, 0.25, 0.5, 1.0, -1.0, 0.05};
    SeasonEvent event = eventOf("ev_clean", "Clean", MonthDay{2, 3}, MonthDay{2, 3}, 0.1);
    event.categories["fish"] = 0.2;
    event.categories["meat"] = -0.1;
    data.events.push_back(event);
    return data;
}

// The range of an event, a date, and whether the date is in the range.
struct OnRow {
    const char* name;
    MonthDay from, to;
    Date date;
    bool on;
};

// A date, the events on it (their ids and labels, in the order of the ids), the visit sum, and the category sums.
struct DayRow {
    const char* name;
    int month, day;
    std::vector<std::string> ids, labels;
    double visit;
    std::map<std::string, double> categories;
};

// A category, a month, and the month's season value.
struct MonthRow {
    const char* name;
    const char* category;
    int month;
    double value;
};

// A change of the clean data and the number of problems it must cause (0: the change is allowed).
struct ProblemRow {
    const char* name;
    void (*change)(SeasonData&);
    size_t problems;
};

}  // namespace

TEST_CASE("testSeasonEvents") {
    // A date is in the range of an event on both ends; a range that ends before it starts runs over the new year.
    const OnRow onRows[]{
        {"over the year: the day before", {12, 29}, {1, 3}, dateOf(12, 28), false},
        {"over the year: the first day", {12, 29}, {1, 3}, dateOf(12, 29), true},
        {"over the year: the last day of the year", {12, 29}, {1, 3}, dateOf(12, 31), true},
        {"over the year: the first day of the year", {12, 29}, {1, 3}, Date{2028, 1, 1}, true},
        {"over the year: the last day", {12, 29}, {1, 3}, Date{2028, 1, 3}, true},
        {"over the year: the day after", {12, 29}, {1, 3}, Date{2028, 1, 4}, false},
        {"over the year: a day in the middle of the year", {12, 29}, {1, 3}, dateOf(7, 1), false},
        {"within the year: the day before", {12, 23}, {12, 25}, dateOf(12, 22), false},
        {"within the year: the first day", {12, 23}, {12, 25}, dateOf(12, 23), true},
        {"within the year: the last day", {12, 23}, {12, 25}, dateOf(12, 25), true},
        {"within the year: the day after", {12, 23}, {12, 25}, dateOf(12, 26), false},
        {"one day: the day before", {2, 3}, {2, 3}, dateOf(2, 2), false},
        {"one day: the day", {2, 3}, {2, 3}, dateOf(2, 3), true},
        {"one day: the day after", {2, 3}, {2, 3}, dateOf(2, 4), false},
    };
    for (const OnRow& row : onRows) {
        CAPTURE(row.name);
        const SeasonEvent event = eventOf("ev_range", "Range", row.from, row.to, 0.0);
        CHECK(sm::eventOn(event, row.date) == row.on);
        // The year plays no part: 2029 has the same dates as 2027.
        CHECK(sm::eventOn(event, Date{2029, row.date.month, row.date.day}) == row.on);
    }

    // Three events in the order of their ids: ev_a runs over the new year, ev_b shares its first three days with ev_a,
    // ev_c has no categories.
    SeasonData data;
    SeasonEvent a = eventOf("ev_a", "A", MonthDay{12, 29}, MonthDay{1, 3}, 0.1);
    a.categories["fish"] = 0.2;
    a.categories["meat"] = 0.1;
    SeasonEvent b = eventOf("ev_b", "B", MonthDay{1, 1}, MonthDay{1, 5}, 0.05);
    b.categories["deli"] = 0.3;
    b.categories["fish"] = 0.1;
    const SeasonEvent c = eventOf("ev_c", "C", MonthDay{6, 15}, MonthDay{6, 15}, 0.2);
    data.events = {a, b, c};
    const DayRow dayRows[]{
        {"no event", 7, 1, {}, {}, 0.0, {}},
        {"the day before the first event", 12, 28, {}, {}, 0.0, {}},
        {"one event, over the new year", 12, 29, {"ev_a"}, {"A"}, 0.1, {{"fish", 0.2}, {"meat", 0.1}}},
        {"two events on a day: the first day of the year", 1, 1, {"ev_a", "ev_b"}, {"A", "B"}, 0.15,
         {{"deli", 0.3}, {"fish", 0.3}, {"meat", 0.1}}},
        {"two events on a day: the last day they share", 1, 3, {"ev_a", "ev_b"}, {"A", "B"}, 0.15,
         {{"deli", 0.3}, {"fish", 0.3}, {"meat", 0.1}}},
        {"the second event alone", 1, 4, {"ev_b"}, {"B"}, 0.05, {{"deli", 0.3}, {"fish", 0.1}}},
        {"the second event alone: its last day", 1, 5, {"ev_b"}, {"B"}, 0.05, {{"deli", 0.3}, {"fish", 0.1}}},
        {"the day after both events", 1, 6, {}, {}, 0.0, {}},
        {"an event without categories", 6, 15, {"ev_c"}, {"C"}, 0.2, {}},
    };
    for (const DayRow& row : dayRows) {
        CAPTURE(row.name);
        const Date date = dateOf(row.month, row.day);
        CHECK(idsOf(sm::eventsOn(data, date)) == row.ids);
        const EventDay day = sm::eventDay(data, date);
        CHECK(day.labels == row.labels);
        CHECK(day.visit == doctest::Approx(row.visit).epsilon(1e-12));
        CHECK(sameCategories(day.categories, row.categories));
    }

    // The month season of fish is 0.0, 0.1, 0.2, 0.3, -0.3, -0.2, -0.1, 0.25, 0.5, 1.0, -1.0, 0.05 from January.
    const SeasonData clean = cleanData();
    const MonthRow monthRows[]{
        {"January is the first value", "fish", 1, 0.0},
        {"February", "fish", 2, 0.1},
        {"December is the last value", "fish", 12, 0.05},
        {"month 0", "fish", 0, 0.0},
        {"month 13", "fish", 13, 0.0},
        {"a negative month", "fish", -1, 0.0},
        {"a category without a month season", "meat", 6, 0.0},
        {"an empty id", "", 6, 0.0},
    };
    for (const MonthRow& row : monthRows) {
        CAPTURE(row.name);
        CHECK(sm::monthSeason(clean, row.category, row.month) == row.value);
    }

    // Every problem of the data is one line; each change of the clean data causes exactly its own problems.
    const ProblemRow problemRows[]{
        // Allowed: no problem.
        {"the clean data", [](SeasonData&) {}, 0},
        {"February 29", [](SeasonData& d) { d.events[0].from = MonthDay{2, 29}; d.events[0].to = MonthDay{2, 29}; }, 0},
        {"from January 1 to December 31", [](SeasonData& d) { d.events[0].from = MonthDay{1, 1}; d.events[0].to = MonthDay{12, 31}; }, 0},
        {"the 30th of a short month", [](SeasonData& d) { d.events[0].from = MonthDay{4, 30}; d.events[0].to = MonthDay{6, 30}; }, 0},
        {"over the new year", [](SeasonData& d) { d.events[0].from = MonthDay{12, 29}; d.events[0].to = MonthDay{1, 3}; }, 0},
        {"an event without categories", [](SeasonData& d) { d.events[0].categories.clear(); }, 0},
        {"two events with different ids", [](SeasonData& d) { d.events.push_back(d.events[0]); d.events[1].id = "ev_other"; }, 0},
        {"no events and no month seasons", [](SeasonData& d) { d.events.clear(); d.monthSeason.clear(); }, 0},
        // The month seasons.
        {"a month season of a category that is not listed", [](SeasonData& d) { d.monthSeason["fruit"] = monthsOf(0.1); }, 1},
        {"a month season value over 1.0", [](SeasonData& d) { d.monthSeason["fish"][6] = 1.5; }, 1},
        {"a month season value under -1.0", [](SeasonData& d) { d.monthSeason["fish"][0] = -1.5; }, 1},
        // The dates of an event.
        {"the first month of the range outside 1..12", [](SeasonData& d) { d.events[0].from.month = 13; }, 1},
        {"the last month of the range outside 1..12", [](SeasonData& d) { d.events[0].to.month = 0; }, 1},
        {"the first day of the range under 1", [](SeasonData& d) { d.events[0].from.day = 0; }, 1},
        {"the last day of the range over 31", [](SeasonData& d) { d.events[0].to.day = 32; }, 1},
        {"February 30", [](SeasonData& d) { d.events[0].from = MonthDay{2, 30}; }, 1},
        {"February 31", [](SeasonData& d) { d.events[0].to = MonthDay{2, 31}; }, 1},
        {"April 31", [](SeasonData& d) { d.events[0].from = MonthDay{4, 31}; }, 1},
        {"June 31", [](SeasonData& d) { d.events[0].from = MonthDay{6, 31}; }, 1},
        {"September 31", [](SeasonData& d) { d.events[0].from = MonthDay{9, 31}; }, 1},
        {"November 31", [](SeasonData& d) { d.events[0].from = MonthDay{11, 31}; }, 1},
        // The id and the label.
        {"a duplicate event id", [](SeasonData& d) { d.events.push_back(d.events[0]); }, 1},
        {"an empty event id", [](SeasonData& d) { d.events[0].id = ""; }, 1},
        {"an empty label", [](SeasonData& d) { d.events[0].label = ""; }, 1},
        // The values of an event.
        {"a visit value over 1.0", [](SeasonData& d) { d.events[0].visit = 1.5; }, 1},
        {"a visit value under -1.0", [](SeasonData& d) { d.events[0].visit = -2.0; }, 1},
        {"a category of an event that is not listed", [](SeasonData& d) { d.events[0].categories["fruit"] = 0.3; }, 1},
        {"a category value of an event over 1.0", [](SeasonData& d) { d.events[0].categories["meat"] = 2.0; }, 1},
        {"a category value of an event under -1.0", [](SeasonData& d) { d.events[0].categories["meat"] = -1.2; }, 1},
        // More than one problem.
        {"a month season of a category that is not listed and an empty label",
         [](SeasonData& d) { d.monthSeason["fruit"] = monthsOf(0.1); d.events[0].label = ""; }, 2},
        {"a month and a day of one end that cannot be", [](SeasonData& d) { d.events[0].from = MonthDay{13, 40}; }, 2},
    };
    for (const ProblemRow& row : problemRows) {
        CAPTURE(row.name);
        SeasonData changed = clean;
        row.change(changed);
        const std::vector<std::string> problems = sm::seasonProblems(changed, categories);
        CHECK(problems.size() == row.problems);
        for (const std::string& problem : problems) CHECK(problem.find('\n') == std::string::npos);
    }

    // The problems come in a fixed order: the month seasons in the order of the category ids, then the events in their order.
    SeasonData two = clean;
    two.monthSeason["fruit"] = monthsOf(0.1);
    two.events[0].label = "";
    const std::vector<std::string> problems = sm::seasonProblems(two, categories);
    REQUIRE(problems.size() == 2);
    CHECK(problems[0].find("'fruit'") != std::string::npos);
    CHECK(problems[1].find("label") != std::string::npos);
}

// R (tasks/m3-season, the commander's part): the real data's seasons reach the day's causes on the right dates, over the new
// year as well.
TEST_CASE("testSeasonsInTheWorld") {
    const sm::DataResult loaded = sm::loadGameData(sm::test::assetsDir());
    REQUIRE_MESSAGE(loaded.ok(), (loaded.problems.empty() ? std::string() : loaded.problems.front()));
    const sm::GameData& data = loaded.data;
    REQUIRE(data.seasons.events.size() == 11u);
    const auto dayOf = [&data](int year, int month, int day) {
        for (int d = 0; d < 800; ++d) {
            const sm::Date date = sm::dateOfDay(data.calendar, d);
            if (date.year == year && date.month == month && date.day == day) return d;
        }
        return -1;
    };
    struct Row { const char* name; int year, month, day; double visit; const char* category; double eventValue; double vegetableSeason; };
    const Row rows[]{
        {"a plain day in June", 2027, 6, 10, 0.0, "fish", 0.0, -0.1},
        {"the year's end", 2027, 12, 29, 0.25, "fish", 0.5, 0.1},
        {"the new year over the year", 2028, 1, 2, 0.0, "fish", 0.3, 0.15},
        {"the day after the new year", 2028, 1, 4, 0.0, "fish", 0.0, 0.15},
    };
    for (const Row& row : rows) {
        CAPTURE(std::string(row.name));
        const int day = dayOf(row.year, row.month, row.day);
        REQUIRE(day >= 0);
        sm::WorldState w;
        w.day = day;
        const sm::Causes causes = sm::dayCauses(data, w, sm::Weather{});
        CHECK(causes.at("cal.event_visit") == doctest::Approx(row.visit));
        const auto value = causes.find(std::string("cal.event_cat[") + row.category + "]");
        CHECK((value == causes.end() ? 0.0 : value->second) == doctest::Approx(row.eventValue));
        CHECK(causes.at("cal.month_season[vegetable]") == doctest::Approx(row.vegetableSeason));
    }
}
