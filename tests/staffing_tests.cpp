// The registers and the business hours (tasks/m1-staff): the rule of the staff's hours, the commands' bounds, and a band
// without a register.
#include "vendor/doctest/doctest.h"

#include <array>
#include <climits>
#include <string>

#include "sim/public.h"
#include "test_paths.h"
#include "world/state.h"

using namespace sm;

namespace {
const GameData& staffData() {
    static DataResult loaded = loadGameData(test::assetsDir());
    REQUIRE_MESSAGE(loaded.ok(), (loaded.problems.empty() ? std::string() : loaded.problems.front()));
    return loaded.data;
}
}  // namespace

// R (tasks/m1-staff boundaries): minStaffNeeded at its bounds, the commands' checks, and a band with no register sells nothing
// and every visitor of it waited too long.
TEST_CASE("testStaffingRules") {
    // (a) The fewest staff. 9:00-21:00 is 3, 5 and 4 hours; one works at most 8 hours, so the morning and the afternoon
    // (exactly 8) or the morning and the evening (7) fit one person, the afternoon and the evening (9) do not.
    const std::array<double, 3> day{3.0, 5.0, 4.0};
    const struct { std::array<int, 3> registers; std::array<double, 3> hours; int maxHours; int need; } table[] = {
        {{0, 0, 0}, day, 8, 0},
        {{1, 1, 0}, day, 8, 1},          // exactly 8 hours
        {{1, 1, 0}, day, 7, 2},          // one hour over: two people
        {{1, 1, 1}, day, 8, 2},
        {{0, 1, 2}, day, 8, 3},          // the afternoon and the evening never go to one person
        {{2, 3, 2}, day, 8, 5},          // the start of the real data
        {{5, 0, 0}, {0.0, 5.0, 4.0}, 8, 0},       // a band of 0 hours needs nobody
        {{1, 0, 0}, {12.0, 5.0, 4.0}, 8, INT_MAX},   // opening at 0:00: the morning alone is longer than a day's work
    };
    for (const auto& row : table) CHECK(minStaffNeeded(row.registers, row.hours, row.maxHours) == row.need);

    // (b) The commands on a new game: 10 staff; registers 2, 3 and 2 and stocking 1, 2 and 1 at the start (3, 5 and 3 people).
    // The two roles of a band are counted together (tasks/m1-staff-ui).
    const GameData& data = staffData();
    REQUIRE(data.store.staffCount == 10);
    auto g = newGame(data, 5);
    CHECK(setRegisters(*g, 0, -1).error == CommandError::BadValue);
    CHECK(setRegisters(*g, 3, 1).error == CommandError::BadValue);
    CHECK(setRegisters(*g, 1, 11).error == CommandError::TooLarge);  // more than the staff
    CHECK(setRegisters(*g, 1, 6).error == CommandError::TooLarge);   // 3, 8 and 3 people need 11
    CHECK(setRegisters(*g, 1, 5).accepted);                          // 3, 7 and 3 need exactly 10
    CHECK(setStockers(*g, 0, -1).error == CommandError::BadValue);
    CHECK(setStockers(*g, 2, 2).error == CommandError::TooLarge);   // the evening's 4 people would need 11
    CHECK(setStockers(*g, 0, 0).accepted);                              // 2, 7 and 3 people
    CHECK(setBusinessHours(*g, 9 * 60 + 5, 21 * 60).error == CommandError::BadValue);   // not a step of 15 minutes
    CHECK(setBusinessHours(*g, -15, 21 * 60).error == CommandError::BadValue);
    CHECK(setBusinessHours(*g, 12 * 60 + 15, 21 * 60).error == CommandError::BadValue);
    CHECK(setBusinessHours(*g, 9 * 60, 17 * 60 - 15).error == CommandError::BadValue);
    CHECK(setBusinessHours(*g, 9 * 60, 24 * 60 + 15).error == CommandError::BadValue);
    CHECK(setBusinessHours(*g, 0, 21 * 60).error == CommandError::TooLarge);   // 12 morning hours with 2 people
    CHECK(setBusinessHours(*g, 12 * 60, 24 * 60).accepted);                  // the edges: no morning, the evening to midnight
    const VisibleStore shown = visibleStore(*g);
    CHECK(shown.openMinute == 12 * 60);
    CHECK(shown.closeMinute == 24 * 60);
    CHECK(shown.registers[1] == 5);
    CHECK(shown.stockers[0] == 0);

    // (c) No stocking staff at all: the shelves fall behind in every category that sold, seen the next morning.
    auto s = newGame(data, 5);
    for (int band = 0; band < 3; ++band) REQUIRE(setStockers(*s, band, 0).accepted);
    advance(*s, AdvanceMode::OneDay);
    const VisibleStore behind = visibleStore(*s);
    CHECK_FALSE(behind.shelfGaps.empty());
    for (const auto& item : behind.shelfGaps) CHECK(item.second == 1.0);

    // (d) No register in the afternoon: nobody buys in it (0 customers, nothing sold) and its wait is the longest counted;
    // the other bands sell. All three bands without a register: nothing is sold all day and every visitor waited too long.
    auto h = newGame(data, 5);
    REQUIRE(setRegisters(*h, 1, 0).accepted);
    advance(*h, AdvanceMode::OneDay);
    const ObsLog& log = observations(*h);
    REQUIRE(log.days.size() == 1u);
    CHECK(log.days[0].customers[1] == 0);
    CHECK(log.days[0].customers[0] > 0);
    CHECK(log.days[0].waitMinutes[1] == data.store.maxWaitMin);
    CHECK(log.days[0].waitedTooLong > 0);
    for (const ProductDay& p : log.products) CHECK(p.sold[1] == 0);
    for (int band = 0; band < 3; ++band) REQUIRE(setRegisters(*h, band, 0).accepted);
    advance(*h, AdvanceMode::OneDay);
    REQUIRE(log.days.size() == 2u);
    CHECK(log.days[1].revenue == 0);
    CHECK(log.causes[1].causes.at("wait.over_rate") == 1.0);
}
