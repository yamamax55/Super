#include "vendor/doctest/doctest.h"
#include <cstdint>
#include <iterator>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "core/competitor_def.h"
#include "core/game_data.h"
#include "world/rivals.h"

namespace {

using sm::CategoryDef;
using sm::CompetitorDef;
using sm::RivalInputs;
using sm::RivalState;

// The weeks each roll is watched over, a Monday apart.
constexpr int weekCount = 100;

// Five of the game's categories, in id order.
std::vector<CategoryDef> gameCategories() {
    std::vector<CategoryDef> categories;
    for (const char* id : {"beverage", "fish", "household", "meat", "snack"}) {
        CategoryDef category;
        category.id = id;
        categories.push_back(category);
    }
    return categories;
}

// A competitor of the given policy (its id too) selling the given categories in any order (none: all). Its index starts at
// priceIndex x 1000 per mille, goes down to minIndex, and it opens on openDay.
CompetitorDef aStore(std::string policy, std::vector<std::string> categories, double priceIndex = 1.0, int minIndex = 950,
                     int openDay = 0) {
    CompetitorDef competitor;
    competitor.id = policy;
    competitor.policy = std::move(policy);
    competitor.categories = std::move(categories);
    competitor.priceIndex = priceIndex;
    competitor.minIndex = minIndex;
    competitor.openDay = openDay;
    return competitor;
}

// Its state on a Monday morning.
RivalState stateOf(int indexPermille, const char* saleCategory) {
    RivalState state;
    state.indexPermille = indexPermille;
    state.saleCategory = saleCategory;
    return state;
}

// What the competitors see of our store: our price image and the categories on our flyer (id order).
RivalInputs seen(double ourPriceImage, std::vector<std::string> ourFlyerCategories) {
    return RivalInputs{ourPriceImage, std::move(ourFlyerCategories)};
}

bool sameState(const RivalState& a, const RivalState& b) {
    return a.indexPermille == b.indexPermille && a.saleCategory == b.saleCategory;
}

// No sale, or a sale in one of the categories.
bool noSaleOrOneOf(const std::set<std::string>& categories, const std::string& saleCategory) {
    return saleCategory.empty() || categories.count(saleCategory) == 1;
}

}  // namespace

