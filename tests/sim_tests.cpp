#include "vendor/doctest/doctest.h"

#include <cstdio>
#include <filesystem>
#include <fstream>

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
    CHECK(placeOrder(*g, "u_999", 1).error == CommandError::Unknown);
    CHECK(setPrice(*g, p.id, 0).error == CommandError::BadValue);
    CHECK(setPrice(*g, p.id, p.basePrice * 3).error == CommandError::None);
    CHECK(setPrice(*g, p.id, p.basePrice * 3 + 1).error == CommandError::BadValue);
    CHECK(setPrice(*g, p.id, p.basePrice).accepted);
}
