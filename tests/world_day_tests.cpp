// The true world's day (src/world/day.cpp) with the real data: the boundaries of the sales, the closing and the determinism.
#include "vendor/doctest/doctest.h"

#include <algorithm>
#include <array>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "core/game_data.h"
#include "observe/record.h"
#include "test_paths.h"
#include "world/day.h"
#include "world/state.h"
#include "world/true_params.h"

namespace sm {
namespace {

const std::uint64_t kSeed = 20261128ull;
const int kBands = 3;

// The real data, read but not checked here: a case stops when it does not validate.
DataResult loadRealData() { return loadGameData(test::assetsDir()); }

// A state on the day: every product has one lot of its quantity received that day (0: no lot), the base price as its
// tag, and the store's starting cash and reputation.
WorldState stateOn(const GameData& data, const std::vector<int>& qty, int day) {
    WorldState w;
    w.day = day;
    w.cash = data.store.startCash;
    w.reputation = data.store.startReputation;
    w.openMinute = data.store.openMinute;   // the store's hours and registers at the start (tasks/m1-staff)
    w.closeMinute = data.store.closeMinute;
    for (int band = 0; band < 3; ++band) w.registers[band] = data.store.startRegisters[band];
    for (std::size_t i = 0; i < data.products.size(); ++i) {
        const ProductDef& p = data.products[i];
        w.prices[p.id] = p.basePrice;
        if (qty[i] <= 0) continue;
        const int expiryDay = p.shelfLifeDays > 0 ? day + p.shelfLifeDays : INT_MAX;
        w.lots.push_back(Lot{p.id, qty[i], day, expiryDay, unitCost(p)});
    }
    return w;
}

// The day from its morning to the next one.
DayResult runDay(const GameData& data, const TrueParams& truth, WorldState& w) {
    DayResult result;
    startMorning(data, kSeed, w, result);
    runBusinessAndClose(data, truth, kSeed, w, result);
    return result;
}

int customersOf(const DayResult& r) { return r.customers[0] + r.customers[1] + r.customers[2]; }

int soldOf(const ProductSale& sale) { return sale.sold[0] + sale.sold[1] + sale.sold[2]; }

void add(std::string& text, long long value) { text += " " + std::to_string(value); }

// Everything a record holds, as one text: two equal texts are the same result.
std::string textOf(const ProductSale& sale) {
    std::string text;
    for (int band = 0; band < kBands; ++band) {
        text += " " + std::to_string(sale.sold[band]) + (sale.stockout[band] ? "!" : "-");
    }
    add(text, sale.revenue);
    add(text, sale.cost);
    return text;
}

std::string textOf(const DayResult& r) {
    std::string text = std::to_string(r.day) + (r.weather.rain ? " rain" : " dry");
    add(text, r.weather.maxTemp);
    for (int customers : r.customers) add(text, customers);
    add(text, r.revenue);
    add(text, r.cost);
    add(text, r.waste);
    add(text, r.labor);
    add(text, r.utilities);
    add(text, r.rent);
    for (const auto& item : r.sales) text += " | " + item.first + textOf(item.second);
    for (const Discard& d : r.discards) {
        text += " | " + d.productId;
        add(text, d.qty);
        add(text, d.cost);
    }
    return text;
}

std::string textOf(const WorldState& w) {
    std::string text = std::to_string(w.day) + " " + std::to_string(w.phase) + (w.gameOver ? " over" : " live");
    add(text, w.cash);
    add(text, w.reputation);
    for (const Lot& lot : w.lots) {
        text += " | " + lot.productId;
        add(text, lot.qty);
        add(text, lot.receivedDay);
        add(text, lot.expiryDay);
        add(text, lot.unitCost);
    }
    for (const auto& item : w.stockoutBandsPrev) text += " | out " + item.first + " " + std::to_string(item.second);
    return text;
}

}  // namespace
}  // namespace sm

using namespace sm;

