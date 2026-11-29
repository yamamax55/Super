// The assortment (tasks/m1-assort): the shelf's slots and the command's checks, and what a product off the shelf does in a day.
#include "vendor/doctest/doctest.h"

#include <climits>
#include <string>

#include "model/demand.h"
#include "sim/public.h"
#include "test_paths.h"
#include "world/day.h"
#include "world/state.h"
#include "world/true_params.h"

using namespace sm;

namespace {
const GameData& assortData() {
    static DataResult loaded = loadGameData(test::assetsDir());
    REQUIRE_MESSAGE(loaded.ok(), (loaded.problems.empty() ? std::string() : loaded.problems.front()));
    return loaded.data;
}
int shelvedIn(const GameData& data, const VisibleStore& v, const std::string& categoryId) {
    int count = 0;
    for (const ProductDef& p : data.products) count += p.category == categoryId && v.offShelf.count(p.id) == 0 ? 1 : 0;
    return count;
}
int soldOf(const ProductSale& sale) { return sale.sold[0] + sale.sold[1] + sale.sold[2]; }
}  // namespace

// R (tasks/m1-assort boundaries): a full shelf refuses one more, a swap in the same morning goes through, the state a product
// already has goes through unchanged, and the running experiment's product stays on the shelf.
TEST_CASE("testShelvedBoundaries") {
    const GameData& data = assortData();
    const CategoryDef* vegetable = data.category("vegetable");
    REQUIRE(vegetable != nullptr);
    REQUIRE(vegetable->slots == 7);
    auto g = newGame(data, 21);
    REQUIRE(shelvedIn(data, visibleStore(*g), "vegetable") == 7);   // full at the start: u_008 is off
    REQUIRE(visibleStore(*g).offShelf.count("u_008") == 1);
    CHECK(visibleStore(*g).stock.at("u_008") == 0);                  // no opening stock off the shelf

    struct Row { const char* name; const char* productId; bool on; bool accepted; CommandError error; int shelved; };
    const Row rows[] = {
        {"a full shelf has no room", "u_008", true, false, CommandError::NoRoom, 7},
        {"already off: nothing changes", "u_008", false, true, CommandError::None, 7},
        {"already on: nothing changes", "u_001", true, true, CommandError::None, 7},
        {"an unknown product", "u_999", true, false, CommandError::Unknown, 7},
        {"take one off: 6 of 7", "u_001", false, true, CommandError::None, 6},
        {"the swap: exactly 7 of 7", "u_008", true, true, CommandError::None, 7},
        {"full again", "u_001", true, false, CommandError::NoRoom, 7},
    };
    for (const Row& r : rows) {
        const CommandReceipt receipt = setShelved(*g, r.productId, r.on);
        CHECK_MESSAGE(receipt.accepted == r.accepted, r.name);
        CHECK_MESSAGE(receipt.error == r.error, r.name);
        CHECK_MESSAGE(shelvedIn(data, visibleStore(*g), "vegetable") == r.shelved, r.name);
    }
    CHECK(visibleStore(*g).offShelf.count("u_001") == 1);
    CHECK(visibleStore(*g).offShelf.count("u_008") == 0);
    // A product off the shelf still takes orders and a price tag (to stock it before it goes back on).
    CHECK(placeOrder(*g, "u_001", 10).accepted);
    CHECK(setPrice(*g, "u_001", 150).accepted);
    // G (m1-assort reviews, 2 x 3 = 6): a product off the shelf goes on no flyer, and a product on next week's flyer stays on
    // the shelf.
    const FlyerPlan offPlan{{FlyerItem{"u_001", 150}}, {data.districts.front().id}};
    CHECK(setFlyer(*g, offPlan).error == CommandError::Locked);
    REQUIRE(setFlyer(*g, FlyerPlan{{FlyerItem{"u_003", 150}}, {data.districts.front().id}}).accepted);
    CHECK(setShelved(*g, "u_003", false).error == CommandError::Locked);
    // m1-assort re-review: this week's flyer holds its product too, and once its week is over the product may leave.
    for (int i = 0; i < 8 && visibleStore(*g).flyerNow.startDay < 0; ++i) advance(*g, AdvanceMode::OneDay);
    REQUIRE(visibleStore(*g).flyerNow.startDay == visibleStore(*g).day);
    CHECK(setShelved(*g, "u_003", false).error == CommandError::Locked);
    for (int i = 0; i < 7; ++i) advance(*g, AdvanceMode::OneDay);
    REQUIRE(visibleStore(*g).flyerNow.startDay < 0);
    REQUIRE(visibleStore(*g).flyerNext.startDay < 0);
    CHECK(setShelved(*g, "u_003", false).accepted);

    // The causal mode: the running experiment's product cannot leave the shelf, and a product off the shelf gets no experiment.
    auto c = newGame(data, 21, GameMode::Causal);
    ExperimentPlan off;
    off.productId = "u_008";
    off.testPrice = 140;
    off.days = 7;
    CHECK(startExperiment(*c, off).error == CommandError::Locked);
    ExperimentPlan plan = off;
    plan.productId = "u_002";
    REQUIRE(startExperiment(*c, plan).accepted);
    CHECK(setShelved(*c, "u_002", false).error == CommandError::Locked);
    CHECK(setShelved(*c, "u_003", false).accepted);   // another product is free
}

