#include "vendor/doctest/doctest.h"
#include <cmath>
#include "model/stocking.h"

namespace {

constexpr double kTol = 1e-12;   // absolute tolerance of the hand-computed values

bool closeTo(double actual, double expected) {
    return std::fabs(actual - expected) <= kTol;
}

}  // namespace

TEST_CASE("testShelfGapBoundaries") {
    // The shelf gap against hand-computed values. The bands last 3, 5 and 4 hours unless the row says otherwise; a stocker
    // covers 3600 seconds an hour.
    struct Category {
        std::array<int, 3> sold = {0, 0, 0};   // the sales per band
        double sec = 10.0;                     // its secPerUnit
        bool hasSec = true;                    // in secPerUnit
    };
    struct GapRow {
        Category a;
        Category b;                                  // in soldByCategory only when hasB
        bool hasB = false;
        std::array<int, 3> stockers = {0, 0, 0};     // the stockers per band
        std::array<double, 3> hours = {3.0, 5.0, 4.0};   // the hours per band
        double expectedA = 0.0;                      // the gap of a
        double expectedB = 0.0;                      // the gap of b
    };
    const GapRow rows[] = {
        // Nothing sold: every category is 0, with no stocker at all.
        {{}, {{}, 20.0}, true, {0, 0, 0}, {3.0, 5.0, 4.0}, 0.0, 0.0},
        // Sold only where no stocker is: the morning's need is 10800 and its cap 0, so the whole category is 1.
        {{{1080, 0, 0}}, {}, false, {0, 1, 1}, {3.0, 5.0, 4.0}, 1.0, 0.0},
        // Exactly covered: 1800 sold in the afternoon take 18000 seconds, one stocker gives 5 x 3600 = 18000.
        {{{0, 1800, 0}}, {}, false, {0, 1, 0}, {3.0, 5.0, 4.0}, 0.0, 0.0},
        // Half covered: 3600 take 36000 seconds, the cap stays 18000: r = 1 - 18000 / 36000 = 0.5.
        {{{0, 3600, 0}}, {}, false, {0, 1, 0}, {3.0, 5.0, 4.0}, 0.5, 0.0},
        // How the staff is split over the bands: a needs 10800 seconds in the morning (no stocker, r = 1), b 900 x 20 = 18000
        // in the afternoon (one stocker covers 18000, r = 0).
        {{{1080, 0, 0}}, {{0, 900, 0}, 20.0}, true, {0, 1, 0}, {3.0, 5.0, 4.0}, 1.0, 0.0},
        // One category over two bands: (10800 x 1 + 10800 x 0) / 21600 = 0.5.
        {{{1080, 1080, 0}}, {}, false, {0, 1, 0}, {3.0, 5.0, 4.0}, 0.5, 0.0},
        // A category without secPerUnit needs nothing: b is 0 though nothing is stocked in the afternoon, and its sales do not
        // count in the morning's need, which one stocker exactly covers for a.
        {{{1080, 0, 0}}, {{1080, 900, 0}, 10.0, false}, true, {1, 0, 0}, {3.0, 5.0, 4.0}, 0.0, 0.0},
        // A band with no hours (not in the data, but by the formula): its cap is 0, so r = 1.
        {{{0, 0, 60}}, {}, false, {1, 1, 2}, {3.0, 5.0, 0.0}, 1.0, 0.0},
        // A negative count of stockers is 0: nothing is covered.
        {{{0, 1800, 0}}, {}, false, {0, -1, 0}, {3.0, 5.0, 4.0}, 1.0, 0.0},
        // A negative length of a band is 0: nothing is covered.
        {{{0, 1800, 0}}, {}, false, {0, 1, 0}, {3.0, -5.0, 4.0}, 1.0, 0.0},
        // Both negative: 0 x 0, not a negative times a negative.
        {{{0, 1800, 0}}, {}, false, {0, -1, 0}, {3.0, -5.0, 4.0}, 1.0, 0.0},
    };

    int index = 0;
    for (const GapRow& row : rows) {
        INFO("row " << index);
        std::map<std::string, std::array<int, 3>> soldByCategory;
        std::map<std::string, double> secPerUnit;
        const auto add = [&soldByCategory, &secPerUnit](const char* id, const Category& category) {
            soldByCategory.emplace(id, category.sold);
            if (category.hasSec) {
                secPerUnit.emplace(id, category.sec);
            }
        };
        add("a", row.a);
        if (row.hasB) {
            add("b", row.b);
        }

        const std::map<std::string, double> gaps = sm::shelfGaps(soldByCategory, secPerUnit, row.stockers, row.hours);

        // one entry per category of soldByCategory, and no other
        CHECK(gaps.size() == soldByCategory.size());
        REQUIRE(gaps.count("a") == 1);
        CHECK(closeTo(gaps.at("a"), row.expectedA));
        if (row.hasB) {
            REQUIRE(gaps.count("b") == 1);
            CHECK(closeTo(gaps.at("b"), row.expectedB));
        } else {
            CHECK(gaps.count("b") == 0);
        }
        ++index;
    }
}
