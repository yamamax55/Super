// The weekly flyer (tasks/m1-flyer): the command's bounds, the week it runs, its sale price, its causes and its cost.
#include "vendor/doctest/doctest.h"

#include <filesystem>
#include <string>
#include <vector>

#include "belief/why.h"
#include "sim/public.h"
#include "test_paths.h"

using namespace sm;

namespace {
const GameData& flyerData() {
    static DataResult loaded = loadGameData(test::assetsDir());
    REQUIRE_MESSAGE(loaded.ok(), (loaded.problems.empty() ? std::string() : loaded.problems.front()));
    return loaded.data;
}
double causeOn(const ObsLog& log, int day, const std::string& name) {
    const DayCauses* causes = log.causesOf(day);
    if (!causes) return -1.0;
    const auto it = causes->causes.find(name);
    return it == causes->causes.end() ? 0.0 : it->second;
}
}  // namespace

// R (tasks/m1-flyer boundaries).
TEST_CASE("testFlyerBoundaries") {
    const GameData& data = flyerData();
    const ProductDef* cabbage = data.product("u_001");   // 158 yen
    REQUIRE(cabbage != nullptr);
    REQUIRE(cabbage->basePrice == 158);
    const std::string district = data.districts.front().id;
    auto g = newGame(data, 5);   // day 0 is a Thursday: the next flyer starts on day 4, a Monday
    REQUIRE(nextFlyerStart(*g) == 4);

    // (a) The command. 0.3 x 158 = 47.4 and 3 x 158 = 474: 48 and 474 pass, 47 and 475 do not.
    const auto plan = [&](Yen price) { return FlyerPlan{{FlyerItem{cabbage->id, price}}, {district}}; };
    CHECK(setFlyer(*g, plan(47)).error == CommandError::BadValue);
    CHECK(setFlyer(*g, plan(475)).error == CommandError::BadValue);
    CHECK(setFlyer(*g, plan(0)).error == CommandError::BadValue);
    CHECK(setFlyer(*g, plan(474)).accepted);
    CHECK(setFlyer(*g, plan(48)).accepted);
    CHECK(setFlyer(*g, FlyerPlan{{FlyerItem{"u_999", 100}}, {district}}).error == CommandError::Unknown);
    CHECK(setFlyer(*g, FlyerPlan{{FlyerItem{cabbage->id, 100}}, {"no_such"}}).error == CommandError::Unknown);
    CHECK(setFlyer(*g, FlyerPlan{{FlyerItem{cabbage->id, 100}}, {}}).error == CommandError::BadValue);
    CHECK(setFlyer(*g, FlyerPlan{{}, {district}}).error == CommandError::BadValue);
    CHECK(setFlyer(*g, FlyerPlan{{FlyerItem{cabbage->id, 100}, FlyerItem{cabbage->id, 90}}, {district}}).error == CommandError::BadValue);
    CHECK(setFlyer(*g, FlyerPlan{{FlyerItem{cabbage->id, 100}}, {district, district}}).error == CommandError::BadValue);
    FlyerPlan many;
    many.districts = {district};
    for (const ProductDef& p : data.products) {
        if (static_cast<int>(many.items.size()) == data.store.flyerMaxItems) break;
        if (!p.startShelved) continue;   // a product off the shelf goes on no flyer (tasks/m1-assort)
        many.items.push_back(FlyerItem{p.id, p.basePrice});
    }
    CHECK(setFlyer(*g, many).accepted);   // exactly the most items
    many.items.push_back(FlyerItem{data.products[static_cast<std::size_t>(data.store.flyerMaxItems)].id, 100});
    CHECK(setFlyer(*g, many).error == CommandError::TooLarge);
    CHECK(setFlyer(*g, FlyerPlan{}).accepted);   // none
    CHECK(visibleStore(*g).flyerNext.startDay == -1);

    // The cost against the cash: exactly the cash passes, one yen more is NoMoney.
    const Yen cost = flyerCost(data, {district});
    REQUIRE(cost > 0);
    GameData poor = data;
    poor.store.startCash = cost;
    auto p = newGame(poor, 5);
    CHECK(setFlyer(*p, plan(100)).accepted);
    poor.store.startCash = cost - 1;
    auto q = newGame(poor, 5);
    CHECK(setFlyer(*q, plan(100)).error == CommandError::NoMoney);

    // S (flyer review P2, 2 x 4 = 8): saved on a Monday morning after the flyer took over and before its closing paid it, a
    // game resumes to the same state and pays the flyer once, as the game that went on.
    {
        auto s = newGame(data, 5);
        REQUIRE(setFlyer(*s, plan(100)).accepted);
        for (int i = 0; i < 4; ++i) advance(*s, AdvanceMode::OneDay);
        REQUIRE(visibleStore(*s).flyerNow.startDay == visibleStore(*s).day);
        std::string error;
        const std::string file = (std::filesystem::path(test::repoDir()) / "work" / "tests-tmp" / "flyer-monday.json").string();
        std::filesystem::create_directories(std::filesystem::path(file).parent_path());
        REQUIRE(saveGame(*s, file, error));
        auto r = loadGame(data, file, error);
        REQUIRE_MESSAGE(r, error);
        CHECK(stateHash(*r) == stateHash(*s));
        for (int i = 0; i < 8; ++i) { advance(*s, AdvanceMode::OneDay); advance(*r, AdvanceMode::OneDay); }
        CHECK(stateHash(*r) == stateHash(*s));
    }

    // (b) The week: planned on day 0 for days 4..10. Before day 4 no flyer cause; on days 4 and 10 the item and the district are
    // flyer causes and the tag is the sale price; day 11 is back to the tag. The cost is paid on day 4 only.
    REQUIRE(setFlyer(*g, plan(100)).accepted);
    for (int i = 0; i < 12; ++i) {
        if (i == 5) REQUIRE(setFlyer(*g, plan(120)).accepted);   // next week's, planned during this one
        advance(*g, AdvanceMode::OneDay);
    }
    const ObsLog& log = observations(*g);
    const std::string item = "flyer.item[" + cabbage->id + "]", reach = "flyer.reach[" + district + "]";
    const std::string ratio = "price.ratio[" + cabbage->id + "]";
    CHECK(causeOn(log, 3, item) == 0.0);
    for (int day : {4, 10}) {
        CHECK(causeOn(log, day, item) == 1.0);
        CHECK(causeOn(log, day, reach) == 1.0);
        CHECK(causeOn(log, day, ratio) == doctest::Approx(100.0 / 158.0));
    }
    CHECK(causeOn(log, 11, ratio) == doctest::Approx(120.0 / 158.0));   // next week's flyer from day 11
    CHECK(log.summary(4)->costs == log.summary(5)->costs + cost);
    // 「なぜ？」 names the flyer's visits on its first day (the flyer review's P1 claimed otherwise; checked with the real data).
    const WhyResult why = explainCustomers(data, beliefs(*g), log, 4);
    REQUIRE(why.available);
    bool named = false;
    for (const WhyPart& part : why.parts) named = named || (part.effectId == "eff_flyer_visit" && part.logContribution > 0.0);
    CHECK(named);
    CHECK(visibleStore(*g).flyerNow.startDay == 11);
    CHECK(visibleStore(*g).flyerNext.startDay == -1);
}
