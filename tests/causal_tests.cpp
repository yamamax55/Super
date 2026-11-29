#include "vendor/doctest/doctest.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <filesystem>

#include "sim/autoplay.h"
#include "sim/public.h"
#include "test_paths.h"
#include "world/hidden.h"

using namespace sm;

namespace {
const GameData& causalData() {
    static DataResult loaded = loadGameData(test::assetsDir());
    REQUIRE_MESSAGE(loaded.ok(), (loaded.problems.empty() ? std::string() : loaded.problems.front()));
    return loaded.data;
}
std::string causalTemp(const char* name) {
    const auto dir = std::filesystem::path(test::repoDir()) / "work" / "tests-tmp";
    std::filesystem::create_directories(dir);
    return (dir / name).string();
}
void morningAndDay(Game& g, std::uint64_t seed) {
    autoMorning(g, false, seed);
    inquire(g);
    advance(g, AdvanceMode::OneDay);
}
}  // namespace

// E (tasks/m2): over the construction's window the hidden causes never reach the observations, and only the effects the hints
// revealed join the beliefs. In the basic mode nothing hidden happens and every causal command is Locked.
TEST_CASE("testHiddenNeverObserved") {
    const GameData& data = causalData();
    auto g = newGame(data, 9, GameMode::Causal);
    for (int i = 0; i < 75; ++i) morningAndDay(*g, 9);
    for (const auto& c : observations(*g).causes)
        for (const auto& [key, value] : c.causes) CHECK(key.rfind("hidden.", 0) == std::string::npos);
    std::vector<std::string> revealed;
    std::vector<std::string> eventProblems;
    const auto events = loadHiddenEvents(test::assetsDir(), eventProblems);
    for (const auto& h : observations(*g).hints) {
        revealed.push_back(h.effectId);
        // M2 review P1: a hint comes only while its event is on, the same rule for real and decoy events.
        const auto active = activeHiddenEffects(events, 9, h.day);
        CHECK(std::find(active.begin(), active.end(), h.effectId) != active.end());
    }
    for (const auto& row : beliefs(*g).rows) {
        const EffectDef* e = nullptr;
        for (const auto& d : data.effects) if (d.id == row.effectId) e = &d;
        REQUIRE(e);
        if (!e->observable) CHECK(std::find(revealed.begin(), revealed.end(), row.effectId) != revealed.end());
    }
    auto basic = newGame(data, 9, GameMode::Basic);
    CHECK(inquire(*basic).error == CommandError::Locked);
    ExperimentPlan plan;
    plan.productId = data.products.front().id;
    plan.testPrice = data.products.front().basePrice + 10;
    CHECK(startExperiment(*basic, plan).error == CommandError::Locked);
    CHECK(observations(*basic).hints.empty());
}

