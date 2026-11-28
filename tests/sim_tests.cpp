#include "vendor/doctest/doctest.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>

#include "belief/why.h"
#include "sim/autoplay.h"
#include "sim/public.h"
#include "test_paths.h"

using namespace sm;

namespace {
const GameData& realData() {
    static DataResult loaded = loadGameData(test::assetsDir());
    REQUIRE_MESSAGE(loaded.ok(), (loaded.problems.empty() ? std::string() : loaded.problems.front()));
    return loaded.data;
}
void playDays(Game& g, int days, std::uint64_t seed) {
    for (int i = 0; i < days && !visibleStore(g).gameOver; ++i) {
        autoMorning(g, true, seed);
        advance(g, AdvanceMode::OneDay);
    }
}
std::string tempFile(const char* name) {
    const auto dir = std::filesystem::path(test::repoDir()) / "work" / "tests-tmp";
    std::filesystem::create_directories(dir);
    return (dir / name).string();
}
}  // namespace

// D: the same seed and the same commands give the same state; whole weeks at once equal day by day.
TEST_CASE("testAdvanceSameSeedSameHash") {
    const GameData& data = realData();
    auto a = newGame(data, 7), b = newGame(data, 7), c = newGame(data, 8);
    playDays(*a, 20, 7);
    playDays(*b, 20, 7);
    playDays(*c, 20, 7);
    CHECK(stateHash(*a) == stateHash(*b));
    CHECK(stateHash(*a) != stateHash(*c));
    auto d = newGame(data, 9), e = newGame(data, 9);
    int days = 0;
    while (days < 14) days += advance(*e, AdvanceMode::ToWeekEnd);
    for (int i = 0; i < days; ++i) advance(*d, AdvanceMode::OneDay);
    CHECK(visibleStore(*d).day == visibleStore(*e).day);
    CHECK(stateHash(*d) == stateHash(*e));
}

// S: save after 20 days, load, play 10 more: the same as 30 days without the save.
TEST_CASE("testSaveResumeSameAsContinuous") {
    const GameData& data = realData();
    auto a = newGame(data, 11);
    playDays(*a, 20, 11);
    placeOrder(*a, data.products.front().id, 60);   // an order still on its way at the save
    std::string error;
    const std::string file = tempFile("resume.json");
    REQUIRE(saveGame(*a, file, error));
    auto b = loadGame(data, file, error);
    REQUIRE_MESSAGE(b, error);
    CHECK(stateHash(*a) == stateHash(*b));
    playDays(*a, 10, 11);
    playDays(*b, 10, 11);
    CHECK(stateHash(*a) == stateHash(*b));

    // A changed fingerprint and a broken body are refused, and the file is left as it was.
    GameData other = data;
    other.rulesFingerprint = "0000000000000000";
    CHECK_FALSE(loadGame(other, file, error));
    std::string text;
    { std::ifstream in(file); text.assign(std::istreambuf_iterator<char>(in), {}); }
    const auto at = text.find("\"cash\":");
    REQUIRE(at != std::string::npos);
    std::string broken = text;
    broken.insert(at + 7, "1");
    const std::string brokenFile = tempFile("broken.json");
    { std::ofstream out(brokenFile); out << broken; }
    CHECK_FALSE(loadGame(data, brokenFile, error));
    std::string after;
    { std::ifstream in(brokenFile); after.assign(std::istreambuf_iterator<char>(in), {}); }
    CHECK(after == broken);
}

