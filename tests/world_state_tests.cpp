#include "vendor/doctest/doctest.h"
#include <climits>
#include <cstddef>
#include <vector>
#include "core/game_data.h"
#include "world/state.h"

namespace {

// Two products in id order. u_001 keeps for 3 days and costs 101 * 0.5 = 50.5 yen, rounded to 51. u_002 never expires.
sm::GameData twoProducts() {
    sm::ProductDef a;
    a.id = "u_001";
    a.basePrice = 101;
    a.costRate = 0.5;
    a.shelfLifeDays = 3;
    sm::ProductDef b;
    b.id = "u_002";
    b.basePrice = 200;
    b.costRate = 0.75;
    sm::GameData data;
    data.products.push_back(a);
    data.products.push_back(b);
    return data;
}

sm::Order order(int orderNo, const char* productId, int qty, int arriveDay) {
    sm::Order o;
    o.orderNo = orderNo;
    o.productId = productId;
    o.qty = qty;
    o.arriveDay = arriveDay;
    return o;
}

sm::Lot lot(const char* productId, int qty, int receivedDay, int expiryDay, sm::Yen unitCost) {
    sm::Lot l;
    l.productId = productId;
    l.qty = qty;
    l.receivedDay = receivedDay;
    l.expiryDay = expiryDay;
    l.unitCost = unitCost;
    return l;
}

}  // namespace

// Lots, expiry and FIFO (docs/detail-world-model.md section 5.1): the rules that decide sales, cost and discards.
TEST_CASE("testLotsExpiryAndFifo") {
    const sm::GameData data = twoProducts();

    SUBCASE("Only the orders of the day arrive, and the lots keep their order") {
        sm::WorldState w;
        w.orders = {order(1, "u_002", 5, 1), order(2, "u_001", 4, 3), order(3, "u_001", 6, 3), order(4, "u_001", 2, 4)};
        sm::receiveOrders(data, w);
        CHECK(w.lots.empty());
        CHECK(w.orders.size() == 4);

        w.day = 1;
        sm::receiveOrders(data, w);
        REQUIRE(w.lots.size() == 1);
        CHECK(w.lots[0].productId == "u_002");
        CHECK(w.lots[0].qty == 5);
        CHECK(w.lots[0].receivedDay == 1);
        CHECK(w.lots[0].expiryDay == INT_MAX);
        CHECK(w.lots[0].unitCost == 150);
        CHECK(w.orders.size() == 3);

        w.day = 3;
        sm::receiveOrders(data, w);
        CHECK(w.orders.size() == 1);
        w.day = 4;
        sm::receiveOrders(data, w);
        CHECK(w.orders.empty());

        // Product order whatever the arrival order, then receivedDay order, then orderNo order.
        const std::vector<sm::Lot> expected = {lot("u_001", 4, 3, 6, 51), lot("u_001", 6, 3, 6, 51),
                                               lot("u_001", 2, 4, 7, 51), lot("u_002", 5, 1, INT_MAX, 150)};
        REQUIRE(w.lots.size() == expected.size());
        for (std::size_t i = 0; i < expected.size(); ++i) {
            CHECK(w.lots[i].productId == expected[i].productId);
            CHECK(w.lots[i].qty == expected[i].qty);
            CHECK(w.lots[i].receivedDay == expected[i].receivedDay);
            CHECK(w.lots[i].expiryDay == expected[i].expiryDay);
            CHECK(w.lots[i].unitCost == expected[i].unitCost);
        }
        CHECK(sm::stockOf(w, "u_001") == 12);
        CHECK(sm::stockOf(w, "u_002") == 5);
    }

    SUBCASE("A lot lasts through its expiry day and is discarded the next morning") {
        sm::WorldState w;
        w.lots = {lot("u_001", 2, 1, 4, 51), lot("u_001", 4, 5, 5, 51), lot("u_001", 1, 5, 5, 51),
                  lot("u_002", 3, 2, 5, 150), lot("u_002", 7, 2, 12, 150)};

        w.day = 5;
        const std::vector<sm::Discard> day5 = sm::discardExpired(w);
        REQUIRE(day5.size() == 1);
        CHECK(day5[0].productId == "u_001");
        CHECK(day5[0].qty == 2);
        CHECK(day5[0].cost == 102);
        CHECK(w.lots.size() == 4);

        w.day = 6;
        const std::vector<sm::Discard> day6 = sm::discardExpired(w);
        REQUIRE(day6.size() == 2);
        CHECK(day6[0].productId == "u_001");
        CHECK(day6[0].qty == 5);
        CHECK(day6[0].cost == 255);
        CHECK(day6[1].productId == "u_002");
        CHECK(day6[1].qty == 3);
        CHECK(day6[1].cost == 450);
        REQUIRE(w.lots.size() == 1);
        CHECK(w.lots[0].qty == 7);
        CHECK(sm::stockOf(w, "u_001") == 0);
        CHECK(sm::discardExpired(w).empty());
    }

    SUBCASE("A product without expiry is never discarded") {
        sm::WorldState w;
        w.orders = {order(1, "u_002", 3, 1)};
        w.day = 1;
        sm::receiveOrders(data, w);
        REQUIRE(w.lots.size() == 1);
        CHECK(w.lots[0].expiryDay == INT_MAX);
        w.day = 5000;
        CHECK(sm::discardExpired(w).empty());
        CHECK(sm::stockOf(w, "u_002") == 3);
    }

    SUBCASE("Sales take the oldest lot first and carry its cost") {
        sm::WorldState w;
        w.lots = {lot("u_001", 2, 1, 9, 40), lot("u_001", 3, 4, 9, 50), lot("u_002", 5, 2, 9, 150)};
        sm::Yen cost = 0;
        CHECK(sm::takeUnits(w, "u_001", 0, cost) == 0);
        CHECK(cost == 0);
        CHECK(w.lots.size() == 3);

        CHECK(sm::takeUnits(w, "u_001", 3, cost) == 3);
        CHECK(cost == 2 * 40 + 50);
        REQUIRE(w.lots.size() == 2);
        CHECK(w.lots[0].productId == "u_001");
        CHECK(w.lots[0].qty == 2);
        CHECK(w.lots[0].receivedDay == 4);
        CHECK(sm::stockOf(w, "u_001") == 2);

        // More asked than there is: only what is there.
        cost = 0;
        CHECK(sm::takeUnits(w, "u_001", 10, cost) == 2);
        CHECK(cost == 100);
        REQUIRE(w.lots.size() == 1);
        CHECK(w.lots[0].productId == "u_002");
        CHECK(sm::stockOf(w, "u_001") == 0);

        // Nothing left, or never was: nothing taken.
        cost = 0;
        CHECK(sm::takeUnits(w, "u_001", 4, cost) == 0);
        CHECK(sm::takeUnits(w, "u_999", 4, cost) == 0);
        CHECK(cost == 0);
        CHECK(sm::stockOf(w, "u_002") == 5);
    }
}
