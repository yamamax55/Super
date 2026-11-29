#include "vendor/doctest/doctest.h"

#include <cmath>
#include <functional>
#include <cstdio>
#include <filesystem>
#include <fstream>

#include "belief/why.h"
#include "core/rng.h"
#include "vendor/json.hpp"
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
    REQUIRE(setMarkdown(*a, "vegetable", 30).accepted);   // a markdown kept over the save (tasks/m1-markdown)
    const ProductDef& onSale = data.products[data.products.size() - 2];   // the last product starts off the shelf (m1-assort)
    REQUIRE(setFlyer(*a, FlyerPlan{{FlyerItem{onSale.id, onSale.basePrice}},
                                   {data.districts.back().id}}).accepted);   // paid on day 4 (m1-books save review P1)
    playDays(*a, 30, 11);   // past day 29, the last day of April: its rent is on record
    // A day without stocking staff in the morning leaves shelf gaps, which the save carries to the next morning
    // (tasks/m1-staff-ui; save review P1: the gaps must not be empty at the save).
    REQUIRE(setStockers(*a, 0, 0).accepted);
    playDays(*a, 1, 11);
    REQUIRE_FALSE(visibleStore(*a).shelfGaps.empty());
    placeOrder(*a, data.products.front().id, 60);   // an order still on its way at the save
    REQUIRE(setBusinessHours(*a, 10 * 60, 20 * 60).accepted);   // hours and registers other than the start (tasks/m1-staff)
    REQUIRE(setRegisters(*a, 2, 1).accepted);
    REQUIRE(setStockers(*a, 1, 1).accepted);
    REQUIRE(setFlyer(*a, FlyerPlan{{FlyerItem{data.products.front().id, data.products.front().basePrice - 10}},
                                   {data.districts.front().id}}).accepted);   // next week's flyer (tasks/m1-flyer)
    REQUIRE(setShelved(*a, "u_002", false).accepted);   // an assortment other than the start (tasks/m1-assort); u_001 is on the flyer
    REQUIRE(setShelved(*a, "u_008", true).accepted);
    // Units sold at the markdown are on record at the save (markdown review P1: a column of 0 only would not test them).
    bool markedDown = false;
    for (const ProductDay& row : observations(*a).products) markedDown = markedDown || row.markdownSold > 0;
    REQUIRE(markedDown);
    // The parts of the costs on record at the save are not all 0 (m1-books save review P1: zeros would not test their order).
    bool rentOnRecord = false, flyerOnRecord = false;
    for (const DaySummary& day : observations(*a).days) {
        rentOnRecord = rentOnRecord || day.rent > 0;
        flyerOnRecord = flyerOnRecord || day.flyer > 0;
    }
    REQUIRE(rentOnRecord);
    REQUIRE(flyerOnRecord);
    std::string error;
    const std::string file = tempFile("resume.json");
    REQUIRE(saveGame(*a, file, error));
    auto b = loadGame(data, file, error);
    REQUIRE_MESSAGE(b, error);
    CHECK(stateHash(*a) == stateHash(*b));
    CHECK(visibleStore(*b).openMinute == 10 * 60);
    CHECK(visibleStore(*b).registers[2] == 1);
    CHECK(visibleStore(*b).stockers[1] == 1);
    CHECK(visibleStore(*b).markdown.at("vegetable") == 30);
    CHECK(visibleStore(*b).flyerNext.items.size() == 1u);
    CHECK(visibleStore(*b).offShelf.count("u_002") == 1);
    // The competitors' week at the save (tasks/m3-rivals): a sale is running, so the state is not the start one.
    REQUIRE_FALSE(visibleStore(*a).rivals.at("c01").saleCategory.empty());
    CHECK(visibleStore(*b).rivals.at("c01").saleCategory == visibleStore(*a).rivals.at("c01").saleCategory);
    CHECK(visibleStore(*b).offShelf.count("u_008") == 0);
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
    // Two inner reputations in the same star band are observed as the same value, and the band edges change the stars
    // (with the inner value observed, the reputation effect's true coefficient could be read back: review P1, M13).
    struct Row { int innerA, innerB; bool same; };
    const Row rows[] = {{400, 599, true}, {399, 400, false}, {0, 199, true}, {800, 1000, true}, {799, 800, false}};
    for (const Row& r : rows)
        CHECK((reputationShown(r.innerA / 1000.0) == reputationShown(r.innerB / 1000.0)) == r.same);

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

namespace {
// Rewrites a saved body with f and stores it with a recomputed stateHash, so only the reader's own checks can refuse it.
std::string rewrittenSave(const std::string& file, const std::function<void(nlohmann::json&)>& f, const char* name) {
    std::ifstream in(file);
    nlohmann::json j = nlohmann::json::parse(std::string(std::istreambuf_iterator<char>(in), {}));
    j.erase("stateHash");
    f(j);
    char hash[17];
    std::snprintf(hash, sizeof hash, "%016llx", static_cast<unsigned long long>(fnv1a64(j.dump())));
    j["stateHash"] = hash;
    const std::string out = tempFile(name);
    std::ofstream(out) << j.dump();
    return out;
}
}  // namespace

