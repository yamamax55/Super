// The markdown before closing (tasks/m1-markdown): which lots it reaches, how many it sells and at what price, and the
// command's bounds.
#include "vendor/doctest/doctest.h"

#include <string>

#include "sim/public.h"
#include "test_paths.h"
#include "world/day.h"
#include "world/state.h"
#include "world/true_params.h"

using namespace sm;

namespace {
const GameData& markdownData() {
    static DataResult loaded = loadGameData(test::assetsDir());
    REQUIRE_MESSAGE(loaded.ok(), (loaded.problems.empty() ? std::string() : loaded.problems.front()));
    return loaded.data;
}
int unitsOf(const WorldState& w, const std::string& productId, int expiryDay) {
    int units = 0;
    for (const Lot& lot : w.lots)
        if (lot.productId == productId && lot.expiryDay == expiryDay) units += lot.qty;
    return units;
}
}  // namespace

// R (tasks/m1-markdown boundaries): the lots due tomorrow or earlier are marked down, the later ones not; 0% sells nothing;
// the units never pass what is left and are paid at round(price x (1 - m)); the command takes 0..90 and known categories.
TEST_CASE("testMarkdownBoundaries") {
    const GameData& data = markdownData();
    const TrueParams truth = makeTrueParams(data, 9);
    const ProductDef* cabbage = data.product("u_001");
    REQUIRE(cabbage != nullptr);
    REQUIRE(cabbage->category == "vegetable");
    const int today = 10;
    // Three lots of the same product: due today, due tomorrow (both reached) and due the day after (not reached).
    const auto shelf = [&](int markdown) {
        WorldState w;
        w.day = today;
        w.prices[cabbage->id] = 158;
        w.registers = {1, 1, 1};   // a register open in every band (the hours are the default 9:00-21:00)
        w.lots = {Lot{cabbage->id, 40, 3, today, 100}, Lot{cabbage->id, 40, 4, today + 1, 100}, Lot{cabbage->id, 40, 5, today + 2, 100}};
        if (markdown > 0) w.markdown["vegetable"] = markdown;
        return w;
    };

    // 0%: nothing is marked down and nothing changes.
    WorldState none = shelf(0);
    DayResult noneDay;
    sellMarkdown(data, truth, 9, none, noneDay);
    CHECK(noneDay.sales.empty());
    CHECK(noneDay.revenue == 0);
    CHECK(unitsOf(none, cabbage->id, today) == 40);

    // 90%: units come from the two lots due by tomorrow only, the oldest first, at round(158 x 0.1) = 16 yen; the lot due the
    // day after stays whole.
    WorldState deep = shelf(90);
    DayResult deepDay;
    sellMarkdown(data, truth, 9, deep, deepDay);
    REQUIRE(deepDay.sales.count(cabbage->id) == 1);
    const int sold = deepDay.sales.at(cabbage->id).markdownSold;
    CHECK(sold > 0);
    CHECK(sold <= 80);
    CHECK(deepDay.revenue == static_cast<Yen>(sold) * 16);
    CHECK(deepDay.cost == static_cast<Yen>(sold) * 100);
    CHECK(unitsOf(deep, cabbage->id, today + 2) == 40);
    CHECK(unitsOf(deep, cabbage->id, today) + unitsOf(deep, cabbage->id, today + 1) == 80 - sold);
    if (sold <= 40) CHECK(unitsOf(deep, cabbage->id, today + 1) == 40);   // the lot due today goes first
    // The same seed and state give the same units.
    WorldState again = shelf(90);
    DayResult againDay;
    sellMarkdown(data, truth, 9, again, againDay);
    CHECK(againDay.sales.at(cabbage->id).markdownSold == sold);

    // Nothing left to mark down: nothing sold.
    WorldState late = shelf(90);
    late.lots.erase(late.lots.begin(), late.lots.begin() + 2);
    DayResult lateDay;
    sellMarkdown(data, truth, 9, late, lateDay);
    CHECK(lateDay.sales.empty());

    // G (m1-sweep B8): a day without a register anywhere sells nothing at the markdown; the 90% day above sells with a register.
    WorldState unstaffed = shelf(90);
    unstaffed.registers = {0, 0, 0};
    DayResult unstaffedDay;
    sellMarkdown(data, truth, 9, unstaffed, unstaffedDay);
    CHECK(unstaffedDay.sales.empty());
    CHECK(unitsOf(unstaffed, cabbage->id, today) + unitsOf(unstaffed, cabbage->id, today + 1) == 80);
    CHECK(unitsOf(unstaffed, cabbage->id, today + 2) == 40);

    // The command: 0 and 90 pass, 91 and -1 are BadValue, an unknown category is Unknown; the rate is shown and 0 removes it.
    auto g = newGame(data, 9);
    CHECK(setMarkdown(*g, "vegetable", 91).error == CommandError::BadValue);
    CHECK(setMarkdown(*g, "vegetable", -1).error == CommandError::BadValue);
    CHECK(setMarkdown(*g, "no_such", 30).error == CommandError::Unknown);
    REQUIRE(setMarkdown(*g, "vegetable", kMaxMarkdown).accepted);
    CHECK(visibleStore(*g).markdown.at("vegetable") == kMaxMarkdown);
    REQUIRE(setMarkdown(*g, "vegetable", 0).accepted);
    CHECK(visibleStore(*g).markdown.count("vegetable") == 0);
}
