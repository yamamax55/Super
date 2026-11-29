#include "vendor/doctest/doctest.h"
#include "core/supply.h"
#include <cmath>
#include <filesystem>
#include "sim/autoplay.h"
#include "sim/public.h"
#include "test_paths.h"
#include "world/state.h"
#include <string>
#include <vector>

namespace {

using sm::SupplyEvent;
using sm::Yen;

// An event of the tables; the factor is 1 without one (a stockout).
SupplyEvent event(const char* id, const char* supplierId, const char* kind, int from, int to, double factor = 1.0) {
    SupplyEvent e;
    e.id = id;
    e.supplierId = supplierId;
    e.kind = kind;
    e.from = from;
    e.to = to;
    e.factor = factor;
    return e;
}

// The ids of the events that were found, to compare them with a row of a table.
std::vector<std::string> ids(const std::vector<const SupplyEvent*>& found) {
    std::vector<std::string> out;
    for (const SupplyEvent* e : found)
        out.push_back(e->id);
    return out;
}

}  // namespace

TEST_CASE("testSupplyEvents") {
    // The rows like the plan of assets/supply.json, and one more rise of s01 over the first one (made here; the file is
    // not read): a rise of s01 over 60..120, a stockout of s03 over 200..203, a rise of s02 over 280..330, a rise of s01
    // over 100..150.
    const std::vector<SupplyEvent> events{
        event("sup_fresh_rise", "s01", "price", 60, 120, 1.15),
        event("sup_processed_stockout", "s03", "stockout", 200, 203),
        event("sup_daily_rise", "s02", "price", 280, 330, 1.10),
        event("sup_fresh_rise_more", "s01", "price", 100, 150, 1.10),
    };

    // The price factor of a supplier on a day: the day before a rise and the day after it get 1, both ends of a rise get
    // the factor, two rises of one supplier are multiplied (1.15 x 1.10), the other suppliers get nothing.
    struct FactorRow {
        const char* name;
        std::string supplierId;
        int day;
        double factor;
    };
    const FactorRow factorRows[]{
        {"the day before the rise", "s01", 59, 1.0},
        {"the first day of the rise", "s01", 60, 1.15},
        {"the day before the second rise of the supplier", "s01", 99, 1.15},
        {"the first day of the two rises", "s01", 100, 1.265},
        {"the last day of the first rise, under the second", "s01", 120, 1.265},
        {"the day after the first rise", "s01", 121, 1.10},
        {"the last day of the second rise", "s01", 150, 1.10},
        {"the day after the second rise", "s01", 151, 1.0},
        {"another supplier on the days of the rise of s01", "s02", 100, 1.0},
        {"the first day of the rise of s02", "s02", 280, 1.10},
        {"the last day of the rise of s02", "s02", 330, 1.10},
        {"the day after the rise of s02", "s02", 331, 1.0},
        {"a stockout is no price factor", "s03", 201, 1.0},
        {"a supplier without an event", "inhouse", 100, 1.0},
        {"day 0", "s01", 0, 1.0},
    };
    for (const FactorRow& row : factorRows) {
        CAPTURE(row.name);
        CHECK(sm::supplyPriceFactor(events, row.supplierId, row.day) == doctest::Approx(row.factor));
    }

    // A stockout covers both of its ends; the day before and the day after are free; the other suppliers are not stopped,
    // and a price rise stops no one.
    struct StoppedRow {
        const char* name;
        std::string supplierId;
        int day;
        bool stopped;
    };
    const StoppedRow stoppedRows[]{
        {"the day before the stockout", "s03", 199, false},
        {"the first day of the stockout", "s03", 200, true},
        {"a day in the stockout", "s03", 202, true},
        {"the last day of the stockout", "s03", 203, true},
        {"the day after the stockout", "s03", 204, false},
        {"another supplier during the stockout", "s01", 201, false},
        {"a price rise is no stockout", "s02", 300, false},
    };
    for (const StoppedRow& row : stoppedRows) {
        CAPTURE(row.name);
        CHECK(sm::supplyStopped(events, row.supplierId, row.day) == row.stopped);
    }

    // The events to tell of: those that start on the day, and those that ended the day before (the morning after). Two
    // events may start the same day (a and c) or end the same day (a and e): both are told, in the order of the table.
    const std::vector<SupplyEvent> told{
        event("a", "s01", "price", 60, 120, 1.15),
        event("b", "s03", "stockout", 200, 203),
        event("c", "s01", "price", 60, 90, 1.10),
        event("d", "s02", "price", 280, 330, 1.10),
        event("e", "s02", "stockout", 40, 120),
    };
    struct ToldRow {
        const char* name;
        int day;
        std::vector<std::string> starting, ended;
    };
    const ToldRow toldRows[]{
        {"day 0", 0, {}, {}},
        {"the first start", 40, {"e"}, {}},
        {"the day before the other starts", 59, {}, {}},
        {"two events start the same day", 60, {"a", "c"}, {}},
        {"the day after a short rise", 91, {}, {"c"}},
        {"the last day of an event is not the day after it", 120, {}, {}},
        {"the day after two events that ended the same day", 121, {}, {"a", "e"}},
        {"the first day of the stockout", 200, {"b"}, {}},
        {"the day after the stockout", 204, {}, {"b"}},
        {"the last day of the rise of s02", 330, {}, {}},
        {"the day after the rise of s02", 331, {}, {"d"}},
    };
    for (const ToldRow& row : toldRows) {
        CAPTURE(row.name);
        CHECK(ids(sm::supplyEventsStarting(told, row.day)) == row.starting);
        CHECK(ids(sm::supplyEventsEnded(told, row.day)) == row.ended);
    }

    // Without events: no factor, no stockout, nothing to tell.
    CHECK(sm::supplyPriceFactor({}, "s01", 60) == 1.0);
    CHECK_FALSE(sm::supplyStopped({}, "s03", 201));
    CHECK(sm::supplyEventsStarting({}, 60).empty());
    CHECK(sm::supplyEventsEnded({}, 121).empty());

    // The unit cost of an order: with both factors 1 it is the cost before stage D, round(base x rate) with the half
    // away from 0; a rise makes it higher; it is 0 at the least.
    struct CostRow {
        const char* name;
        Yen basePrice;
        double costRate, supplierFactor, priceFactor;
        Yen cost;
    };
    const CostRow costRows[]{
        {"both factors 1: 158 at 0.7 is 110.6", 158, 0.7, 1.0, 1.0, 111},
        {"both factors 1: 39 at 0.7 is 27.3", 39, 0.7, 1.0, 1.0, 27},
        {"both factors 1: 498 at 0.55 is 273.9", 498, 0.55, 1.0, 1.0, 274},
        {"both factors 1: a price of 0", 0, 0.7, 1.0, 1.0, 0},
        {"the half rounds away from 0: 5 at 0.5 is 2.5", 5, 0.5, 1.0, 1.0, 3},
        {"the half rounds away from 0: 7 at 0.5 is 3.5", 7, 0.5, 1.0, 1.0, 4},
        {"the rise of s01: 158 at 0.7 by 1.15 is 127.19", 158, 0.7, 1.0, 1.15, 127},
        {"the second supplier: 158 at 0.7 by 0.95 is 105.07", 158, 0.7, 0.95, 1.0, 105},
        {"at the least 0: a rate below 0", 100, -0.5, 1.0, 1.0, 0},
    };
    for (const CostRow& row : costRows) {
        CAPTURE(row.name);
        CHECK(sm::orderUnitCost(row.basePrice, row.costRate, row.supplierFactor, row.priceFactor) == row.cost);
    }

    // The problems of the events: one line for each, by the event and then by the check. An event with several problems
    // has a line for each of them.
    const std::vector<std::string> suppliers{"s01", "s02", "s03", "inhouse"};
    const SupplyEvent good = event("good", "s01", "price", 60, 120, 1.15);
    const SupplyEvent goodStop = event("good_stop", "s03", "stockout", 200, 203);
    struct ProblemRow {
        const char* name;
        std::vector<SupplyEvent> events;
        std::vector<std::string> problems;
    };
    const ProblemRow problemRows[]{
        {"no events", {}, {}},
        {"events without a problem", {good, goodStop}, {}},
        {"an empty id",
         {event("", "s01", "price", 60, 120, 1.15)},
         {"supply event \"\": the id is empty"}},
        {"a duplicate id",
         {good, event("good", "s02", "stockout", 200, 203)},
         {"supply event \"good\": the id is a duplicate"}},
        {"an unknown supplier",
         {event("x", "s09", "price", 60, 120, 1.15)},
         {"supply event \"x\": unknown supplier \"s09\""}},
        {"an unknown kind",
         {event("x", "s01", "sale", 60, 120, 1.15)},
         {"supply event \"x\": unknown kind \"sale\""}},
        {"a start below 0",
         {event("x", "s01", "price", -1, 120, 1.15)},
         {"supply event \"x\": from (-1) is below 0"}},
        {"an end before the start",
         {event("x", "s01", "price", 120, 119, 1.15)},
         {"supply event \"x\": to (119) is before from (120)"}},
        {"a price factor of 0",
         {event("x", "s01", "price", 60, 120, 0.0)},
         {"supply event \"x\": the factor (0.000000) is 0 or less"}},
        {"a price factor below 0",
         {event("x", "s01", "price", 60, 120, -1.5)},
         {"supply event \"x\": the factor (-1.500000) is 0 or less"}},
        {"the stockout's factor is not looked at",
         {event("x", "s03", "stockout", 200, 203, 0.0)},
         {}},
        {"every problem of the events, in their order",
         {event("x", "s09", "price", -1, -5, 0.0), event("x", "s01", "sale", 200, 203)},
         {"supply event \"x\": unknown supplier \"s09\"",
          "supply event \"x\": from (-1) is below 0",
          "supply event \"x\": to (-5) is before from (-1)",
          "supply event \"x\": the factor (0.000000) is 0 or less",
          "supply event \"x\": the id is a duplicate",
          "supply event \"x\": unknown kind \"sale\""}},
    };
    for (const ProblemRow& row : problemRows) {
        CAPTURE(row.name);
        CHECK(sm::supplyProblems(row.events, suppliers) == row.problems);
    }
}