// S (re-review P1): a save made on the day the cash ran out resumes to the same state; a rewritten save with an order whose
// day has passed, a day out of step, or the old save version is refused.
TEST_CASE("testSaveRejectsMismatch") {
    GameData data = realData();
    data.store.startCash = 200000;   // runs out within days
    auto g = newGame(data, 5);
    for (int i = 0; i < 60 && !visibleStore(*g).gameOver; ++i) advance(*g, AdvanceMode::OneDay);
    REQUIRE(visibleStore(*g).gameOver);
    std::string error;
    const std::string file = tempFile("over.json");
    REQUIRE(saveGame(*g, file, error));
    auto back = loadGame(data, file, error);
    REQUIRE_MESSAGE(back, error);
    CHECK(stateHash(*back) == stateHash(*g));

    auto h = newGame(data, 6);
    advance(*h, AdvanceMode::OneDay);   // a day on record, for the books' row below
    placeOrder(*h, data.products.front().id, data.supplier(data.products.front().supplier)->minQty);
    const std::string good = tempFile("good.json");
    REQUIRE(saveGame(*h, good, error));
    REQUIRE(loadGame(data, good, error));
    struct Bad { const char* name; std::function<void(nlohmann::json&)> edit; };
    const Bad bad[] = {
        {"past-order.json", [](nlohmann::json& j) { j["orders"][0][4] = -1; }},
        {"unknown-order.json", [](nlohmann::json& j) { j["orders"][0][1] = "u_999"; }},
        {"day-skew.json", [](nlohmann::json& j) { j["today"]["day"] = 7; }},
        {"old-version.json", [](nlohmann::json& j) { j["saveVersion"] = 1; }},
        // m1-staff reviews P2 (1 x 8 = 8): more registers than the staff is refused before the search over the counts.
        {"huge-registers.json", [](nlohmann::json& j) { j["world"]["registers"] = {1000000000, 0, 1000000000}; }},
        {"odd-hours.json", [](nlohmann::json& j) { j["world"]["openMinute"] = 545; }},
        // tasks/m1-books: the parts of a day's costs must add up to its costs.
        {"cost-parts.json", [](nlohmann::json& j) { j["obs"]["days"][0][13] = j["obs"]["days"][0][13].get<long long>() + 1; }},
        // m1-books save review P1 (1 x 8 = 8): a row cut short is refused, not read past its end.
        {"short-row.json", [](nlohmann::json& j) { auto& row = j["obs"]["days"][0]; row.erase(row.begin() + 13, row.end()); }},
        // m1-sweep B6: a negative count, an unknown category and a gap outside 0..1 in the saved staff's placement.
        {"stockers-negative.json", [](nlohmann::json& j) { j["world"]["stockers"] = {-1, 0, 0}; }},
        {"gap-unknown.json", [](nlohmann::json& j) { j["world"]["shelfGapPrev"] = {{"no_such", 0.5}}; }},
        {"gap-range.json", [](nlohmann::json& j) { j["world"]["shelfGapPrev"] = {{"vegetable", 1.5}}; }},
        // m1-sweep B15: the end's mark must agree with the cash and the closed months (this save: cash above 0, no month closed).
        {"end-flag.json", [](nlohmann::json& j) { j["world"]["gameOver"] = true; }},
        {"cash-without-end.json", [](nlohmann::json& j) { j["world"]["cash"] = -1; }},   // the other way: below 0 without the end
        // m1-sweep B17: the guidance's marks must be as many as the data's cards, and its closed mark a boolean.
        {"guide-length.json", [](nlohmann::json& j) { j["guide"].push_back(false); }},
        {"guide-type.json", [](nlohmann::json& j) { j["guideClosed"] = 1; }},
        // tasks/m1-assort: the products off the shelf must be known, and no category may hold more than its slots (8 on 7).
        {"shelf-unknown.json", [](nlohmann::json& j) { j["world"]["offShelf"].push_back("u_999"); }},
        {"shelf-over.json", [](nlohmann::json& j) { j["world"]["offShelf"] = nlohmann::json::array(); }},
        // tasks/m3-rivals: the competitors' states must be the data's stores, within their indexes and selling their sales.
        {"rival-index.json", [](nlohmann::json& j) { j["world"]["rivals"]["c03"][0] = 100; }},
        {"rival-unknown.json", [](nlohmann::json& j) { j["world"]["rivals"]["c99"] = {1000, ""}; }},
        {"rival-sale.json", [](nlohmann::json& j) { j["world"]["rivals"]["c05"][1] = "meat"; }},
        // tasks/m3-supply: an order's supplier must be its product's main or second one, and its cost not negative.
        {"order-supplier.json", [](nlohmann::json& j) { j["orders"][0][5] = "s99"; }},
        {"order-other-supplier.json", [](nlohmann::json& j) { j["orders"][0][5] = "s03"; }},
        {"order-cost.json", [](nlohmann::json& j) { j["orders"][0][6] = -1; }},
    };
    for (const Bad& b : bad) {
        const std::string f = rewrittenSave(good, b.edit, b.name);
        CHECK_MESSAGE(!loadGame(data, f, error), b.name);
    }
}