// S (tasks/m2; M2 review P1): a causal game saved inside the construction's window (days 40..70) with a hint, a finished and
// adopted experiment and a running one resumes to the same state, the same beliefs (made again from the hints and the adopted
// estimates) and the same experiment result, also after the window ends.
TEST_CASE("testCausalSaveResume") {
    const GameData& data = causalData();
    auto g = newGame(data, 13, GameMode::Causal);
    for (int i = 0; i < 30; ++i) morningAndDay(*g, 13);
    ExperimentPlan first;
    first.productId = data.products.front().id;
    first.testPrice = static_cast<long long>(data.products.front().basePrice * 0.8);
    first.days = 10;
    first.covariates = {"cal.weekend"};
    REQUIRE(startExperiment(*g, first).accepted);
    CHECK(startExperiment(*g, first).error == CommandError::Locked);   // one at a time
    for (int i = 0; i < 11; ++i) morningAndDay(*g, 13);
    REQUIRE(experimentFinished(*g, "exp1"));
    REQUIRE(adoptEstimate(*g, "exp1").accepted);   // the beliefs are made again from an adopted estimate (re-review P1)
    ExperimentPlan second = first;
    second.productId = data.products[1].id;
    second.testPrice = static_cast<long long>(data.products[1].basePrice * 1.2);
    second.days = 14;
    REQUIRE(startExperiment(*g, second).accepted);
    for (int i = 0; i < 4; ++i) morningAndDay(*g, 13);
    REQUIRE(visibleStore(*g).day >= 40);
    REQUIRE_FALSE(observations(*g).hints.empty());   // ... and from a hint
    std::string error;
    const std::string file = causalTemp("causal.json");
    REQUIRE(saveGame(*g, file, error));
    auto b = loadGame(data, file, error);
    REQUIRE_MESSAGE(b, error);
    CHECK(gameMode(*b) == GameMode::Causal);
    CHECK(stateHash(*b) == stateHash(*g));
    const auto sameBeliefs = [](const Beliefs& x, const Beliefs& y) {
        if (x.rows.size() != y.rows.size()) return false;
        for (size_t i = 0; i < x.rows.size(); ++i)
            if (x.rows[i].effectId != y.rows[i].effectId || x.rows[i].mean != y.rows[i].mean || x.rows[i].sd != y.rows[i].sd ||
                x.rows[i].evidence != y.rows[i].evidence) return false;
        return true;
    };
    CHECK(sameBeliefs(beliefs(*b), beliefs(*g)));
    const ExperimentResult ra = experimentResult(*g, "exp1"), rb = experimentResult(*b, "exp1");
    CHECK(ra.ok == rb.ok);
    CHECK(ra.tau == rb.tau);
    CHECK(ra.se == rb.se);
    for (int i = 0; i < 35; ++i) { morningAndDay(*g, 13); morningAndDay(*b, 13); }   // past the window's end
    CHECK(stateHash(*b) == stateHash(*g));
    CHECK(sameBeliefs(beliefs(*b), beliefs(*g)));

    // Saved again before the parking decoy's window (days 120..150): its true coefficient of 0 is set again on loading, else
    // the sales of the resumed game differ inside the window (re-review P1).
    for (int i = 0; i < 100 && visibleStore(*g).day < 118; ++i) morningAndDay(*g, 13);
    REQUIRE(visibleStore(*g).day == 118);
    REQUIRE(saveGame(*g, file, error));
    auto c = loadGame(data, file, error);
    REQUIRE_MESSAGE(c, error);
    for (int i = 0; i < 34; ++i) { morningAndDay(*g, 13); morningAndDay(*c, 13); }
    REQUIRE(visibleStore(*g).day > 150);   // both games went through the parking decoy's window (days 120..150), m1-sweep B5
    CHECK(stateHash(*c) == stateHash(*g));
}

