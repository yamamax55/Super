#include "vendor/doctest/doctest.h"
#include <cmath>
#include <map>
#include <string>
#include "model/demand.h"
#include "model/effects.h"

namespace {

constexpr double kTol = 1e-12;   // relative tolerance of the hand-computed values

sm::EffectDef makeEffect(const std::string& id, const std::string& target, const std::string& source,
                         const std::string& form) {
    sm::EffectDef e;
    e.id = id;
    e.target = target;
    e.source = source;
    e.form = form;
    return e;
}

}  // namespace

// R: the four effect forms against a table of hand-computed values (the threshold exactly on its line included), the "*"
// and empty scopes, and the "[p]" / "[c]" replacement in the source name. GameData is built by hand.
TEST_CASE("testEffectForms") {
    struct Row {
        const char* form;
        double x, ref, scale, line, expected;   // the coefficient is 2 in every row
    };
    const Row rows[] = {
        {"linear", 0.5, 1.0, 1.0, 0.0, 1.0},                  // 2 * 0.5
        {"linear", 0.0, 1.0, 1.0, 0.0, 0.0},
        {"linear", -1.25, 1.0, 1.0, 0.0, -2.5},
        {"log", 2.0, 2.0, 1.0, 0.0, 0.0},                     // on the reference
        {"log", 1.0, 2.0, 1.0, 0.0, -1.3862943611198906},     // 2 * ln(1 / 2)
        {"log", 8.0, 2.0, 1.0, 0.0, 2.772588722239781},       // 2 * ln(8 / 2)
        {"log", 0.0, 2.0, 1.0, 0.0, -29.017315477048439},     // x is clamped to 1e-6: 2 * ln(5e-7)
        {"log", -3.0, 2.0, 1.0, 0.0, -29.017315477048439},    // the same clamp below 0
        {"saturate", 0.0, 1.0, 2.0, 0.0, 0.0},
        {"saturate", 2.0, 1.0, 2.0, 0.0, 1.2642411176571153},  // 2 * (1 - exp(-1))
        {"saturate", 4.0, 1.0, 2.0, 0.0, 1.7293294335267746},  // 2 * (1 - exp(-2))
        {"threshold", 1.5, 1.0, 1.0, 2.0, 0.0},               // below the line
        {"threshold", 2.0, 1.0, 1.0, 2.0, 2.0},               // exactly on the line: x >= line
        {"threshold", 7.0, 1.0, 1.0, 2.0, 2.0},
        {"cubic", 3.0, 1.0, 1.0, 0.0, 0.0},                   // an unknown form adds 0
    };
    for (const Row& row : rows) {
        sm::EffectDef e = makeEffect("e", "utility", "x", row.form);
        e.ref = row.ref;
        e.scale = row.scale;
        e.line = row.line;
        CHECK(doctest::Approx(row.expected).epsilon(kTol) == sm::effectValue(e, 2.0, row.x));
    }
    // The threshold on its line is the coefficient itself.
    sm::EffectDef threshold = makeEffect("e", "utility", "x", "threshold");
    threshold.line = 2.0;
    CHECK(sm::effectValue(threshold, 2.0, 2.0) == 2.0);

    // scope: the empty scope and "*" cover every argument, the empty ones included; a listed scope covers its values only.
    sm::EffectDef all = makeEffect("e", "utility", "x", "linear");      // no scope at all
    sm::EffectDef star = makeEffect("e", "utility", "x", "linear");
    star.scopeSegments = {"*"};
    star.scopeCategories = {"*"};
    star.scopeBands = {"*"};
    sm::EffectDef listed = makeEffect("e", "utility", "x", "linear");
    listed.scopeSegments = {"f2"};
    listed.scopeCategories = {"c_1"};
    listed.scopeBands = {"1"};
    CHECK(sm::effectInScope(all, "f1", "c_9", 2));
    CHECK(sm::effectInScope(star, "f1", "c_9", 2));
    CHECK(sm::effectInScope(all, "", "", -1));
    CHECK(sm::effectInScope(star, "", "", -1));
    CHECK(sm::effectInScope(listed, "f2", "c_1", 1));
    CHECK_FALSE(sm::effectInScope(listed, "f1", "c_1", 1));
    CHECK_FALSE(sm::effectInScope(listed, "f2", "c_2", 1));
    CHECK_FALSE(sm::effectInScope(listed, "f2", "c_1", 0));
    // An empty argument matches the "all" scopes only.
    CHECK_FALSE(sm::effectInScope(listed, "", "c_1", 1));
    CHECK_FALSE(sm::effectInScope(listed, "f2", "", 1));
    CHECK_FALSE(sm::effectInScope(listed, "f2", "c_1", -1));

    // sourceKey: "[p]" and "[c]" are replaced, the rest stays.
    sm::EffectDef price = makeEffect("eff_price_util", "utility", "price.ratio[p]", "linear");
    sm::EffectDef season = makeEffect("eff_season_cat", "category_rate", "cal.month_season[c]", "linear");
    sm::EffectDef rain = makeEffect("eff_rain_visit", "visit_rate", "weather.rain", "linear");
    CHECK(sm::sourceKey(price, "u_002", "c_1") == "price.ratio[u_002]");
    CHECK(sm::sourceKey(season, "", "c_noodle") == "cal.month_season[c_noodle]");
    CHECK(sm::sourceKey(rain, "u_002", "c_1") == "weather.rain");
    // "[d]" is the district of a visit (tasks/m1-flyer); without one it is left empty, as "[p]" and "[c]" are.
    sm::EffectDef flyer = makeEffect("eff_flyer_visit", "visit_rate", "flyer.reach[d]", "linear");
    CHECK(sm::sourceKey(flyer, "", "", "d_east") == "flyer.reach[d_east]");
    CHECK(sm::sourceKey(flyer, "", "") == "flyer.reach[]");
    sm::GameData reach;
    reach.effects = {flyer};
    const sm::Coefs flyerCoef = {{"eff_flyer_visit", 0.25}};
    const sm::Causes reached = {{"flyer.reach[d_east]", 1.0}};
    CHECK(sm::targetSum(reach, flyerCoef, reached, "visit_rate", "f1", "", "", 0, "d_east") == 0.25);
    CHECK(sm::targetSum(reach, flyerCoef, reached, "visit_rate", "f1", "", "", 0, "d_west") == 0.0);

    // targetSum: the effects of the target in scope only; a missing coefficient or a missing cause is 0.
    sm::GameData data;
    data.effects = {price, rain};
    const sm::Coefs coefs = {{"eff_price_util", -2.0}, {"eff_rain_visit", -0.5}};
    const sm::Causes causes = {{"price.ratio[u_002]", 1.5}, {"weather.rain", 1.0}};
    CHECK(sm::targetSum(data, coefs, causes, "utility", "f1", "c_1", "u_002", -1) == -3.0);
    CHECK(sm::targetSum(data, coefs, causes, "utility", "f1", "c_1", "u_001", -1) == 0.0);   // no cause for u_001
    CHECK(sm::targetSum(data, coefs, causes, "visit_rate", "f1", "", "", 0) == -0.5);
    CHECK(sm::targetSum(data, coefs, causes, "store_attraction", "f1", "", "", -1) == 0.0);   // no such effect
    // The scope keeps a listed effect out of the calls it does not cover.
    rain.scopeBands = {"0"};
    data.effects = {price, rain};
    CHECK(sm::targetSum(data, coefs, causes, "visit_rate", "f1", "", "", 0) == -0.5);
    CHECK(sm::targetSum(data, coefs, causes, "visit_rate", "f1", "", "", 1) == 0.0);
    // A coefficient that is not there adds 0.
    const sm::Coefs none = {{"eff_rain_visit", -0.5}};
    CHECK(sm::targetSum(data, none, causes, "utility", "f1", "c_1", "u_002", -1) == 0.0);

    // G (B1, 3 x 2 = 6): an effect with segmentScale "priceSens" is multiplied by the segment's priceSens; the other effects and
    // a segment not listed are not.
    const double plain = sm::targetSum(data, coefs, causes, "utility", "f1", "c_1", "u_002", -1);
    REQUIRE(plain != 0.0);
    sm::SegmentDef keen;
    keen.id = "f1";
    keen.priceSens = 1.5;
    data.segments = {keen};
    data.effects[0].segmentScale = "priceSens";
    CHECK(sm::targetSum(data, coefs, causes, "utility", "f1", "c_1", "u_002", -1) == doctest::Approx(1.5 * plain).epsilon(kTol));
    CHECK(sm::targetSum(data, coefs, causes, "utility", "f9", "c_1", "u_002", -1) == doctest::Approx(plain).epsilon(kTol));
    CHECK(sm::targetSum(data, coefs, causes, "visit_rate", "f1", "", "", 0) == -0.5);
}

