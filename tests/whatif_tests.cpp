#include "vendor/doctest/doctest.h"
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include "belief/beliefs.h"
#include "belief/expectation.h"
#include "belief/whatif.h"
#include "core/competitors.h"
#include "core/game_data.h"
#include "model/effects.h"
#include "observe/obs_log.h"
#include "test_paths.h"

namespace {

constexpr double kTol = 1e-12;   // "the same": below what the order of the sums can move (the values compared are of the order of 1)

// The same value (absolute tolerance).
bool near(double a, double b) { return std::fabs(a - b) <= kTol; }

bool sameIds(const std::vector<std::string>& a, const std::vector<std::string>& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

// ---- The beliefs (testBeliefUpdateOrderFree) ----

sm::EffectDef effect(const std::string& id, double priorMean, double priorSd, bool observable) {
    sm::EffectDef e;
    e.id = id;
    e.target = "visit_rate";
    e.source = "weather.rain";
    e.form = "linear";
    e.priorMean = priorMean;
    e.priorSd = priorSd;
    e.observable = observable;
    return e;
}

// Three effects everybody has seen (the last one has a prior without spread) and two hidden ones, in id order.
sm::GameData makeData() {
    sm::GameData data;
    data.effects = {effect("eff_a", 1.0, 0.5, true), effect("eff_b", -2.0, 0.25, true), effect("eff_h1", 0.8, 0.4, false),
                    effect("eff_h2", 0.0, 0.3, false), effect("eff_z", 3.0, 0.0, true)};
    return data;
}

sm::Evidence estimate(const std::string& id, const std::string& effectId, double b, double se) {
    return sm::Evidence{id, effectId, b, se};
}

const sm::BeliefRow* rowOf(const sm::Beliefs& beliefs, const std::string& effectId) {
    for (const sm::BeliefRow& row : beliefs.rows) {
        if (row.effectId == effectId) return &row;
    }
    return nullptr;
}

std::vector<std::string> idsOf(const sm::Beliefs& beliefs) {
    std::vector<std::string> ids;
    for (const sm::BeliefRow& row : beliefs.rows) ids.push_back(row.effectId);
    return ids;
}

bool sameRow(const sm::BeliefRow& a, const sm::BeliefRow& b) {
    return a.effectId == b.effectId && a.evidence == b.evidence && near(a.mean, b.mean) && near(a.sd, b.sd);
}

// The row holds the normal-normal update of the prior (mean0, sd0) by the estimates (b, se) of the list, in its order:
// prec = 1/sd0^2 + sum 1/se^2, mean = (mean0/sd0^2 + sum b/se^2) / prec, sd = 1 / sqrt(prec). The row counts the estimates.
void checkUpdate(const sm::BeliefRow& row, double mean0, double sd0, const std::vector<std::pair<double, double>>& estimates) {
    double prec = 1.0 / (sd0 * sd0);
    double weighted = mean0 / (sd0 * sd0);
    for (const auto& est : estimates) {
        prec += 1.0 / (est.second * est.second);
        weighted += est.first / (est.second * est.second);
    }
    CHECK(near(row.mean, weighted / prec));
    CHECK(near(row.sd, 1.0 / std::sqrt(prec)));
    CHECK(row.evidence == static_cast<int>(estimates.size()));
}

// ---- The what-if (testWhatIfDeterministic) ----

// One observed day, built by hand: no rain, 20 degrees, a weekday that is not a payday, every product at its base price, a
// neutral price image and a shown reputation of three stars.
sm::ObsLog oneDayLog(const sm::GameData& data, int day, double rain) {
    sm::ObsLog log;
    sm::DayCauses causes;
    causes.day = day;
    causes.causes = {{"cal.payday", 0.0}, {"cal.weekend", 0.0}, {"price.image", 1.0}, {"rep.level", 0.6}, {"weather.rain", rain},
                     {"weather.temp", 20.0}};
    for (const sm::ProductDef& p : data.products) causes.causes["price.ratio[" + p.id + "]"] = 1.0;
    log.causes.push_back(causes);
    return log;
}

bool sameBand(const sm::Band3& a, const sm::Band3& b) { return a.p10 == b.p10 && a.p50 == b.p50 && a.p90 == b.p90; }

bool sameResult(const sm::WhatIfResult& a, const sm::WhatIfResult& b) {
    return a.available == b.available && sameBand(a.unitsNow, b.unitsNow) && sameBand(a.unitsNew, b.unitsNew)
           && sameBand(a.revenueNew, b.revenueNew) && sameBand(a.marginNew, b.marginNew)
           && sameBand(a.marginDiff, b.marginDiff);
}

// 10% <= 50% <= 90%.
bool ordered(const sm::Band3& b) { return b.p10 <= b.p50 && b.p50 <= b.p90; }

// p10 = p50 = p90.
bool closed(const sm::Band3& b) { return sameBand(b, sm::Band3{b.p50, b.p50, b.p50}); }

}  // namespace

// R (docs/detail-observation-belief.md section 7): taking estimates in does not depend on the order they come in, and taking
// none in leaves the priors; estimates with se <= 0, or for an effect that is not in the picture, are ignored, and a prior
// without spread is not moved; a hidden effect that a hint revealed joins the picture once. GameData is built by hand.
TEST_CASE("testBeliefUpdateOrderFree") {
    const sm::GameData data = makeData();
    const std::vector<std::string> visible = {"eff_a", "eff_b", "eff_z"};
    const sm::Evidence a = estimate("exp/e02", "eff_a", 2.0, 0.5);
    const sm::Evidence b = estimate("exp/e01", "eff_a", -1.0, 0.25);

    // Nothing taken in: the priors of the effects everybody has seen, as initialBeliefs gives them.
    const sm::Beliefs priors = sm::initialBeliefs(data);
    const sm::Beliefs none = sm::beliefsFrom(data, {}, {});
    REQUIRE(none.rows.size() == 3u);
    CHECK(sameIds(idsOf(none), visible));
    for (std::size_t i = 0; i < none.rows.size(); ++i) CHECK(sameRow(none.rows[i], priors.rows[i]));

    // A then B, and B then A: the same beliefs, each the update of the prior by both estimates.
    const sm::Beliefs ab = sm::beliefsFrom(data, {}, {a, b});
    const sm::Beliefs ba = sm::beliefsFrom(data, {}, {b, a});
    REQUIRE(ab.rows.size() == 3u);
    REQUIRE(ba.rows.size() == 3u);
    for (std::size_t i = 0; i < ab.rows.size(); ++i) CHECK(sameRow(ab.rows[i], ba.rows[i]));
    REQUIRE(rowOf(ab, "eff_a") != nullptr);
    REQUIRE(rowOf(ba, "eff_a") != nullptr);
    checkUpdate(*rowOf(ab, "eff_a"), 1.0, 0.5, {{2.0, 0.5}, {-1.0, 0.25}});
    checkUpdate(*rowOf(ba, "eff_a"), 1.0, 0.5, {{2.0, 0.5}, {-1.0, 0.25}});
    // Each estimate counts once: A alone is another answer.
    const sm::Beliefs onlyA = sm::beliefsFrom(data, {}, {a});
    REQUIRE(rowOf(onlyA, "eff_a") != nullptr);
    checkUpdate(*rowOf(onlyA, "eff_a"), 1.0, 0.5, {{2.0, 0.5}});
    CHECK_FALSE(near(rowOf(onlyA, "eff_a")->mean, rowOf(ab, "eff_a")->mean));
    // Leaving both out again is the prior again, exactly.
    const sm::Beliefs out = sm::beliefsFrom(data, {}, {});
    REQUIRE(rowOf(out, "eff_a") != nullptr);
    CHECK(sameRow(*rowOf(out, "eff_a"), *rowOf(priors, "eff_a")));
    CHECK(rowOf(out, "eff_a")->mean == 1.0);
    CHECK(rowOf(out, "eff_a")->sd == 0.5);
    CHECK(rowOf(out, "eff_a")->evidence == 0);

    // The values above sum exactly, so they cannot tell the order of the sums. These can: a huge estimate cancels the prior
    // and a tiny one is lost when it is summed first (the sums in the two orders differ by 3e-8 once divided). Summed in id
    // order, the two ways of passing the estimates give the same beliefs.
    sm::GameData wide = makeData();
    wide.effects[0].priorMean = 1e10;
    wide.effects[0].priorSd = 1.0;
    const sm::Evidence tiny = estimate("exp/e02", "eff_a", 1e-7, 1.0);
    const sm::Evidence huge = estimate("exp/e01", "eff_a", -1e10, 1.0);
    const double priorTerm = 1e10 / (1.0 * 1.0), tinyTerm = 1e-7 / (1.0 * 1.0), hugeTerm = -1e10 / (1.0 * 1.0);
    CHECK(std::fabs(((priorTerm + tinyTerm) + hugeTerm) / 3.0 - ((priorTerm + hugeTerm) + tinyTerm) / 3.0) > kTol);
    const sm::Beliefs wideAB = sm::beliefsFrom(wide, {}, {tiny, huge});
    const sm::Beliefs wideBA = sm::beliefsFrom(wide, {}, {huge, tiny});
    REQUIRE(rowOf(wideAB, "eff_a") != nullptr);
    REQUIRE(rowOf(wideBA, "eff_a") != nullptr);
    CHECK(sameRow(*rowOf(wideAB, "eff_a"), *rowOf(wideBA, "eff_a")));

    // An estimate without spread, or with a negative one, is ignored: the row stays at its prior and counts nothing.
    const sm::Beliefs noSpread = sm::beliefsFrom(data, {}, {estimate("x1", "eff_a", 100.0, 0.0), estimate("x2", "eff_a", -100.0, -0.5)});
    REQUIRE(rowOf(noSpread, "eff_a") != nullptr);
    CHECK(sameRow(*rowOf(noSpread, "eff_a"), *rowOf(priors, "eff_a")));
    CHECK(rowOf(noSpread, "eff_a")->evidence == 0);

    // So is an estimate of an effect that is not in the picture (a hidden one that no hint revealed, an unknown one), and the
    // row whose prior has no spread is not moved.
    const sm::Beliefs nowhere = sm::beliefsFrom(data, {}, {estimate("x3", "eff_h2", 5.0, 0.1), estimate("x4", "eff_none", 5.0, 0.1),
                                                           estimate("x5", "eff_z", 5.0, 0.1)});
    CHECK(sameIds(idsOf(nowhere), visible));
    for (std::size_t i = 0; i < nowhere.rows.size(); ++i) CHECK(sameRow(nowhere.rows[i], priors.rows[i]));

    // A hidden effect that a hint revealed joins the picture with its prior, in effect id order, whatever the order and the
    // repeats of the hints. An effect that is already in the picture is not added twice; an unknown id adds nothing.
    const sm::Beliefs revealed = sm::beliefsFrom(data, {"eff_h2", "eff_h1", "eff_h1", "eff_a", "eff_none"}, {});
    CHECK(sameIds(idsOf(revealed), std::vector<std::string>{"eff_a", "eff_b", "eff_h1", "eff_h2", "eff_z"}));
    REQUIRE(rowOf(revealed, "eff_h1") != nullptr);
    REQUIRE(rowOf(revealed, "eff_h2") != nullptr);
    REQUIRE(rowOf(revealed, "eff_a") != nullptr);
    CHECK(sameRow(*rowOf(revealed, "eff_h1"), sm::BeliefRow{"eff_h1", 0.8, 0.4}));
    CHECK(sameRow(*rowOf(revealed, "eff_h2"), sm::BeliefRow{"eff_h2", 0.0, 0.3}));
    CHECK(sameRow(*rowOf(revealed, "eff_a"), *rowOf(priors, "eff_a")));
    CHECK(sameIds(idsOf(sm::beliefsFrom(data, {"eff_h1", "eff_h2"}, {})), idsOf(revealed)));
    // An estimate of a revealed effect is taken in like any other.
    const sm::Beliefs hinted = sm::beliefsFrom(data, {"eff_h1"}, {estimate("x6", "eff_h1", 0.0, 0.4)});
    REQUIRE(rowOf(hinted, "eff_h1") != nullptr);
    checkUpdate(*rowOf(hinted, "eff_h1"), 0.8, 0.4, {{0.0, 0.4}});
}

// D (docs/detail-observation-belief.md section 7): the what-if of a price change gives the same 10/50/90% values for the same
// arguments (the real data, a log built by hand), and the two prices see the same coefficient sets; a higher price sells less;
// without an observed day, or for an unknown product, there is no answer.
TEST_CASE("testWhatIfDeterministic") {
    const sm::DataResult loaded = sm::loadGameData(sm::test::assetsDir());
    REQUIRE(loaded.ok());
    const sm::GameData& data = loaded.data;
    REQUIRE_FALSE(data.products.empty());
    const sm::Beliefs beliefs = sm::initialBeliefs(data);
    const std::string productId = data.products.front().id;   // product id order
    const long long basePrice = data.products.front().basePrice;
    const std::uint64_t seed = 20261129u;
    const sm::ObsLog log = oneDayLog(data, 3, 0.0);

    const sm::WhatIfResult up = sm::whatIfPrice(data, beliefs, log, seed, productId, basePrice, basePrice * 2);
    REQUIRE(up.available);

    // The same arguments: the same answer, every value.
    CHECK(sameResult(sm::whatIfPrice(data, beliefs, log, seed, productId, basePrice, basePrice * 2), up));

    // The latest day's causes are the ones read, whatever its number and whatever came before it.
    const sm::ObsLog older = oneDayLog(data, 2, 1.0);     // a rainy day
    const sm::ObsLog latest = oneDayLog(data, 9, 0.0);    // the same causes as the log above, another day number
    sm::ObsLog twoDays = older;
    twoDays.causes.push_back(latest.causes.front());
    CHECK(sameResult(sm::whatIfPrice(data, beliefs, twoDays, seed, productId, basePrice, basePrice * 2), up));
    CHECK(sameResult(sm::whatIfPrice(data, beliefs, latest, seed, productId, basePrice, basePrice * 2), up));
    CHECK_FALSE(sameResult(sm::whatIfPrice(data, beliefs, older, seed, productId, basePrice, basePrice * 2), up));

    // G (m1-assort review, 10 x 2 = 20): the products off the shelf take no share. A neighbour off the shelf: the product sells
    // more; the product itself off the shelf: it sells nothing.
    const std::string neighbour = data.products[1].id;
    REQUIRE(data.products[1].category == data.products.front().category);
    const sm::WhatIfResult fewer = sm::whatIfPrice(data, beliefs, log, seed, productId, basePrice, basePrice * 2, {neighbour});
    CHECK(fewer.unitsNow.p50 > up.unitsNow.p50);
    CHECK(sm::whatIfPrice(data, beliefs, log, seed, productId, basePrice, basePrice * 2, {productId}).unitsNow.p90 == 0.0);

    // G (m3-rivals review, 3 x 2 = 6): this week's competitors replace the latest day's. A sale on the product's category at
    // the nearest stores' biggest one sells less; the same week without a sale is the latest day's answer.
    std::map<std::string, sm::RivalView> rivals;
    for (const sm::CompetitorDef& k : data.competitors) rivals[k.id] = sm::RivalView{sm::startIndexPermille(k), "", k.openDay <= 0};
    CHECK(sameResult(sm::whatIfPrice(data, beliefs, log, seed, productId, basePrice, basePrice * 2, {}, rivals), up));
    rivals.at("c01").saleCategory = data.products.front().category;
    const sm::WhatIfResult onSale = sm::whatIfPrice(data, beliefs, log, seed, productId, basePrice, basePrice * 2, {}, rivals);
    CHECK(onSale.unitsNow.p50 < up.unitsNow.p50);

    // A price twice as high sells less at every band (the prior of the price effect is negative, so every set sells less); a
    // price half as high sells more. The bands are in order.
    CHECK(up.unitsNew.p10 < up.unitsNow.p10);
    CHECK(up.unitsNew.p50 < up.unitsNow.p50);
    CHECK(up.unitsNew.p90 < up.unitsNow.p90);
    const sm::WhatIfResult down = sm::whatIfPrice(data, beliefs, log, seed, productId, basePrice, basePrice / 2);
    CHECK(down.unitsNew.p10 > down.unitsNow.p10);
    CHECK(down.unitsNew.p50 > down.unitsNow.p50);
    CHECK(down.unitsNew.p90 > down.unitsNow.p90);
    CHECK(ordered(up.unitsNow));
    CHECK(ordered(up.unitsNew));
    CHECK(ordered(up.revenueNew));
    CHECK(ordered(up.marginNew));
    CHECK(ordered(up.marginDiff));

    // The same price on both sides: the sets see the same causes, so the units are the same and the gross margin does not move.
    const sm::WhatIfResult same = sm::whatIfPrice(data, beliefs, log, seed, productId, basePrice, basePrice);
    CHECK(sameBand(same.unitsNew, same.unitsNow));
    CHECK(same.marginDiff.p10 == 0.0);
    CHECK(same.marginDiff.p50 == 0.0);
    CHECK(same.marginDiff.p90 == 0.0);

    // Beliefs without spread: every set is the same one, the mean coefficients', so the bands close onto 7 days of the
    // expectation formula. With the priors' spread the bands are apart.
    sm::Beliefs sure = beliefs;
    for (sm::BeliefRow& row : sure.rows) row.sd = 0.0;
    const sm::WhatIfResult certain = sm::whatIfPrice(data, sure, log, seed, productId, basePrice, basePrice * 2);
    REQUIRE(certain.available);
    const double expectedNow =
        sm::expectedProductUnits(data, sm::believedCoefs(sure), log.causes.front().causes, productId) * 7.0;
    CHECK(near(certain.unitsNow.p10, expectedNow));
    CHECK(closed(certain.unitsNow));
    CHECK(closed(certain.unitsNew));
    CHECK(closed(certain.revenueNew));
    CHECK(closed(certain.marginNew));
    CHECK(closed(certain.marginDiff));
    CHECK(up.unitsNow.p10 < up.unitsNow.p90);

    // Without an observed day, or for a product that does not exist: no answer.
    CHECK_FALSE(sm::whatIfPrice(data, beliefs, sm::ObsLog{}, seed, productId, basePrice, basePrice * 2).available);
    CHECK_FALSE(sm::whatIfPrice(data, beliefs, log, seed, "u_none", basePrice, basePrice * 2).available);
}
