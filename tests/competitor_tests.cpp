#include "vendor/doctest/doctest.h"
#include "core/competitors.h"

#include <iterator>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace {

using sm::CategoryDef;
using sm::CompetitorDef;
using sm::ProductDef;
using sm::Yen;

// A competitor with the given categories (empty: all), price index and category indexes; the other fields play no part.
CompetitorDef competitorOf(const char* id, std::vector<std::string> categories, double priceIndex,
                           std::map<std::string, double> categoryIndex) {
    CompetitorDef competitor;
    competitor.id = id;
    competitor.name = "store";
    competitor.priceIndex = priceIndex;
    competitor.categories = std::move(categories);
    competitor.categoryIndex = std::move(categoryIndex);
    return competitor;
}

// A product of the category with the base price; the other fields play no part.
ProductDef productOf(const char* category, Yen basePrice) {
    ProductDef product;
    product.category = category;
    product.basePrice = basePrice;
    return product;
}

// Six categories with the ids of assets/products.json; the other fields play no part.
std::vector<CategoryDef> sixCategories() {
    std::vector<CategoryDef> categories;
    for (const char* id : {"vegetable", "fruit", "fish", "deli", "frozen", "household"}) categories.push_back({id, id});
    return categories;
}

// Five stores in the shape of assets/competitors.json: what each one sells and its indexes.
std::vector<CompetitorDef> fiveStores() {
    return {
        competitorOf("c01", {}, 1.0, {}),
        competitorOf("c02", {"vegetable", "frozen", "household"}, 0.85, {{"frozen", 0.9}}),
        competitorOf("c03", {}, 0.9, {}),
        competitorOf("c04", {"vegetable", "fruit", "fish", "deli", "frozen"}, 1.2, {{"fruit", 1.1}}),
        competitorOf("c05", {"frozen", "household"}, 0.92, {{"household", 0.9}}),
    };
}

}  // namespace

TEST_CASE("testCompetitorProblems") {
    // The five stores as they are have no problem.
    CHECK(competitorProblems(fiveStores(), sixCategories()).empty());

    // One place broken in one store, and the one problem it must give after `competitor "<id>": `.
    struct Broken {
        const char* name;
        int row;                          // the store to break
        void (*breakIt)(CompetitorDef&);  // breaks it in one place
        const char* id;                   // the store's id once broken
        const char* problem;
    };
    const Broken broken[]{
        {"a duplicate id", 2, [](CompetitorDef& store) { store.id = "c01"; }, "c01", "the id is a duplicate of an earlier row"},
        {"an empty id", 2, [](CompetitorDef& store) { store.id.clear(); }, "", "the id is empty"},
        {"an empty name", 2, [](CompetitorDef& store) { store.name.clear(); }, "c03", "the name is empty"},
        {"priceIndex 0", 1, [](CompetitorDef& store) { store.priceIndex = 0.0; }, "c02", "priceIndex is 0 or less"},
        {"a negative categoryIndex", 4, [](CompetitorDef& store) { store.categoryIndex["household"] = -0.9; }, "c05",
         "categoryIndex \"household\" is 0 or less"},
        {"a negative distanceKm", 3, [](CompetitorDef& store) { store.distanceKm = -2.5; }, "c04", "distanceKm is negative"},
        {"an unknown category in categories", 0, [](CompetitorDef& store) { store.categories = {"sushi"}; }, "c01",
         "unknown category \"sushi\" in categories"},
        {"an unknown category in categoryIndex", 1, [](CompetitorDef& store) { store.categoryIndex["sushi"] = 1.1; }, "c02",
         "unknown category \"sushi\" in categoryIndex"},
    };
    for (const Broken& row : broken) {
        CAPTURE(row.name);
        std::vector<CompetitorDef> stores = fiveStores();
        row.breakIt(stores[static_cast<std::size_t>(row.row)]);
        const std::vector<std::string> problems = competitorProblems(stores, sixCategories());
        CHECK(problems.size() == 1);
        if (problems.size() == 1) CHECK(problems[0] == "competitor \"" + std::string(row.id) + "\": " + row.problem);
    }

    // Several problems at once: by store, then in the order of the checks.
    std::vector<CompetitorDef> stores = fiveStores();
    stores[0].name.clear();
    stores[0].priceIndex = 0.0;
    stores[0].distanceKm = -1.0;
    stores[4].categoryIndex["sushi"] = 1.0;
    stores[4].categories.push_back("sushi");
    const std::vector<std::string> problems = competitorProblems(stores, sixCategories());
    const char* const expected[]{
        "competitor \"c01\": the name is empty",
        "competitor \"c01\": priceIndex is 0 or less",
        "competitor \"c01\": distanceKm is negative",
        "competitor \"c05\": unknown category \"sushi\" in categories",
        "competitor \"c05\": unknown category \"sushi\" in categoryIndex",
    };
    CHECK(problems.size() == std::size(expected));
    for (std::size_t i = 0; i < std::size(expected) && i < problems.size(); ++i) CHECK(problems[i] == expected[i]);

    // A competitor (the categories it sells, empty: all; its price index; its category indexes), a product (its category and
    // its base price) and the price tag the competitor gives it. The border is the tens rounded first (tasks/m3-sweep B22): raw
    // 99.6 is 98 like raw 100, and raw 94.9 is 95.
    struct PriceRow {
        const char* name;
        std::vector<std::string> categories;
        double priceIndex;
        std::map<std::string, double> categoryIndex;
        const char* category;
        Yen basePrice;
        Yen expected;
    };
    const PriceRow prices[]{
        {"a category it does not sell", {"frozen"}, 1.0, {}, "fish", 200, 0},
        {"an empty list sells every category", {}, 1.0, {}, "fish", 200, 198},
        {"raw 0", {}, 1.0, {}, "fish", 0, 1},
        {"raw 0.4", {}, 0.004, {}, "fish", 100, 1},
        {"raw 94.9", {}, 0.949, {}, "fish", 100, 95},
        {"raw 99.4", {}, 0.994, {}, "fish", 100, 98},
        {"raw 99.6", {}, 0.996, {}, "fish", 100, 98},
        {"raw 100", {}, 1.0, {}, "fish", 100, 98},
        {"raw 105, halfway goes up", {}, 1.05, {}, "fish", 100, 108},
        {"raw 134.3", {}, 1.343, {}, "fish", 100, 128},
        {"raw 158", {}, 1.58, {}, "fish", 100, 158},
        {"raw 189.6", {}, 1.896, {}, "fish", 100, 188},
        {"the category index is multiplied", {}, 1.0, {{"frozen", 0.9}}, "frozen", 200, 178},
        {"the index of another category is not", {}, 1.0, {{"frozen", 0.9}}, "fish", 200, 198},
        {"both indexes", {}, 1.2, {{"fruit", 1.1}}, "fruit", 300, 398},
    };
    for (const PriceRow& row : prices) {
        CAPTURE(row.name);
        const CompetitorDef competitor = competitorOf("c01", row.categories, row.priceIndex, row.categoryIndex);
        CHECK(competitorPrice(competitor, productOf(row.category, row.basePrice)) == row.expected);
    }
}
