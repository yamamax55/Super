// The competitors in the choice of store (tasks/m3-compete): the start share as before them, and the share their price moves
// take, more in the districts near them.
#include "vendor/doctest/doctest.h"

#include <cmath>
#include <string>

#include "model/demand.h"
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
    REQUIRE(data.competitors.size() == 5u);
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