// R (tasks/m2 boundaries; independent review P1): the causal commands' limits in one table, and G for the price coming back after
// an experiment (review P1, 5 x 5 = 25): a price set on the morning after the last day is kept, and a second experiment on the
// same product starts from the price before the first one.
TEST_CASE("testCausalCommandBoundaries") {
    const GameData& data = causalData();
    auto g = newGame(data, 17, GameMode::Causal);
    const ProductDef& p = data.products.front();
    CHECK(inquire(*g).accepted);
    CHECK(inquire(*g).error == CommandError::Locked);   // once a morning
    struct Row { long long testPrice; int days; std::vector<std::string> covariates; CommandError expected; };
    const long long low = static_cast<long long>(std::ceil(p.basePrice * data.store.minPriceRatio));
    const long long high = static_cast<long long>(std::floor(p.basePrice * data.store.maxPriceRatio));
    const Row rows[] = {
        {low - 1, 14, {}, CommandError::BadValue},          // below 0.3 x
        {high + 1, 14, {}, CommandError::BadValue},         // above 3 x
        {p.basePrice, 14, {}, CommandError::BadValue},      // the same as the price tag
        {low, 6, {}, CommandError::BadValue},               // fewer than 7 days
        {low, 57, {}, CommandError::BadValue},              // more than 56 days
        {low, 9, {"weather.rain", "weather.temp", "cal.weekend", "cal.payday"}, CommandError::BadValue},   // k + 5 = 11
    };
    for (const Row& r : rows) {
        ExperimentPlan plan;
        plan.productId = p.id;
        plan.testPrice = r.testPrice;
        plan.days = r.days;
        plan.covariates = r.covariates;
        CHECK(startExperiment(*g, plan).error == r.expected);
    }
    ExperimentPlan plan;
    plan.productId = p.id;
    plan.testPrice = high;   // exactly 3 x passes
    plan.days = 7;
    REQUIRE(startExperiment(*g, plan).accepted);
    // G (m1-sweep B10): the flyer's price would overwrite the experiment's. A product under a running experiment does not go
    // on a flyer, and a product on a flyer gets no experiment.
    const FlyerPlan onP{{FlyerItem{p.id, p.basePrice}}, {data.districts.front().id}};
    CHECK(setFlyer(*g, onP).error == CommandError::Locked);
    CHECK(setPrice(*g, data.products[1].id, data.products[1].basePrice + 1).accepted);   // another product is free
    CHECK(adoptEstimate(*g, "exp1").error == CommandError::Locked);                     // not finished
    for (int i = 0; i < 7; ++i) { autoMorning(*g, false, 17); advance(*g, AdvanceMode::OneDay); }
    REQUIRE(experimentFinished(*g, "exp1"));
    REQUIRE(setFlyer(*g, onP).accepted);                        // the flyer passes once the experiment is over ...
    CHECK(startExperiment(*g, plan).error == CommandError::Locked);   // ... but the product on it gets no experiment
    REQUIRE(setFlyer(*g, FlyerPlan{}).accepted);                // none for next week: the rest runs without a flyer
    CHECK(visibleStore(*g).prices.at(p.id) == p.basePrice);   // back to the price before the experiment
    const ExperimentResult result = experimentResult(*g, "exp1");
    if (result.ok) {
        CHECK(adoptEstimate(*g, "exp1").accepted);
        CHECK(adoptEstimate(*g, "exp1").error == CommandError::Locked);   // once
    }
    // G: the morning after the last day, a price set by hand survives the next day.
    REQUIRE(setPrice(*g, p.id, p.basePrice + 7).accepted);
    advance(*g, AdvanceMode::OneDay);
    CHECK(visibleStore(*g).prices.at(p.id) == p.basePrice + 7);
    ExperimentPlan second = plan;
    second.testPrice = low;
    REQUIRE(startExperiment(*g, second).accepted);
    CHECK(experiments(*g).back().basePrice == p.basePrice + 7);

    // G (m1-sweep review P2, 2 x 3 = 6): this week's flyer, not only next week's, keeps its product out of an experiment.
    auto f = newGame(data, 17, GameMode::Causal);
    REQUIRE(setFlyer(*f, onP).accepted);
    for (int i = 0; i < 8 && visibleStore(*f).flyerNow.startDay < 0; ++i) { autoMorning(*f, false, 17); advance(*f, AdvanceMode::OneDay); }
    REQUIRE(visibleStore(*f).flyerNow.startDay == visibleStore(*f).day);
    CHECK(startExperiment(*f, plan).error == CommandError::Locked);
}

// E (independent review P2): a broken events.json is reported for the causal mode instead of silently giving no hidden events.
TEST_CASE("testCausalDataProblems") {
    GameData data = causalData();
    CHECK(causalDataProblems(data).empty());
    const auto dir = std::filesystem::path(test::repoDir()) / "work" / "tests-tmp" / "broken-events";
    std::filesystem::create_directories(dir);
    { std::ofstream out(dir / "events.json"); out << "{\"events\": [ {\"id\": \"x\" "; }
    data.assetsDir = dir.string();
    CHECK_FALSE(causalDataProblems(data).empty());
    // A row that does not match the effects' table (re-review P2): one problem each.
    const char* const rows[] = {
        R"({"id":"m","source":"hidden.construction","effectId":"eff_none","from":1,"to":2})",            // no such effect
        R"({"id":"m","source":"hidden.parking","effectId":"eff_construction_visit","from":1,"to":2})",   // another source
        R"({"id":"m","source":"weather.rain","effectId":"eff_rain_visit","from":1,"to":2})",            // observable (and not hidden.)
    };
    for (const char* bad : rows) {
        { std::ofstream out(dir / "events.json"); out << "{\"events\": [" << bad << "]}"; }
        CHECK_FALSE_MESSAGE(causalDataProblems(data).empty(), bad);
    }
    { std::ofstream out(dir / "events.json");
      out << R"({"events": [{"id":"a","source":"hidden.construction","effectId":"eff_construction_visit","from":1,"to":2},)"
          << R"({"id":"b","source":"hidden.construction","effectId":"eff_construction_visit","from":5,"to":6,"decoy":true}]})"; }
    CHECK(causalDataProblems(data).size() == 1u);   // the same effect both real and a decoy
}
