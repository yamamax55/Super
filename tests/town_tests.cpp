// The town's changes over the year (tasks/m3-town): from their day on, the households move, and the visitors with them.
#include "vendor/doctest/doctest.h"

#include <string>

#include "model/demand.h"
#include "test_paths.h"
#include "world/day.h"

using namespace sm;

// R (tasks/m3-town): a change is not there the day before its day and is from its day on; the visits of the pair follow the
// households (the share of the store is the same, so the ratio is the households' ratio); two changes of one day add up.
TEST_CASE("testTownChanges") {
    const DataResult loaded = loadGameData(test::assetsDir());
    REQUIRE_MESSAGE(loaded.ok(), (loaded.problems.empty() ? std::string() : loaded.problems.front()));
    const GameData& data = loaded.data;
    REQUIRE(data.townChanges.size() == 4u);
    const auto causesOn = [&data](int day) {
        WorldState w;
        w.day = day;
        return dayCauses(data, w, Weather{});
    };
    const std::string mansion = "town.homes[young_single@station]";
    struct Row { const char* name; int day; double homes; };
    const Row rows[]{{"the day before", 89, 0.0}, {"its day", 90, 300.0}, {"later", 300, 300.0}};
    for (const Row& row : rows) {
        CAPTURE(std::string(row.name));
        const Causes causes = causesOn(row.day);
        const auto it = causes.find(mansion);
        CHECK((it == causes.end() ? 0.0 : it->second) == row.homes);
    }
    const Coefs coefs;
    const Causes before = causesOn(89), after = causesOn(90);
    const double base = expectedVisits(data, coefs, before, "young_single", "station", 1);
    REQUIRE(base > 0.0);
    CHECK(expectedVisits(data, coefs, after, "young_single", "station", 1) == doctest::Approx(base * 1200.0 / 900.0));
    CHECK(expectedVisits(data, coefs, after, "student", "station", 1) == doctest::Approx(expectedVisits(data, coefs, before, "student", "station", 1)));
    // The two changes of day 240 in the danchi: one segment up, the other down.
    const Causes aging = causesOn(240);
    CHECK(aging.at("town.homes[senior_single@danchi]") == 150.0);
    CHECK(aging.at("town.homes[senior_couple@danchi]") == -100.0);

    // E: a change that takes a pair below 0 households, an unknown district, a negative day.
    GameData broken = data;
    broken.townChanges.front().households = -100000.0;
    broken.townChanges.back().district = "nowhere";
    broken.townChanges[1].day = -1;
    const std::vector<std::string> problems = validateGameData(broken);
    bool below = false, unknown = false, negative = false;
    for (const std::string& p : problems) {
        below = below || p.find("fall below 0") != std::string::npos;
        unknown = unknown || p.find("unknown district or segment") != std::string::npos;
        negative = negative || p.find("day must be 0 or more") != std::string::npos;
    }
    CHECK(below);
    CHECK(unknown);
    CHECK(negative);
}