// R: a product off the shelf is never chosen, never counted out of stock and never marked down; its lots stay and expire as
// any other. Its buyers go to the rest of the category. Back on the shelf, it sells again.
TEST_CASE("testOffShelfNotSold") {
    const GameData& data = assortData();
    const TrueParams truth = makeTrueParams(data, 23);
    const ProductDef* cabbage = data.product("u_001");
    REQUIRE(cabbage != nullptr);
    const int day = 10;
    WorldState w;
    w.day = day;
    w.cash = data.store.startCash;
    w.reputation = data.store.startReputation;
    w.registers = {2, 3, 2};
    for (const ProductDef& p : data.products) {
        w.prices[p.id] = p.basePrice;
        if (p.category == "vegetable") w.lots.push_back(Lot{p.id, 1000, day, p.id == cabbage->id ? day + 1 : day + 30, unitCost(p)});
    }
    w.markdown["vegetable"] = 90;   // the cabbage's lot is due tomorrow: the markdown would reach it on the shelf
    w.offShelf.insert(cabbage->id);
    DayResult out;
    runBusinessAndClose(data, truth, 23, w, out);
    CHECK(out.sales.count(cabbage->id) == 0);   // not sold, not out of stock, not marked down
    CHECK(stockOf(w, cabbage->id) == 1000);
    int others = 0;
    for (const auto& [id, sale] : out.sales) others += data.product(id)->category == "vegetable" ? soldOf(sale) : 0;
    CHECK(others > 0);

    // The choice set without the cabbage gives each other vegetable a larger share.
    std::map<std::string, bool> all, without;
    for (const ProductDef& p : data.products) {
        if (p.category != "vegetable") continue;
        all[p.id] = true;
        without[p.id] = p.id != cabbage->id;
    }
    const auto sharesAll = productShares(data, truth.coefs, out.causes, "dual_income", "vegetable", all);
    const auto sharesWithout = productShares(data, truth.coefs, out.causes, "dual_income", "vegetable", without);
    CHECK(sharesWithout.at(cabbage->id) == 0.0);
    CHECK(sharesWithout.at("u_002") > sharesAll.at("u_002"));

    // Its lot expires the morning after tomorrow like any other (no special rule off the shelf).
    w.day = day + 2;
    const std::vector<Discard> discarded = discardExpired(w);
    bool cabbageDiscarded = false;
    for (const Discard& d : discarded) cabbageDiscarded = cabbageDiscarded || (d.productId == cabbage->id && d.qty == 1000);
    CHECK(cabbageDiscarded);

    // Back on the shelf with stock, it sells again.
    w.offShelf.clear();
    w.lots.push_back(Lot{cabbage->id, 1000, w.day, w.day + 7, unitCost(*cabbage)});
    w.markdown.clear();
    DayResult back;
    runBusinessAndClose(data, truth, 23, w, back);
    REQUIRE(back.sales.count(cabbage->id) == 1);
    CHECK(soldOf(back.sales.at(cabbage->id)) > 0);
}
