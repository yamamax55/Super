#include "vendor/doctest/doctest.h"
#include "test_paths.h"
#include "core/game_data.h"

#include <algorithm>
#include <string>
#include <vector>

namespace {

bool lists(const std::vector<std::string>& problems, const std::string& problem) {
    return std::find(problems.begin(), problems.end(), problem) != problems.end();
}

}  // namespace

// E: the game data read from assets/ is complete and consistent, and the check names every problem (docs/detail-save-data.md
// section 2.2).
TEST_CASE("testDataValidationCollectsAll") {
    SUBCASE("the real assets load without problems") {
        const sm::DataResult result = sm::loadGameData(sm::test::assetsDir());

        std::string listed;
        for (const std::string& problem : result.problems) listed += problem + "\n";
        INFO(listed);
        CHECK(result.problems.empty());
        CHECK(result.data.products.size() == 120);
        CHECK(result.data.categories.size() == 15);
        CHECK(result.data.segments.size() == 6);
        CHECK(result.data.districts.size() == 4);
        CHECK(result.data.competitors.size() == 6);   // tasks/m1-compprice; c06 from tasks/m3-rivals

        // The competitors' problems are collected with the others (tasks/m1-compprice).
        sm::GameData rivals = result.data;
        rivals.competitors.front().name.clear();   // (priceIndex 0 would also break its minIndex: m3-rivals)
        const std::vector<std::string> rivalProblems = sm::validateGameData(rivals);
        REQUIRE(rivalProblems.size() == 1u);
        CHECK(lists(rivalProblems, "competitor \"" + rivals.competitors.front().id + "\": the name is empty"));

        // The competitors in the choice of store (tasks/m3-compete): a distance for every district, a distCoef of 0 or more,
        // and room left for staying home.
        sm::GameData far = result.data;
        far.competitors.back().districtKm.erase(far.districts.front().id);   // c05 is light: 0 km leaves room at home
        std::vector<std::string> farProblems = sm::validateGameData(far);
        REQUIRE(farProblems.size() == 1u);
        CHECK(lists(farProblems, "competitor \"" + far.competitors.back().id + "\": no distance from district \""
                                 + far.districts.front().id + "\""));
        far = result.data;
        far.segments.front().distCoef = -1.0;   // the competitors weigh more as well: at least the distCoef line
        CHECK(lists(sm::validateGameData(far), "segment \"" + far.segments.front().id + "\": distCoef must be 0 or more"));
        // The weekly moves (tasks/m3-rivals): a known policy, a floor within the first index, a day 0 or later.
        far = result.data;
        far.competitors.back().policy = "dance";
        far.competitors.back().minIndex = 2000;
        far.competitors.back().openDay = -1;
        farProblems = sm::validateGameData(far);
        const std::string last = "competitor \"" + far.competitors.back().id + "\": ";
        CHECK(farProblems.size() == 3u);
        CHECK(lists(farProblems, last + "unknown policy \"dance\""));
        CHECK(lists(farProblems, last + "minIndex must be within 1..its first index (1000)"));
        CHECK(lists(farProblems, last + "openDay must be 0 or more"));
        // The suppliers (tasks/m3-supply): a second supplier other than the main one, a costFactor above 0, known suppliers in
        // the events.
        far = result.data;
        far.products.front().altSupplier = far.products.front().supplier;
        far.suppliers.front().costFactor = 0.0;
        far.supply.front().supplierId = "s99";
        farProblems = sm::validateGameData(far);
        CHECK(farProblems.size() == 3u);
        CHECK(lists(farProblems, "product \"" + far.products.front().id + "\": altSupplier must be another known supplier \""
                                 + far.products.front().supplier + "\""));
        CHECK(lists(farProblems, "supplier \"" + far.suppliers.front().id + "\": costFactor must be above 0 (0.000000)"));
        CHECK(lists(farProblems, "supply.json: supply event \"" + far.supply.front().id + "\": unknown supplier \"s99\""));
        // The seasons (tasks/m3-season): their problems are collected with the others.
        far = result.data;
        REQUIRE_FALSE(far.seasons.events.empty());
        far.seasons.events.front().from.month = 13;
        farProblems = sm::validateGameData(far);
        REQUIRE(farProblems.size() == 1u);
        CHECK(farProblems.front().rfind("seasons.json: event '" + far.seasons.events.front().id + "'", 0) == 0);
        far = result.data;
        far.store.outsideAttraction = -3.0;     // less than the competitors alone weigh: nothing left for staying home
        farProblems = sm::validateGameData(far);
        CHECK(lists(farProblems, "segment \"" + far.segments.front().id + "\" in district \"" + far.districts.front().id
                                 + "\": the competitors leave nothing to staying home (outsideAttraction)"));

        // The store's start must pass the checks of a save of it (m1-staff reviews P2): a time off the 15-minute steps and
        // registers the staff cannot work (all of them in every band) are two problems.
        sm::GameData shifted = result.data;
        shifted.store.openMinute = 9 * 60 + 5;
        shifted.store.startRegisters[0] = shifted.store.startRegisters[1] = shifted.store.startRegisters[2] = shifted.store.staffCount;
        shifted.store.startStockers[0] = shifted.store.startStockers[1] = shifted.store.startStockers[2] = 0;
        const std::vector<std::string> storeProblems = sm::validateGameData(shifted);
        CHECK(storeProblems.size() == 2u);
        CHECK(lists(storeProblems, "store: the business hours must be in steps of 15 minutes"));
        CHECK(lists(storeProblems, "store: the staff cannot work startRegisters and startStockers in the business hours"));

        // A category's negative stocking time and a band with more people than the staff are problems of their own (the
        // search over the counts is not made for such a band): tasks/m1-staff-ui reviews R3, m1-sweep B7.
        sm::GameData negative = result.data;
        REQUIRE_FALSE(negative.categories.empty());
        negative.categories.front().secPerUnit = -1.0;
        std::vector<std::string> problems = sm::validateGameData(negative);
        REQUIRE(problems.size() == 1u);
        CHECK(lists(problems, "category \"" + negative.categories.front().id + "\": secPerUnit must be 0 or more (-1.000000)"));
        sm::GameData crowded = shifted;
        crowded.store.startStockers[0] = 1;
        problems = sm::validateGameData(crowded);
        CHECK(problems.size() == 2u);
        CHECK(lists(problems, "store: startRegisters + startStockers must be within 0..staffCount (" + std::to_string(crowded.store.staffCount + 1) + ")"));

        // A category's shelf holds at least one product, and no more start on it than its slots (tasks/m1-assort).
        sm::GameData shelves = result.data;
        const std::string firstId = shelves.categories.front().id;
        const std::string firstPlace = "category \"" + firstId + "\": ";
        shelves.categories.front().slots = 0;
        problems = sm::validateGameData(shelves);
        REQUIRE(problems.size() == 1u);
        CHECK(lists(problems, firstPlace + "slots must be 1 or more (0)"));
        shelves = result.data;
        for (sm::ProductDef& p : shelves.products) if (p.category == firstId) p.startShelved = true;   // 8 on 7 slots
        problems = sm::validateGameData(shelves);
        REQUIRE(problems.size() == 1u);
        CHECK(lists(problems, firstPlace + "more products start on the shelf than its slots (8)"));

        // The scenario's length and its goals must not be negative (m1-goals reviews R1, m1-sweep B13).
        sm::GameData scenario = result.data;
        const std::string scenarioProblem = "scenario \"" + scenario.scenario.id + "\": months must be 1 or more and the goals 0 or more";
        scenario.scenario.months = 0;
        problems = sm::validateGameData(scenario);
        REQUIRE(problems.size() == 1u);
        CHECK(lists(problems, scenarioProblem));
        scenario.scenario = result.data.scenario;
        scenario.scenario.goalWasteRatePct = -1.0;
        problems = sm::validateGameData(scenario);
        REQUIRE(problems.size() == 1u);
        CHECK(lists(problems, scenarioProblem));

        // A guidance card's doneWhen must be one of the data's kinds (m1-guide reviews R1, m1-sweep B17).
        scenario.scenario = result.data.scenario;
        REQUIRE_FALSE(scenario.scenario.guidance.empty());
        scenario.scenario.guidance[0].doneWhen = "dance";
        problems = sm::validateGameData(scenario);
        REQUIRE(problems.size() == 1u);
        CHECK(lists(problems, "scenario \"" + scenario.scenario.id + "\": guidance \"" + scenario.scenario.guidance[0].title
                              + "\" has an unknown open or doneWhen"));
    }

    SUBCASE("a damaged GameData returns every problem, not only the first") {
        sm::GameData data;
        sm::CategoryDef vegetable;
        vegetable.id = "vegetable";
        vegetable.slots = 2;                    // room for both cabbages
        sm::SupplierDef fresh;
        fresh.id = "s01";
        sm::ProductDef cabbage;
        cabbage.id = "u_001";
        cabbage.category = "vegetable";
        cabbage.supplier = "s01";
        cabbage.basePrice = 158;
        sm::ProductDef sameCabbage = cabbage;   // the same id again
        sm::ProductDef nori = cabbage;
        nori.id = "u_002";
        nori.category = "seaweed";              // a category that does not exist
        sm::EffectDef odd;
        odd.id = "eff_odd";
        odd.target = "utility";
        odd.form = "cubic";                     // not one of the four forms
        sm::SupplierDef broken;                 // review P1 (tasks/mvp/checks.md M9): 0 per order and a negative lead time
        broken.id = "s09";
        broken.minQty = 0;
        broken.leadDays = -1;
        data.categories.push_back(vegetable);
        data.suppliers.push_back(fresh);
        data.suppliers.push_back(broken);
        data.products.push_back(cabbage);
        data.products.push_back(sameCabbage);
        data.products.push_back(nori);
        data.effects.push_back(odd);

        const std::vector<std::string> problems = sm::validateGameData(data);

        REQUIRE(problems.size() == 5);
        CHECK(lists(problems, "supplier \"s09\": minQty must be 1 or more (0)"));
        CHECK(lists(problems, "supplier \"s09\": leadDays must be 0 or more (-1)"));
        CHECK(lists(problems, "products: duplicate id \"u_001\""));
        CHECK(lists(problems, "product \"u_002\": unknown category \"seaweed\""));
        CHECK(lists(problems, "effect \"eff_odd\": unknown form \"cubic\""));
    }
}