// R: with "do not buy", the products on the shelf make 1; a product out of stock gets 0 and the rest grows; a shelf with
// nothing on it gives all 0; a band of length 0 brings no visitors. GameData is built by hand.
TEST_CASE("testProductSharesStockout") {
    sm::SegmentDef seg;
    seg.id = "f1";
    seg.baseVisit[0] = -4.0;
    seg.baseVisit[1] = -4.0;
    seg.baseVisit[2] = -4.0;
    sm::CategoryDef cat;
    cat.id = "c_1";
    cat.u0 = 0.5;   // the utility of "do not buy"
    sm::ProductDef first;
    first.id = "u_001";
    first.category = "c_1";
    first.baseUtility = 1.0;
    sm::ProductDef second;
    second.id = "u_002";
    second.category = "c_1";
    second.baseUtility = 2.0;
    sm::ProductDef third;
    third.id = "u_003";
    third.category = "c_1";   // utility 0
    sm::ProductDef otherCategory;
    otherCategory.id = "u_100";
    otherCategory.category = "c_2";
    otherCategory.baseUtility = 9.0;
    sm::DistrictDef town;
    town.id = "d_1";
    town.households = {{"f1", 120.0}};
    sm::GameData data;
    data.products = {first, second, third, otherCategory};
    data.categories = {cat};
    data.segments = {seg};
    data.districts = {town};
    data.effects = {makeEffect("eff_flyer_util", "utility", "flyer.item[p]", "linear")};
    data.store.baseAttraction = 1.0;
    data.store.outsideAttraction = 0.5;
    const sm::Coefs coefs = {{"eff_flyer_util", 0.5}};
    const sm::Causes causes = {{"flyer.item[u_002]", 1.0}};   // u_002 is on the flyer: utility 2.5

    // The three products on the shelf: their shares and "do not buy" make 1. u_100 is of another category and stays out.
    const std::map<std::string, bool> all = {{"u_001", true}, {"u_002", true}, {"u_003", true}};
    const auto shares = sm::productShares(data, coefs, causes, "f1", "c_1", all);
    REQUIRE(shares.size() == 3u);
    CHECK(shares.count("u_100") == 0u);
    const double sum = shares.at("u_001") + shares.at("u_002") + shares.at("u_003");
    const double denom = std::exp(0.5) + std::exp(1.0) + std::exp(2.5) + std::exp(0.0);
    const double buyNothing = std::exp(0.5) / denom;
    CHECK(sum + buyNothing == doctest::Approx(1.0).epsilon(kTol));
    CHECK(shares.at("u_003") == doctest::Approx(std::exp(0.0) / denom).epsilon(kTol));
    CHECK(shares.at("u_002") > shares.at("u_001"));
    CHECK(shares.at("u_001") > shares.at("u_003"));
    CHECK(shares.at("u_003") > 0.0);

    // u_002 out of stock: it gets 0, the sum of the other two grows (each of them grows), and with "do not buy" they still
    // make 1.
    const std::map<std::string, bool> one = {{"u_001", true}, {"u_002", false}, {"u_003", true}};
    const auto sharesOne = sm::productShares(data, coefs, causes, "f1", "c_1", one);
    REQUIRE(sharesOne.size() == 3u);
    CHECK(sharesOne.at("u_002") == 0.0);
    const double sumOne = sharesOne.at("u_001") + sharesOne.at("u_003");
    CHECK(sumOne > shares.at("u_001") + shares.at("u_003"));
    CHECK(sharesOne.at("u_001") > shares.at("u_001"));
    CHECK(sharesOne.at("u_003") > shares.at("u_003"));
    const double buyNothingOne = std::exp(0.5) / (std::exp(0.5) + std::exp(1.0) + std::exp(0.0));
    CHECK(sumOne + buyNothingOne == doctest::Approx(1.0).epsilon(kTol));

    // Nothing on the shelf: every product gets 0 ("do not buy" takes it all).
    const std::map<std::string, bool> none = {{"u_001", false}, {"u_002", false}, {"u_003", false}};
    const auto sharesNone = sm::productShares(data, coefs, causes, "f1", "c_1", none);
    REQUIRE(sharesNone.size() == 3u);
    for (const auto& item : sharesNone) {
        CHECK(item.second == 0.0);
    }

    // A product without an entry is not on the shelf either.
    const std::map<std::string, bool> noEntry = {{"u_001", true}, {"u_002", true}};
    const auto sharesNoEntry = sm::productShares(data, coefs, causes, "f1", "c_1", noEntry);
    REQUIRE(sharesNoEntry.size() == 3u);
    CHECK(sharesNoEntry.at("u_003") == 0.0);
    CHECK(sharesNoEntry.at("u_001") > shares.at("u_001"));

    // A band of length 0 brings no visitors: with the store opening at 12:00 the morning is empty, the afternoon is not.
    data.store.openMinute = 12 * 60;
    CHECK(sm::expectedVisits(data, coefs, causes, "f1", "d_1", 0) == 0.0);
    CHECK(sm::expectedVisits(data, coefs, causes, "f1", "d_1", 1) > 0.0);
    // With the store closing at 17:00 the evening is empty.
    data.store.closeMinute = 17 * 60;
    CHECK(sm::expectedVisits(data, coefs, causes, "f1", "d_1", 2) == 0.0);
    // No households of the segment in the district, or no such district: no visitors.
    CHECK(sm::expectedVisits(data, coefs, causes, "f2", "d_1", 1) == 0.0);
    CHECK(sm::expectedVisits(data, coefs, causes, "f1", "d_9", 1) == 0.0);
}
