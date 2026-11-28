#include "vendor/doctest/doctest.h"
#include <array>
#include <cmath>
#include <map>
#include <string>
#include "belief/beliefs.h"
#include "belief/why.h"
#include "model/effects.h"
#include "observe/obs_log.h"

namespace {

constexpr double kTol = 1e-9;   // "exactly": the tolerance of the sums of the parts

sm::EffectDef makeEffect(const std::string& id, const std::string& target, const std::string& source,
                         const std::string& form, const std::string& label) {
    sm::EffectDef e;
    e.id = id;
    e.target = target;
    e.source = source;
    e.form = form;
    e.label = label;
    return e;
}

// One segment in one district, one category with two products, and two effects: the rain on the visits (the priors of the
// table are 0: only the beliefs carry coefficients) and the price tag on the choice of the product.
sm::GameData makeData() {
    sm::SegmentDef segment;
    segment.id = "f1";
    segment.baseVisit[0] = -4.0;
    segment.baseVisit[1] = -4.5;
    segment.baseVisit[2] = -5.0;
    segment.baseCategory = {{"c_1", -1.0}};
    sm::DistrictDef district;
    district.id = "d_1";
    district.households = {{"f1", 200.0}};
    sm::CategoryDef category;
    category.id = "c_1";
    category.u0 = 0.5;
    sm::ProductDef cabbage;
    cabbage.id = "u_001";
    cabbage.category = "c_1";
    cabbage.baseUtility = 1.0;
    cabbage.unitsPerBuyer = 1.3;
    sm::ProductDef onion;
    onion.id = "u_002";
    onion.category = "c_1";
    onion.baseUtility = 0.5;
    onion.unitsPerBuyer = 2.0;
    sm::GameData data;
    data.products = {cabbage, onion};
    data.categories = {category};
    data.segments = {segment};
    data.districts = {district};
    data.effects = {makeEffect("eff_price_util", "utility", "price.ratio[p]", "log", "A high price tag puts the product off"),
                    makeEffect("eff_rain_visit", "visit_rate", "weather.rain", "linear", "Rain keeps customers away")};
    data.store.baseAttraction = 1.0;
    data.store.outsideAttraction = 0.5;
    return data;
}

sm::Beliefs makeBeliefs() {
    sm::Beliefs beliefs;
    beliefs.rows = {sm::BeliefRow{"eff_price_util", -1.5, 0.5}, sm::BeliefRow{"eff_rain_visit", -0.3, 0.1}};
    return beliefs;
}

sm::DaySummary daySummary(int day, const std::array<int, 3>& customers) {
    sm::DaySummary s;
    s.day = day;
    s.customers = customers;
    return s;
}

// The causes of a day: the rain and the price tags (u_002's stays at the base price).
sm::DayCauses dayCauses(int day, double rain, double priceOfCabbage) {
    const sm::Causes causes = {{"weather.rain", rain}, {"price.ratio[u_001]", priceOfCabbage}, {"price.ratio[u_002]", 1.0}};
    return sm::DayCauses{day, causes};
}

sm::ProductDay productDay(int day, const std::string& productId, const std::array<int, 3>& sold) {
    sm::ProductDay p;
    p.day = day;
    p.productId = productId;
    p.sold = sold;
    return p;
}

// Three days. Day 1 brings the rain and a price tag 25% up for u_001; day 2 has the same causes as day 1.
sm::ObsLog makeLog() {
    sm::ObsLog log;
    log.days = {daySummary(0, {100, 150, 80}), daySummary(1, {70, 100, 60}), daySummary(2, {90, 110, 70})};
    log.causes = {dayCauses(0, 0.0, 1.0), dayCauses(1, 1.0, 1.25), dayCauses(2, 1.0, 1.25)};
    log.products = {productDay(0, "u_001", {30, 40, 20}), productDay(0, "u_002", {10, 12, 8}),
                    productDay(1, "u_001", {10, 15, 8}),  productDay(1, "u_002", {6, 8, 5}),
                    productDay(2, "u_001", {9, 14, 7}),   productDay(2, "u_002", {6, 8, 5})};
    return log;
}

double partsSum(const sm::WhyResult& why) {
    double sum = 0.0;
    for (const sm::WhyPart& part : why.parts) sum += part.logContribution;
    return sum;
}

}  // namespace

