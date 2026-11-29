// The competitors in the choice of store (tasks/m3-compete): the start share as before them, and the share their price moves
// take, more in the districts near them.
#include "vendor/doctest/doctest.h"

#include <cmath>
#include <string>

#include "belief/why.h"
#include "model/demand.h"
#include "sim/autoplay.h"
#include "sim/public.h"
#include "test_paths.h"
#include "world/day.h"

using namespace sm;

namespace {
const GameData& competeData() {
    static DataResult loaded = loadGameData(test::assetsDir());
    REQUIRE_MESSAGE(loaded.ok(), (loaded.problems.empty() ? std::string() : loaded.problems.front()));
    return loaded.data;
}
bool close(double a, double b) { return std::fabs(a - b) <= 1e-12 * std::fabs(b); }
}  // namespace

// R (tasks/m3-compete boundaries): with no price move (0 or not in the causes) every expectation is the one without
// competitors; a competitor's price cut takes visitors from us in every district, the most where it is nearest; a rise gives
// them back.
TEST_CASE("testCompetitorShare") {
    const GameData& data = competeData();
    REQUIRE(data.competitors.size() == 6u);   // c06 opens on day 150 (m3-rivals)
    GameData alone = data;
    alone.competitors.clear();   // the outside alone, as in M1
    const Coefs coefs{{"eff_comp_price_attr", -2.0}};
    Causes still;   // every competitor's move at 0
    for (const CompetitorDef& k : data.competitors) still["comp.price_move[" + k.id + "]"] = 0.0;
    // The day's causes carry every competitor's move, at 0 while the prices stay (m3-compete review, 2 x 3 = 6).
    const Causes day = dayCauses(data, WorldState{}, Weather{});
    for (const CompetitorDef& k : data.competitors) {
        const auto move = day.find("comp.price_move[" + k.id + "]");
        REQUIRE_MESSAGE(move != day.end(), k.id);
        CHECK(move->second == 0.0);
    }
    for (const SegmentDef& s : data.segments) {
        for (const DistrictDef& d : data.districts) {
            const std::string where = s.id + " " + d.id;
            for (int band = 0; band < 3; ++band) {
                const double before = expectedVisits(alone, coefs, Causes{}, s.id, d.id, band);
                CHECK_MESSAGE(close(expectedVisits(data, coefs, still, s.id, d.id, band), before), where);
                CHECK_MESSAGE(close(expectedVisits(data, coefs, Causes{}, s.id, d.id, band), before), where);
            }
        }
    }

    // c03 cuts its prices by 10 percent: nearest to the station (0.8 km), farthest from the north (2.0 km).
    const CompetitorDef* c03 = nullptr;
    for (const CompetitorDef& k : data.competitors) if (k.id == "c03") c03 = &k;
    REQUIRE(c03 != nullptr);
    REQUIRE(c03->districtKm.at("station") < c03->districtKm.at("north"));
    Causes cut = still, rise = still;
    cut["comp.price_move[c03]"] = std::log(0.9);
    rise["comp.price_move[c03]"] = std::log(1.1);
    for (const SegmentDef& s : data.segments) {
        double nearLoss = 0.0, farLoss = 0.0;
        for (const DistrictDef& d : data.districts) {
            const double base = expectedVisits(data, coefs, still, s.id, d.id, 1);
            if (base <= 0.0) continue;   // no households of the segment in the district
            const double afterCut = expectedVisits(data, coefs, cut, s.id, d.id, 1);
            const std::string where = s.id + " " + d.id;
            CHECK_MESSAGE(afterCut < base, where);
            CHECK_MESSAGE(expectedVisits(data, coefs, rise, s.id, d.id, 1) > base, where);
            if (d.id == "station") nearLoss = 1.0 - afterCut / base;
            if (d.id == "north") farLoss = 1.0 - afterCut / base;
        }
        CHECK_MESSAGE(nearLoss > farLoss, s.id);
    }
}