TEST_CASE("testSaleBoundaries") {
    const DataResult loaded = loadRealData();
    const std::string problem = loaded.problems.empty() ? std::string("the data is valid") : loaded.problems.front();
    REQUIRE_MESSAGE(loaded.ok(), problem);
    const GameData& data = loaded.data;
    REQUIRE_FALSE(data.products.empty());
    const TrueParams truth = makeTrueParams(data, kSeed);
    const std::size_t products = data.products.size();

    // What a day wants: with plenty of stock nothing runs out, so what sold is what was wanted.
    const std::vector<int> plenty(products, 1000000);
    WorldState fullState = stateOn(data, plenty, 0);
    const DayResult wanted = runDay(data, truth, fullState);
    std::vector<int> wantedUnits(products, 0);
    std::vector<std::array<int, 3>> wantedByBand(products);
    std::size_t mostWanted = 0;
    for (std::size_t i = 0; i < products; ++i) {
        const auto it = wanted.sales.find(data.products[i].id);
        if (it == wanted.sales.end()) continue;   // nothing was wanted of it
        for (int band = 0; band < kBands; ++band) CHECK_FALSE(it->second.stockout[band]);
        wantedByBand[i] = it->second.sold;
        wantedUnits[i] = soldOf(it->second);
        if (wantedUnits[i] > wantedUnits[mostWanted]) mostWanted = i;
    }
    REQUIRE(wantedUnits[mostWanted] >= 1);
    const std::string starved = data.products[mostWanted].id;
    const bool wantedInEveryBand = wantedByBand[mostWanted][0] >= 1 && wantedByBand[mostWanted][1] >= 1
        && wantedByBand[mostWanted][2] >= 1;
    REQUIRE_MESSAGE(wantedInEveryBand, "the most wanted product must be wanted in every band");
    const std::array<int, 3> starvedWants = wantedByBand[mostWanted];

    // Stock exactly what is wanted (one unit more for a product that is not wanted in the last band, so that its shelf
    // is never empty): everything sells as on a day of plenty and no band is out of stock. The stock runs to exactly
    // zero in the band where its last unit is wanted: that is not a stockout either.
    std::vector<int> exact = wantedUnits;
    for (std::size_t i = 0; i < products; ++i) {
        if (exact[i] == 0 || wantedByBand[i][2] == 0) exact[i] += 1;
    }
    WorldState exactState = stateOn(data, exact, 0);
    const DayResult exactResult = runDay(data, truth, exactState);
    CHECK(exactResult.customers == wanted.customers);
    CHECK(exactResult.revenue == wanted.revenue);
    CHECK(exactState.stockoutBandsPrev.empty());
    for (std::size_t i = 0; i < products; ++i) {
        const auto it = exactResult.sales.find(data.products[i].id);
        if (wantedUnits[i] == 0) {
            CHECK(it == exactResult.sales.end());   // neither sold nor out of stock: not recorded
        } else {
            REQUIRE(it != exactResult.sales.end());
            CHECK(it->second.sold == wantedByBand[i]);
            for (int band = 0; band < kBands; ++band) CHECK_FALSE(it->second.stockout[band]);
        }
        CHECK(stockOf(exactState, data.products[i].id) == (wantedByBand[i][2] == 0 ? 1 : 0));
    }

    // One unit short of what is wanted, for the most wanted product: it sells all but that unit, and is out of stock in
    // the last band only (it is wanted in every band, so the stock lasts until then).
    std::vector<int> oneShort(products);
    for (std::size_t i = 0; i < products; ++i) oneShort[i] = 2 * wantedUnits[i] + 1000;
    oneShort[mostWanted] = wantedUnits[mostWanted] - 1;
    WorldState shortState = stateOn(data, oneShort, 0);
    const DayResult shortResult = runDay(data, truth, shortState);
    REQUIRE(shortResult.sales.count(starved) == 1);
    const ProductSale shortSale = shortResult.sales.at(starved);
    CHECK(soldOf(shortSale) == wantedUnits[mostWanted] - 1);
    for (int band = 0; band < kBands; ++band) {
        if (band < kBands - 1) {
            CHECK(shortSale.sold[band] == starvedWants[band]);
            CHECK_FALSE(shortSale.stockout[band]);
        } else {
            CHECK(shortSale.sold[band] == starvedWants[band] - 1);
            CHECK(shortSale.stockout[band]);
        }
    }
    CHECK(stockOf(shortState, starved) == 0);
    for (const auto& item : shortResult.sales) {
        if (item.first == starved) continue;   // the others had plenty
        for (int band = 0; band < kBands; ++band) CHECK_FALSE(item.second.stockout[band]);
    }
    CHECK(static_cast<int>(shortState.stockoutBandsPrev.size()) == 1);
    CHECK(shortState.stockoutBandsPrev.at(starved) == 1);

    // Nothing on the shelf: it does not sell, and every band is out of stock. The visitors keep coming.
    std::vector<int> oneEmpty = plenty;
    oneEmpty[mostWanted] = 0;
    WorldState emptyState = stateOn(data, oneEmpty, 0);
    const DayResult emptyResult = runDay(data, truth, emptyState);
    REQUIRE(emptyResult.sales.count(starved) == 1);
    const ProductSale emptySale = emptyResult.sales.at(starved);
    const ProductSale nothing;
    CHECK(emptySale.sold == nothing.sold);
    for (int band = 0; band < kBands; ++band) CHECK(emptySale.stockout[band]);
    CHECK(emptySale.revenue == 0);
    CHECK(emptySale.cost == 0);
    CHECK(stockOf(emptyState, starved) == 0);
    CHECK(static_cast<int>(emptyState.stockoutBandsPrev.size()) == 1);
    CHECK(emptyState.stockoutBandsPrev.at(starved) == kBands);
    CHECK(customersOf(emptyResult) > 0);
    CHECK(emptyResult.customers == wanted.customers);
    // The reputation moves with yesterday's stockouts (none here) and today's waits, the same as on the full shelf's day.
    CHECK(emptyState.reputation == fullState.reputation);

    // The same seed and the same state give the same day.
    WorldState again = stateOn(data, oneEmpty, 0);
    const DayResult againResult = runDay(data, truth, again);
    CHECK(textOf(againResult) == textOf(emptyResult));
    CHECK(textOf(again) == textOf(emptyState));

    // Opening at 12:00: the morning band has no length. Nobody passes the registers in it and nothing sells in it;
    // labor and utilities are those of the shorter day, and the morning's registers cost nothing.
    GameData noon = data;
    noon.store.openMinute = 12 * 60;
    WorldState noonState = stateOn(noon, plenty, 0);
    const DayResult noonResult = runDay(noon, truth, noonState);
    CHECK(noonResult.customers[0] == 0);
    for (const auto& item : noonResult.sales) {
        CHECK(item.second.sold[0] == 0);
        CHECK_FALSE(item.second.stockout[0]);
    }
    const int fullHours = (data.store.closeMinute - data.store.openMinute) / 60;
    const int noonHours = (noon.store.closeMinute - noon.store.openMinute) / 60;
    // The register hours of the start: 3, 5 and 4 hours by band (9:00-21:00); 0, 5 and 4 when opening at noon.
    const int* reg = data.store.startRegisters;
    const int registerHours = reg[0] * 3 + reg[1] * 5 + reg[2] * 4;
    const int noonRegisterHours = reg[1] * 5 + reg[2] * 4;
    CHECK(wanted.labor == fullHours * data.store.laborPerHour + registerHours * data.store.wagePerHour);
    CHECK(wanted.utilities == fullHours * data.store.utilitiesPerHour);
    CHECK(noonResult.labor == noonHours * noon.store.laborPerHour + noonRegisterHours * noon.store.wagePerHour);
    CHECK(noonResult.utilities == noonHours * noon.store.utilitiesPerHour);

    // The rent falls on the month's last day only.
    int monthEnd = 0;
    while (dateOfDay(data.calendar, monthEnd + 1).month == dateOfDay(data.calendar, 0).month) ++monthEnd;
    REQUIRE(monthEnd >= 1);
    WorldState eveState = stateOn(data, plenty, monthEnd - 1);
    const DayResult eve = runDay(data, truth, eveState);
    CHECK(eve.rent == 0);
    WorldState endState = stateOn(data, plenty, monthEnd);
    const DayResult end = runDay(data, truth, endState);
    CHECK(end.rent == data.store.rentPerMonth);
    CHECK(endState.cash == data.store.startCash + end.revenue - end.labor - end.utilities - end.rent);

    // The cash goes below zero at the closing only: exactly zero goes on, one yen less ends the scenario.
    const Yen net = wanted.revenue - wanted.labor - wanted.utilities - wanted.rent;
    WorldState toZero = stateOn(data, plenty, 0);
    toZero.cash = -net;
    runDay(data, truth, toZero);
    CHECK(toZero.cash == 0);
    CHECK_FALSE(toZero.gameOver);
    CHECK(toZero.day == 1);
    CHECK(toZero.phase == 0);
    WorldState belowZero = stateOn(data, plenty, 0);
    belowZero.cash = -net - 1;
    runDay(data, truth, belowZero);
    CHECK(belowZero.cash == -1);
    CHECK(belowZero.gameOver);

    // G (m1-staff S1, 10 x 3 = 30): a move of the reputation below one point a day is carried, not lost to rounding. Only the
    // return to the normal moves it here: 0.004 x the gap of 0.1 is 0.4 points a day, so the third day makes the first point,
    // up from 400 and down from 600 alike (trunc toward 0), and the rest is carried.
    TrueParams returning = truth;
    returning.coefs.at("eff_stockout_rep") = 0.0;
    returning.coefs.at("eff_wait_rep") = 0.0;
    returning.coefs.at("eff_rep_return") = 0.004;
    const struct { int from; int afterTwo; int afterThree; } moves[] = {{400, 400, 401}, {600, 600, 599}};
    for (const auto& m : moves) {
        WorldState w = stateOn(data, plenty, 0);
        w.reputation = m.from;
        runDay(data, returning, w);
        runDay(data, returning, w);
        CHECK(w.reputation == m.afterTwo);
        runDay(data, returning, w);
        CHECK(w.reputation == m.afterThree);
        CHECK(w.reputationCarry == doctest::Approx(m.from < 500 ? 0.2 : -0.2).epsilon(1e-6));
    }

    // G (m1-sweep B2): a product discarded this morning that did not sell gets a row of the day in product id order, with
    // nothing sold; one with a row keeps it.
    DayResult wasted;
    wasted.day = 5;
    wasted.sales["a_sold"] = ProductSale{};
    wasted.sales[starved] = ProductSale{};
    wasted.discards = {{starved, 2, 300}, {"m_never_sold", 4, 400}};
    ObsLog log;
    recordDay(data, wasted, WorldState(), log);
    std::string rows;   // the product rows of the day: the product and its discarded units
    for (const ProductDay& row : log.products) rows += " " + row.productId + ":" + std::to_string(row.discarded);
    CHECK(rows == " a_sold:0 m_never_sold:4 " + starved + ":2");
}

TEST_CASE("testDayCustomersInRange") {
    const DataResult loaded = loadRealData();
    const std::string problem = loaded.problems.empty() ? std::string("the data is valid") : loaded.problems.front();
    REQUIRE_MESSAGE(loaded.ok(), problem);
    const GameData& data = loaded.data;
    REQUIRE_FALSE(data.products.empty());
    const TrueParams truth = makeTrueParams(data, kSeed);

    // Every product starts with 1000 units; thirty days follow one another.
    WorldState w = stateOn(data, std::vector<int>(data.products.size(), 1000), 0);
    int fewest = INT_MAX;
    int most = 0;
    std::string perDay;
    for (int day = 0; day < 30; ++day) {
        const DayResult result = runDay(data, truth, w);
        const int customers = customersOf(result);
        fewest = std::min(fewest, customers);
        most = std::max(most, customers);
        perDay += std::to_string(day) + ":" + std::to_string(customers) + " ";
    }
    CHECK(w.day == 30);
    const std::string report = "customers per day: " + perDay;
    CHECK_MESSAGE(fewest >= 300, report);
    CHECK_MESSAGE(most <= 3000, report);
}
