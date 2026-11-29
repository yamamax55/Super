#include "vendor/doctest/doctest.h"

#include <algorithm>
#include <filesystem>

#include "sim/autoplay.h"
#include "sim/public.h"
#include "test_paths.h"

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
    for (const auto& h : observations(*g).hints) revealed.push_back(h.effectId);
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

// S (tasks/m2): a causal game saved with a running experiment, hints and an adopted estimate resumes to the same state.
TEST_CASE("testCausalSaveResume") {
    const GameData& data = causalData();
    auto g = newGame(data, 13, GameMode::Causal);
    ExperimentPlan first;
    first.productId = data.products.front().id;
    first.testPrice = static_cast<long long>(data.products.front().basePrice * 0.8);
    first.days = 8;   // k = 3 (intercept, treatment, one covariate): at least k + 5 = 8 days
    first.covariates = {"cal.weekend"};
    REQUIRE(startExperiment(*g, first).accepted);
    CHECK(startExperiment(*g, first).error == CommandError::Locked);   // one at a time
    CHECK(setPrice(*g, first.productId, data.products.front().basePrice).error == CommandError::Locked);
    for (int i = 0; i < 9; ++i) morningAndDay(*g, 13);
    REQUIRE(experimentFinished(*g, "exp1"));
    adoptEstimate(*g, "exp1");
    ExperimentPlan second = first;
    second.productId = data.products[1].id;
    second.testPrice = static_cast<long long>(data.products[1].basePrice * 1.2);
    second.days = 14;
    REQUIRE(startExperiment(*g, second).accepted);
    for (int i = 0; i < 3; ++i) morningAndDay(*g, 13);
    std::string error;
    const std::string file = causalTemp("causal.json");
    REQUIRE(saveGame(*g, file, error));
    auto b = loadGame(data, file, error);
    REQUIRE_MESSAGE(b, error);
    CHECK(gameMode(*b) == GameMode::Causal);
    CHECK(stateHash(*b) == stateHash(*g));
    for (int i = 0; i < 15; ++i) { morningAndDay(*g, 13); morningAndDay(*b, 13); }
    CHECK(stateHash(*b) == stateHash(*g));
    CHECK(adoptedEvidence(*b).size() == adoptedEvidence(*g).size());
}
