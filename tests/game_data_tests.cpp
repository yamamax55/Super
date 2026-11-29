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
    }

    SUBCASE("a damaged GameData returns every problem, not only the first") {
        sm::GameData data;
        sm::CategoryDef vegetable;
        vegetable.id = "vegetable";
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