// R (tasks/m3-supply, the commander's part): the price rise reaches the order's cost and the cash, the lot keeps the cost of
// its order, a stockout refuses its supplier and the second one takes the order, the automatic orders switch, and the
// notices tell the start.
TEST_CASE("testSupplyInTheWorld") {
    const sm::DataResult loaded = sm::loadGameData(sm::test::assetsDir());
    REQUIRE_MESSAGE(loaded.ok(), (loaded.problems.empty() ? std::string() : loaded.problems.front()));
    sm::GameData data = loaded.data;
    data.store.startCash = 10000000000;   // the run reaches day 200 whatever the balance of the automatic orders
    const sm::ProductDef* cabbage = data.product("u_001");
    const sm::ProductDef* rice = data.product("u_065");
    REQUIRE(cabbage != nullptr);
    REQUIRE(rice != nullptr);
    REQUIRE(cabbage->supplier == "s01");
    REQUIRE(rice->supplier == "s03");
    REQUIRE(rice->altSupplier == "s06");
    auto g = sm::newGame(data, 41);
    const auto runTo = [&g](int day) {
        while (sm::visibleStore(*g).day < day) {
            sm::autoMorning(*g, false, 41);
            sm::advance(*g, sm::AdvanceMode::OneDay);
        }
    };
    // Save, resume and run both three days: the same state (S, m3-supply reviews).
    const auto sameAfterResume = [&data](sm::Game& a, const char* name) {
        std::string error;
        const auto dir = std::filesystem::path(sm::test::repoDir()) / "work" / "tests-tmp";
        std::filesystem::create_directories(dir);
        const std::string file = (dir / name).string();
        REQUIRE(sm::saveGame(a, file, error));
        auto b = sm::loadGame(data, file, error);
        REQUIRE_MESSAGE(b, error);
        CHECK(sm::stateHash(*b) == sm::stateHash(a));
        for (int i = 0; i < 3; ++i) {
            sm::autoMorning(a, false, 41);
            sm::advance(a, sm::AdvanceMode::OneDay);
            sm::autoMorning(*b, false, 41);
            sm::advance(*b, sm::AdvanceMode::OneDay);
        }
        CHECK(sm::stateHash(*b) == sm::stateHash(a));
    };
    // Before the rise, the cost is the standard one; another product's supplier is refused.
    CHECK(sm::placeOrder(*g, cabbage->id, 1, "s03").error == sm::CommandError::BadValue);
    runTo(60);
    const sm::Yen cashBefore = sm::visibleStore(*g).cash;
    REQUIRE(sm::placeOrder(*g, cabbage->id, 10).accepted);
    const sm::Yen risen = std::llround(158.0 * 0.7 * 1.0 * 1.15);
    CHECK(sm::visibleStore(*g).cash == cashBefore - 10 * risen);
    CHECK(sm::visibleStore(*g).orders.back().unitCost == risen);
    CHECK(sm::visibleStore(*g).orders.back().supplierId == "s01");
    bool told = false;
    for (const sm::Notice& n : sm::notices(*g)) told = told || (n.day == 60 && n.text.find("値上げ") != std::string::npos);
    CHECK(told);
    // Day 61: the cabbages bought at the risen cost are on the shelf (s01 brings them the next day). A save then keeps the lots'
    // cost (m3-supply re-review: the day 200 save below holds no lot of the rise any more).
    sm::advance(*g, sm::AdvanceMode::OneDay);
    REQUIRE(sm::visibleStore(*g).day == 61);
    REQUIRE(sm::visibleStore(*g).stock.at(cabbage->id) >= 10);
    sameAfterResume(*g, "supply-61.json");
    // The stockout of s03 on day 200: refused there, taken by s06 at its own cost; the automatic orders go to s06.
    runTo(200);
    CHECK(sm::placeOrder(*g, rice->id, 24).error == sm::CommandError::NoSupply);
    REQUIRE(sm::placeOrder(*g, rice->id, 24, "s06").accepted);
    CHECK(sm::visibleStore(*g).orders.back().unitCost == std::llround(3980.0 * 0.85 * 1.04));
    // S (m3-supply review P1): a save holding an order from the second supplier resumes the same, and the order keeps its
    // supplier and cost.
    {
        std::string error;
        const auto dir = std::filesystem::path(sm::test::repoDir()) / "work" / "tests-tmp";
        std::filesystem::create_directories(dir);
        const std::string file = (dir / "supply-200.json").string();
        REQUIRE(sm::saveGame(*g, file, error));
        auto b = sm::loadGame(data, file, error);
        REQUIRE_MESSAGE(b, error);
        CHECK(sm::visibleStore(*b).orders.back().supplierId == "s06");
        CHECK(sm::visibleStore(*b).orders.back().unitCost == std::llround(3980.0 * 0.85 * 1.04));
    }
    sameAfterResume(*g, "supply-200b.json");
    sm::autoMorning(*g, false, 41);
    bool fromS03 = false;
    // s03 takes 2 days: an order arriving on day 202 or later was placed during the stockout (day 199's arrive on day 201).
    for (const sm::OrderView& o : sm::visibleStore(*g).orders) fromS03 = fromS03 || (o.supplierId == "s03" && o.arriveDay >= 202);
    CHECK_FALSE(fromS03);

    // The lot keeps the cost paid on the order, not the cost of the day it arrives.
    sm::WorldState w;
    w.day = 5;
    w.orders.push_back(sm::Order{1, cabbage->id, 3, 4, 5, "s01", 127});
    sm::receiveOrders(data, w);
    REQUIRE(w.lots.size() == 1u);
    CHECK(w.lots.front().unitCost == 127);
    // G (tasks/m3-sweep B26): an order with a supplier that paid a cost rounded to 0 gives a lot of cost 0, not the product's
    // standard cost. It comes after the lot of the same day that arrived first.
    w.orders.push_back(sm::Order{2, cabbage->id, 3, 4, 5, "s01", 0});
    sm::receiveOrders(data, w);
    REQUIRE(w.lots.size() == 2u);
    CHECK(w.lots.back().unitCost == 0);
}