// R: the parts of 「なぜ？」 and 「その他」 make ln(now/previous) exactly, for the customers and for one product's units; the
// same causes on both days leave the whole change to 「その他」; without the previous day, or with a zero value, there is no
// answer. GameData, Beliefs and ObsLog are built by hand.
TEST_CASE("testWhyResidualSums") {
    const sm::GameData data = makeData();
    const sm::Beliefs beliefs = makeBeliefs();
    const sm::ObsLog log = makeLog();

    // Day 1 against day 0: the rain is the only cause of the customers that changed. It moves the log visit rate by the
    // believed coefficient (the visitors are multiplied by exp(-0.3)), whatever the households, the hours or the bands.
    const sm::WhyResult customers = sm::explainCustomers(data, beliefs, log, 1);
    REQUIRE(customers.available);
    CHECK(customers.previous == 330);
    CHECK(customers.now == 230);
    REQUIRE(customers.parts.size() == 1u);
    CHECK(customers.parts[0].effectId == "eff_rain_visit");
    CHECK(customers.parts[0].label == "Rain keeps customers away");
    CHECK(customers.parts[0].logContribution == doctest::Approx(-0.3).epsilon(1e-12));
    CHECK(partsSum(customers) + customers.logOther == doctest::Approx(std::log(230.0 / 330.0)).epsilon(kTol));

    // u_001: the price tag (25% up, which lowers its share) and then the rain, in effect id order. The rain still moves the
    // visits by exp(-0.3) once the price tag is in its day's place.
    const sm::WhyResult units = sm::explainProductUnits(data, beliefs, log, 1, "u_001");
    REQUIRE(units.available);
    CHECK(units.previous == 90);
    CHECK(units.now == 33);
    REQUIRE(units.parts.size() == 2u);
    CHECK(units.parts[0].effectId == "eff_price_util");
    CHECK(units.parts[0].label == "A high price tag puts the product off");
    CHECK(units.parts[0].logContribution < 0.0);
    CHECK(units.parts[1].effectId == "eff_rain_visit");
    CHECK(units.parts[1].logContribution == doctest::Approx(-0.3).epsilon(1e-12));
    CHECK(partsSum(units) + units.logOther == doctest::Approx(std::log(33.0 / 90.0)).epsilon(kTol));

    // u_002: its own price tag did not move, but u_001's rose, so the price effect moves buyers to u_002 (a positive part), and
    // the rain has its part (the effect is swapped as a whole: every product's price tag in the category, tests G of tasks/mvp).
    const sm::WhyResult onion = sm::explainProductUnits(data, beliefs, log, 1, "u_002");
    REQUIRE(onion.available);
    CHECK(onion.previous == 30);
    CHECK(onion.now == 19);
    REQUIRE(onion.parts.size() == 2u);
    CHECK(onion.parts[0].effectId == "eff_price_util");
    CHECK(onion.parts[0].logContribution > 0.0);
    CHECK(onion.parts[1].effectId == "eff_rain_visit");
    CHECK(partsSum(onion) + onion.logOther == doctest::Approx(std::log(19.0 / 30.0)).epsilon(kTol));

    // Day 2 against day 1: the causes are the same, so no effect has a part and the whole change is 「その他」.
    const sm::WhyResult sameCustomers = sm::explainCustomers(data, beliefs, log, 2);
    REQUIRE(sameCustomers.available);
    CHECK(sameCustomers.parts.empty());
    CHECK(sameCustomers.logOther == doctest::Approx(std::log(270.0 / 230.0)).epsilon(kTol));
    const sm::WhyResult sameUnits = sm::explainProductUnits(data, beliefs, log, 2, "u_001");
    REQUIRE(sameUnits.available);
    CHECK(sameUnits.parts.empty());
    CHECK(sameUnits.logOther == doctest::Approx(std::log(30.0 / 33.0)).epsilon(kTol));

    // Without the previous day there is no answer: the first day, a day that is not recorded, a previous day without its
    // causes, or without its summary. The day after the gap can still be explained.
    CHECK_FALSE(sm::explainCustomers(data, beliefs, log, 0).available);
    CHECK_FALSE(sm::explainProductUnits(data, beliefs, log, 0, "u_001").available);
    CHECK_FALSE(sm::explainCustomers(data, beliefs, log, 5).available);
    CHECK_FALSE(sm::explainProductUnits(data, beliefs, log, 5, "u_001").available);
    CHECK_FALSE(sm::explainProductUnits(data, beliefs, log, 1, "u_999").available);   // no such product
    sm::ObsLog withoutCauses = log;
    withoutCauses.causes.erase(withoutCauses.causes.begin());   // day 0's
    CHECK_FALSE(sm::explainCustomers(data, beliefs, withoutCauses, 1).available);
    CHECK_FALSE(sm::explainProductUnits(data, beliefs, withoutCauses, 1, "u_001").available);
    CHECK(sm::explainCustomers(data, beliefs, withoutCauses, 2).available);
    sm::ObsLog withoutSummary = log;
    withoutSummary.days.erase(withoutSummary.days.begin());      // day 0's
    CHECK_FALSE(sm::explainCustomers(data, beliefs, withoutSummary, 1).available);
    CHECK_FALSE(sm::explainProductUnits(data, beliefs, withoutSummary, 1, "u_001").available);

    // A zero value has no ratio: u_001 sold nothing on day 1, and on day 2 its previous day is that zero. The answer says so
    // and holds no parts.
    sm::ObsLog withZero = log;
    withZero.products[2].sold = {0, 0, 0};
    const sm::WhyResult nothing = sm::explainProductUnits(data, beliefs, withZero, 1, "u_001");
    CHECK_FALSE(nothing.available);
    CHECK(nothing.previous == 90);
    CHECK(nothing.now == 0);
    CHECK(nothing.parts.empty());
    CHECK(nothing.logOther == 0.0);
    CHECK_FALSE(sm::explainProductUnits(data, beliefs, withZero, 2, "u_001").available);
    withZero.days[1].customers = {0, 0, 0};
    CHECK_FALSE(sm::explainCustomers(data, beliefs, withZero, 1).available);
    CHECK_FALSE(sm::explainCustomers(data, beliefs, withZero, 2).available);
}