TEST_CASE("testRivalDecisions") {
    const std::vector<CategoryDef> categories = gameCategories();
    const std::set<std::string> gameCategoryIds{"beverage", "fish", "household", "meat", "snack"};
    const std::set<std::string> noSale{""};
    const std::uint64_t seed = 20261129;

    // follow: down 10 per mille while our price image is 0.01 or more under its index, up 5 while ours is 0.05 or more
    // over it, between the lowest index and the one it starts at. It never has a sale.
    // The comparison is in whole per mille, so an exact 0.01 or 0.05 counts at every index (the commander's fix: with doubles
    // 0.9 + 0.05 came out above 0.95 and the store at 900 did not move up at exactly 0.95).
    struct FollowRow {
        std::string name;
        double priceIndex;   // x 1000: the index it starts at
        int minIndex, now;   // per mille
        double ourPriceImage;
        int expected;        // per mille
    };
    const FollowRow followRows[]{
        {"exactly 0.01 cheaper: down 10", 1.0, 950, 1000, 0.99, 990},
        {"0.009 cheaper: no move", 1.0, 950, 1000, 0.991, 1000},
        {"far cheaper: down 10", 1.0, 950, 1000, 0.5, 990},
        {"the same price: no move", 1.0, 950, 1000, 1.0, 1000},
        {"0.049 dearer: no move", 1.0, 950, 1000, 1.049, 1000},
        {"exactly 0.05 dearer: up 5", 1.0, 950, 950, 1.0, 955},
        {"far dearer: up 5", 1.0, 950, 960, 1.5, 965},
        {"dear one step under the start: up to the start, never above", 1.0, 950, 995, 1.5, 1000},
        {"dear at the start: no move", 1.0, 950, 1000, 1.5, 1000},
        {"cheap one step over the lowest: down to it", 1.0, 950, 955, 0.5, 950},
        {"cheap at the lowest: no move", 1.0, 950, 950, 0.5, 950},
        {"from 0.9: exactly 0.01 cheaper, down 10", 0.9, 820, 900, 0.89, 890},
        {"from 0.9: exactly 0.05 dearer, up 5 (the double edge)", 0.92, 820, 900, 0.95, 905},
        {"from 0.89: 0.07 dearer, up 5", 0.9, 820, 890, 0.96, 895},
        {"from 0.89: 0.049 dearer, no move", 0.9, 820, 890, 0.939, 890},
        {"from 0.895 dear: up to the start at 0.9, never above", 0.9, 820, 895, 1.5, 900},
    };
    for (const FollowRow& row : followRows) {
        CAPTURE(row.name);
        const CompetitorDef follow = aStore("follow", {}, row.priceIndex, row.minIndex);
        const RivalState next =
            decideRival(follow, stateOf(row.now, "meat"), seen(row.ourPriceImage, {}), categories, seed, 0);
        CHECK(next.indexPermille == row.expected);
        CHECK(next.saleCategory.empty());
    }

    // discount: by the roll of the week its index moves 10 per mille down or up and stops at the lowest index and at the
    // one it starts at. Once in two weeks, by another roll, it has a sale in a category it sells.
    const CompetitorDef discount = aStore("discount", {}, 0.85, 800);
    struct DiscountRow {
        std::string name;
        int now;   // per mille
        std::set<int> overTheRolls;
    };
    const DiscountRow discountRows[]{
        {"from the lowest index: a down roll stays there, an up roll goes up 10", 800, {800, 810}},
        {"from the start: an up roll stays there, a down roll goes down 10", 850, {850, 840}},
        {"from between: 10 down or 10 up", 830, {820, 840}},
    };
    for (const DiscountRow& row : discountRows) {
        CAPTURE(row.name);
        std::set<int> indexes;
        std::set<std::string> sales;
        for (int week = 0; week < weekCount; ++week) {
            const RivalState next =
                decideRival(discount, stateOf(row.now, ""), seen(1.0, {}), categories, seed, 7 * week);
            indexes.insert(next.indexPermille);
            CHECK(noSaleOrOneOf(gameCategoryIds, next.saleCategory));
            sales.insert(next.saleCategory);
        }
        CHECK(indexes == row.overTheRolls);
        CHECK(sales.count("") == 1);   // weeks without a sale ...
        CHECK(sales.size() > 1);       // ... and weeks with one
    }

    // react: it answers our flyer with the smallest id among the flyer's categories it sells, whatever the roll says.
    // Without such a category on our flyer, its sale is by the roll of one in two, from the categories it sells. Its index
    // never moves.
    const CompetitorDef react = aStore("react", {"snack", "beverage", "household"});
    const std::set<std::string> reactSold{"beverage", "household", "snack"};
    struct ReactRow {
        std::string name;
        std::vector<std::string> ourFlyer;   // the categories on our flyer, id order
        bool answers;                        // it answers the flyer the same way every week
        const char* sale;                    // ... with this category
    };
    const ReactRow reactRows[]{
        {"a flyer with one of its categories", {"fish", "snack"}, true, "snack"},
        {"two of its categories: the smaller id", {"beverage", "snack"}, true, "beverage"},
        {"two of its categories around one it does not sell: the smaller id", {"beverage", "fish", "household"}, true,
         "beverage"},
        {"a flyer without a category it sells: the roll", {"fish", "meat"}, false, ""},
        {"no flyer: the roll", {}, false, ""},
    };
    for (const ReactRow& row : reactRows) {
        CAPTURE(row.name);
        std::set<std::string> sales;
        for (int week = 0; week < weekCount; ++week) {
            const RivalState next =
                decideRival(react, stateOf(1000, "meat"), seen(1.0, row.ourFlyer), categories, seed, 7 * week);
            CHECK(next.indexPermille == 1000);
            CHECK(noSaleOrOneOf(reactSold, next.saleCategory));
            sales.insert(next.saleCategory);
        }
        if (row.answers)
            CHECK(sales == std::set<std::string>{row.sale});
        else
            CHECK(sales.size() > 1);   // weeks with a sale and weeks without one
    }
    // A store that sells everything answers with the smallest id on the flyer.
    const RivalState allSold = decideRival(aStore("react", {}), stateOf(1000, ""), seen(1.0, {"meat", "fish", "snack"}),
                                           categories, seed, 7);
    CHECK(allSold.saleCategory == "fish");

    // weekly_sale: a sale every week, drawn from the categories it sells. Its index never moves.
    const CompetitorDef weekly = aStore("weekly_sale", {"snack", "beverage"});
    const std::set<std::string> weeklySold{"beverage", "snack"};
    std::set<std::string> weeklySales;
    for (int week = 0; week < weekCount; ++week) {
        const RivalState next = decideRival(weekly, stateOf(1000, ""), seen(1.0, {}), categories, seed, 7 * week);
        CHECK(next.indexPermille == 1000);
        CHECK(weeklySold.count(next.saleCategory) == 1);
        weeklySales.insert(next.saleCategory);
    }
    CHECK(weeklySales == weeklySold);   // both of its categories come up
    // A store that sells none of the given categories cannot have a sale.
    const RivalState nothingSold = decideRival(aStore("weekly_sale", {"rice"}), stateOf(1000, ""), seen(1.0, {}), categories,
                                               seed, 7);
    CHECK(nothingSold.saleCategory.empty());

    // premium: a sale in a week out of ten by the roll, in a category it sells; steady: never a sale. Neither moves its
    // index.
    const CompetitorDef premium = aStore("premium", {"meat", "fish"}, 1.2, 1150);
    const CompetitorDef steady = aStore("steady", {});
    const std::set<std::string> premiumSold{"fish", "meat"};
    int premiumSaleWeeks = 0;
    std::set<std::string> steadySales;
    for (int week = 0; week < weekCount; ++week) {
        const RivalInputs inputs = seen(0.5, {"meat"});   // we look cheap and have a flyer
        const RivalState up = decideRival(premium, stateOf(1200, ""), inputs, categories, seed, 7 * week);
        CHECK(up.indexPermille == 1200);
        CHECK(noSaleOrOneOf(premiumSold, up.saleCategory));
        premiumSaleWeeks += up.saleCategory.empty() ? 0 : 1;
        const RivalState still = decideRival(steady, stateOf(1000, "meat"), inputs, categories, seed, 7 * week);
        CHECK(still.indexPermille == 1000);
        steadySales.insert(still.saleCategory);
    }
    CHECK(steadySales == noSale);
    CHECK(premiumSaleWeeks > 0);
    CHECK(premiumSaleWeeks < weekCount / 2);   // not the one in two of discount and react

    // Opening: until the day it opens a store does not decide, so its state stays as it was, an earlier week's sale
    // included; from that morning on it decides.
    const CompetitorDef late = aStore("discount", {}, 1.0, 950, 150);
    const CompetitorDef lateWeekly = aStore("weekly_sale", {}, 1.0, 950, 150);
    CHECK_FALSE(rivalOpen(late, 0));
    CHECK_FALSE(rivalOpen(late, 149));
    CHECK(rivalOpen(late, 150));
    CHECK(rivalOpen(discount, 0));   // openDay 0: open from the start
    const RivalState dayBefore = decideRival(late, stateOf(970, "meat"), seen(0.5, {}), categories, seed, 149);
    CHECK(dayBefore.indexPermille == 970);
    CHECK(dayBefore.saleCategory == "meat");
    const RivalState opening = decideRival(late, stateOf(970, ""), seen(0.5, {}), categories, seed, 150);
    const std::set<int> downOrUp{960, 980};
    CHECK(downOrUp.count(opening.indexPermille) == 1);
    CHECK(decideRival(lateWeekly, stateOf(1000, ""), seen(1.0, {}), categories, seed, 149).saleCategory.empty());
    CHECK_FALSE(decideRival(lateWeekly, stateOf(1000, ""), seen(1.0, {}), categories, seed, 150).saleCategory.empty());

    // The same arguments give the same state, week after week, whatever the order the stores are decided in.
    const CompetitorDef rivals[]{aStore("follow", {}), aStore("weekly_sale", {"snack", "beverage"}),
                                 discount, premium, react, steady};
    const int orderForward[]{0, 1, 2, 3, 4, 5};
    const int orderBackward[]{5, 4, 3, 2, 1, 0};
    const std::vector<std::string> noFlyer, meatAndSnackFlyer{"meat", "snack"};
    // The states after each Monday, in the order of the stores: our price image cheap one week and dear the next, and our
    // flyer with meat and snack from the tenth week on.
    const auto run = [&](const int (&order)[6]) {
        std::vector<RivalState> all;
        std::vector<RivalState> states(std::size(rivals));
        for (int week = 0; week < weekCount; ++week) {
            const RivalInputs inputs = seen(week % 2 == 0 ? 0.9 : 1.1, week < 10 ? noFlyer : meatAndSnackFlyer);
            for (const int k : order) states[k] = decideRival(rivals[k], states[k], inputs, categories, seed, 7 * week);
            all.insert(all.end(), states.begin(), states.end());
        }
        return all;
    };
    const std::vector<RivalState> first = run(orderForward), again = run(orderForward), reversed = run(orderBackward);
    REQUIRE(first.size() == static_cast<std::size_t>(weekCount) * std::size(rivals));
    for (std::size_t i = 0; i < first.size(); ++i) {
        CHECK(sameState(first[i], again[i]));
        CHECK(sameState(first[i], reversed[i]));
    }
}