// R: the commands' checks (docs/detail-world-model.md section 4.7, docs/detail-ui.md U0).
TEST_CASE("testOrderValidation") {
    const GameData& data = realData();
    auto g = newGame(data, 3);
    const ProductDef& p = data.products.front();
    const SupplierDef* s = data.supplier(p.supplier);
    REQUIRE(s);
    struct Row { int qty; CommandError expected; };
    const Row rows[] = {{0, CommandError::BadValue}, {-1, CommandError::BadValue}, {s->minQty, CommandError::None}};
    for (const Row& r : rows) CHECK(placeOrder(*g, p.id, r.qty).error == r.expected);
    if (s->minQty > 1) {
        CHECK(placeOrder(*g, p.id, s->minQty - 1).error == CommandError::TooSmall);
        CHECK(placeOrder(*g, p.id, s->minQty + 1).error == CommandError::BadValue);
    }
    CHECK(placeOrder(*g, p.id, s->minQty * 1000000).error == CommandError::NoMoney);
    // The cash exactly enough (review P2): spend down to one more order of exactly the rest, then one unit more is refused.
    {
        // Spend all but the last whole order, so the cash left is at least one order and less than two: the last order is
        // accepted and the next one is refused. (The expected value is computed before the call: C++ does not order the
        // operands of ==, and MSVC evaluated the cash after the order.)
        auto h = newGame(data, 3);
        const Yen unit = static_cast<Yen>(std::llround(p.basePrice * p.costRate)) * s->minQty;
        const int orders = static_cast<int>(visibleStore(*h).cash / unit);
        REQUIRE(orders >= 2);
        CHECK(placeOrder(*h, p.id, s->minQty * (orders - 1)).accepted);
        const Yen left = visibleStore(*h).cash;
        REQUIRE(left >= unit);
        REQUIRE(left < 2 * unit);
        CHECK(placeOrder(*h, p.id, s->minQty).accepted);
        CHECK(placeOrder(*h, p.id, s->minQty).error == CommandError::NoMoney);
    }
    // Made in the store (lead 0): on the shelf at once.
    for (const auto& q : data.products) {
        const SupplierDef* own = data.supplier(q.supplier);
        if (!own || own->leadDays != 0) continue;
        const int before = visibleStore(*g).stock.at(q.id);
        REQUIRE(placeOrder(*g, q.id, own->minQty).accepted);
        CHECK(visibleStore(*g).stock.at(q.id) == before + own->minQty);
        break;
    }
    CHECK(placeOrder(*g, "u_999", 1).error == CommandError::Unknown);
    CHECK(setPrice(*g, p.id, 0).error == CommandError::BadValue);
    const Yen lowest = static_cast<Yen>(std::ceil(p.basePrice * data.store.minPriceRatio));
    CHECK(setPrice(*g, p.id, lowest).accepted);
    CHECK(setPrice(*g, p.id, lowest - 1).error == CommandError::BadValue);
    CHECK(setPrice(*g, p.id, p.basePrice * 3).error == CommandError::None);
    CHECK(setPrice(*g, p.id, p.basePrice * 3 + 1).error == CommandError::BadValue);
    CHECK(setPrice(*g, p.id, p.basePrice).accepted);
}

// E (the information wall, AGENTS.md section 1): a hidden effect never reaches the beliefs, the observations hold no hidden cause,
// and the 「なぜ？」 of the same observations does not depend on the world's true coefficients (here: two seeds).
TEST_CASE("testBeliefIgnoresTrueParams") {
    GameData data = realData();
    EffectDef hidden;
    hidden.id = "eff_zz_hidden";
    hidden.target = "visit_rate";
    hidden.source = "hidden.construction";
    hidden.form = "linear";
    hidden.priorMean = -0.25;
    hidden.priorSd = 0.08;
    hidden.observable = false;
    hidden.label = "工事";
    data.effects.push_back(hidden);
    const Beliefs initial = initialBeliefs(data);
    for (const auto& row : initial.rows) CHECK(row.effectId != "eff_zz_hidden");

    auto a = newGame(data, 21);
    playDays(*a, 5, 21);
    for (const auto& c : observations(*a).causes) {
        for (const auto& [key, value] : c.causes) CHECK(key.rfind("hidden.", 0) == std::string::npos);
        // Review P1 (tasks/mvp/checks.md M13): the reputation is observed as the five stars only, never the inner value.
        const auto rep = c.causes.find("rep.level");
        REQUIRE(rep != c.causes.end());
        const double stars = rep->second * 5.0;
        CHECK(stars == doctest::Approx(std::round(stars)));
    }
    // Two worlds whose true coefficients differ only in the hidden effect (which nothing observable feeds) give the same
    // observations and the same 「なぜ？」 (with an observation path from the truth, the logs would differ).
    GameData other = data;
    other.effects.back().priorMean = 2.5;
    auto c = newGame(other, 21);
    playDays(*c, 5, 21);
    CHECK(stateHash(*a) != 0);
    REQUIRE(observations(*c).days.size() == observations(*a).days.size());
    for (size_t i = 0; i < observations(*a).days.size(); ++i)
        CHECK(observations(*c).days[i].revenue == observations(*a).days[i].revenue);

    // The same ObsLog explained under the beliefs: the result is a function of (data, beliefs, observations) only, so a game
    // with other true coefficients (another seed) changes nothing when the observations are the same.
    auto b = newGame(data, 22);
    const ObsLog& log = observations(*a);
    const WhyResult first = explainCustomers(data, beliefs(*a), log, 4);
    const WhyResult second = explainCustomers(data, beliefs(*b), log, 4);
    REQUIRE(first.available);
    CHECK(first.parts.size() == second.parts.size());
    CHECK(first.logOther == second.logOther);
}