// G (tasks/mvp/checks.md, frequency 6 x severity 3 = 18): two effects reading the same cause each get their own part. Before the
// fix the first effect in id order took the change of both and the second one showed 0.
TEST_CASE("testWhySharedCauseSplitsPerEffect") {
    sm::GameData data = makeData();
    data.effects = {makeEffect("eff_a_rain_cat", "category_rate", "weather.rain", "linear", "Rain sells the category"),
                    makeEffect("eff_rain_visit", "visit_rate", "weather.rain", "linear", "Rain keeps customers away")};
    sm::Beliefs beliefs;
    beliefs.rows = {sm::BeliefRow{"eff_a_rain_cat", 0.4, 0.1}, sm::BeliefRow{"eff_rain_visit", -0.3, 0.1}};
    sm::ObsLog log;
    log.days = {daySummary(0, {40, 60, 50}), daySummary(1, {35, 55, 45})};
    log.causes = {dayCauses(0, 0.0, 1.0), dayCauses(1, 1.0, 1.0)};
    log.products = {productDay(0, "u_001", {5, 6, 7}), productDay(1, "u_001", {7, 8, 9})};
    const sm::WhyResult why = sm::explainProductUnits(data, beliefs, log, 1, "u_001");
    REQUIRE(why.available);
    REQUIRE(why.parts.size() == 2);
    std::map<std::string, double> byId;
    for (const auto& p : why.parts) byId[p.effectId] = p.logContribution;
    CHECK(byId["eff_a_rain_cat"] == doctest::Approx(0.4).epsilon(1e-9));
    CHECK(byId["eff_rain_visit"] == doctest::Approx(-0.3).epsilon(1e-9));
}