// R (tasks/m3-rivals): the Monday decisions reach the day's causes, the store that follows our prices answers a price cut, and
// the store that opens later is out of the choice before its day and in it from then, announced 14 days ahead.
TEST_CASE("testRivalsInTheWorld") {
    GameData data = competeData();
    data.store.startCash = 10000000000;   // the run must reach day 151 whatever the balance of the automatic orders
    auto g = newGame(data, 31);
    REQUIRE(weekdayOfDay(data.calendar, 4) == 0);   // day 0 is a Thursday: day 4 is the first Monday
    for (const ProductDef& p : data.products) REQUIRE(setPrice(*g, p.id, p.basePrice * 85 / 100).accepted);   // image 0.85
    CHECK(visibleStore(*g).rivals.at("c03").indexPermille == 900);
    for (int i = 0; i < 5; ++i) advance(*g, AdvanceMode::OneDay);   // the business of days 0..4
    const VisibleStore store = visibleStore(*g);
    CHECK(store.rivals.at("c03").indexPermille == 890);         // 0.85 is at least 0.01 under 0.90
    CHECK_FALSE(store.rivals.at("c01").saleCategory.empty());   // a sale every week
    CHECK_FALSE(store.rivals.at("c06").open);
    const ObsLog& log = observations(*g);
    REQUIRE(log.causes.size() == 5u);
    const Causes& before = log.causes[3].causes;   // Sunday: the start states
    const Causes& monday = log.causes[4].causes;
    CHECK(before.at("comp.price_move[c03]") == 0.0);
    CHECK(monday.at("comp.price_move[c03]") == doctest::Approx(std::log(0.89 / 0.9)));
    CHECK(monday.at("comp.sale[c01]") == 1.0);
    CHECK(monday.at("comp.sale_cat[" + store.rivals.at("c01").saleCategory + "]") >= 1.0);
    CHECK(monday.at("comp.open[c06]") == 0.0);

    // c06 opens on day 150: announced on day 136, in the causes from its day, and it takes visitors from us when it opens.
    // Our prices go back to the standard first.
    for (const ProductDef& p : data.products) REQUIRE(setPrice(*g, p.id, p.basePrice).accepted);
    while (visibleStore(*g).day < 151 && !visibleStore(*g).gameOver) {
        autoMorning(*g, false, 31);
        advance(*g, AdvanceMode::OneDay);
    }
    REQUIRE_FALSE(visibleStore(*g).gameOver);
    bool announced = false, opened = false;
    for (const Notice& n : notices(*g)) {
        announced = announced || (n.day == 136 && n.text.find("開店します") != std::string::npos);
        opened = opened || (n.day == 150 && n.text.find("開店しました") != std::string::npos);
    }
    CHECK(announced);
    CHECK(opened);
    CHECK(observations(*g).causes[149].causes.at("comp.open[c06]") == 0.0);
    CHECK(observations(*g).causes[150].causes.at("comp.open[c06]") == 1.0);
    Causes closed = observations(*g).causes[150].causes;
    closed["comp.open[c06]"] = 0.0;
    const Coefs coefs{{"eff_comp_price_attr", -2.0}};
    CHECK(expectedVisits(data, coefs, observations(*g).causes[150].causes, "young_single", "station", 1)
          < expectedVisits(data, coefs, closed, "young_single", "station", 1));
    // G (bug list B25, m3-rivals B2): 「なぜ？」 of the customers on the opening day shows the opening as a part of its own, and
    // a lowering one, instead of leaving it in 「その他」.
    const WhyResult why = explainCustomers(data, beliefs(*g), observations(*g), 150);
    REQUIRE(why.available);
    bool openingPart = false;
    for (const WhyPart& part : why.parts) openingPart = openingPart || (part.effectId == "comp.open" && part.logContribution < 0.0);
    CHECK(openingPart);
}

// R (tasks/m3-close): a store that closes is open the day before its closeDay and not from it on; the day's causes say so,
// and our visitors come back from it. A closeDay not after openDay is a data problem.
TEST_CASE("testRivalClosing") {
    const GameData& data = competeData();
    const CompetitorDef* c04 = nullptr;
    for (const CompetitorDef& k : data.competitors) if (k.id == "c04") c04 = &k;
    REQUIRE(c04 != nullptr);
    REQUIRE(c04->closeDay == 300);
    CHECK(rivalOpen(*c04, 299));
    CHECK_FALSE(rivalOpen(*c04, 300));
    CHECK_FALSE(rivalOpen(*c04, 400));
    WorldState before, after;
    before.day = 299;
    after.day = 300;
    const Causes open = dayCauses(data, before, Weather{}), closed = dayCauses(data, after, Weather{});
    CHECK(open.at("comp.open[c04]") == 1.0);
    CHECK(closed.at("comp.open[c04]") == 0.0);
    // c04 is nearest to the station: our station visitors rise when it closes (the other causes are kept as they were).
    Causes same = open;
    same["comp.open[c04]"] = 0.0;
    const Coefs coefs;
    CHECK(expectedVisits(data, coefs, same, "young_single", "station", 1) > expectedVisits(data, coefs, open, "young_single", "station", 1));

    GameData broken = data;
    for (CompetitorDef& k : broken.competitors) if (k.id == "c04") k.closeDay = 0;
    bool problem = false;
    for (const std::string& p : validateGameData(broken)) problem = problem || p == "competitor \"c04\": closeDay must come after openDay";
    CHECK(problem);
}
