// The first morning's guidance (tasks/m1-guide): which command marks which card, the cards' own buttons, when they are seen,
// and the progress kept over a save.
#include "vendor/doctest/doctest.h"

#include <filesystem>
#include <string>

#include "sim/public.h"
#include "test_paths.h"

using namespace sm;

namespace {
const GameData& guideData() {
    static DataResult loaded = loadGameData(test::assetsDir());
    REQUIRE_MESSAGE(loaded.ok(), (loaded.problems.empty() ? std::string() : loaded.problems.front()));
    return loaded.data;
}
// The done marks of the cards, as "01001".
std::string marks(const Game& g) {
    std::string text;
    for (const GuideCard& card : guide(g).cards) text += card.done ? '1' : '0';
    return text;
}
}  // namespace

// R and S (tasks/m1-guide boundaries).
TEST_CASE("testGuideProgress") {
    const GameData& data = guideData();
    REQUIRE(data.scenario.guidance.size() == 5u);   // the news, the order, the price, the staff, the day
    auto g = newGame(data, 7);
    REQUIRE(guide(*g).visible);
    CHECK(marks(*g) == "00000");

    // A refused command marks nothing; one that went through marks its own card only.
    const ProductDef& p = data.products.front();
    CHECK_FALSE(placeOrder(*g, p.id, 0).accepted);
    CHECK_FALSE(setPrice(*g, p.id, 0).accepted);
    CHECK(marks(*g) == "00000");
    REQUIRE(placeOrder(*g, p.id, data.supplier(p.supplier)->minQty).accepted);
    CHECK(marks(*g) == "01000");
    REQUIRE(setRegisters(*g, 1, 2).accepted);
    CHECK(marks(*g) == "01010");

    // The card's own button: out of range is BadValue; pressing a done card again keeps it done.
    CHECK(acknowledgeGuide(*g, -1).error == CommandError::BadValue);
    CHECK(acknowledgeGuide(*g, 5).error == CommandError::BadValue);
    REQUIRE(acknowledgeGuide(*g, 0).accepted);
    REQUIRE(acknowledgeGuide(*g, 1).accepted);
    CHECK(marks(*g) == "11010");

    // S: the progress over a save on the first morning.
    std::string error;
    const std::string file = (std::filesystem::path(test::repoDir()) / "work" / "tests-tmp" / "guide.json").string();
    std::filesystem::create_directories(std::filesystem::path(file).parent_path());
    REQUIRE(saveGame(*g, file, error));
    auto b = loadGame(data, file, error);
    REQUIRE_MESSAGE(b, error);
    CHECK(marks(*b) == "11010");
    CHECK(stateHash(*b) == stateHash(*g));

    // The day passes: the last card is done and the cards are no longer seen; their buttons are Locked.
    advance(*g, AdvanceMode::OneDay);
    CHECK(marks(*g) == "11011");
    CHECK_FALSE(guide(*g).visible);
    CHECK(acknowledgeGuide(*g, 2).error == CommandError::Locked);

    // Closed on the first morning: no longer seen.
    REQUIRE(closeGuide(*b).accepted);
    CHECK_FALSE(guide(*b).visible);
    CHECK(closeGuide(*b).error == CommandError::Locked);

    // S (m1-sweep B17): the closed mark is kept over a save; the cards are not seen after resuming.
    REQUIRE(saveGame(*b, file, error));
    auto c = loadGame(data, file, error);
    REQUIRE_MESSAGE(c, error);
    CHECK_FALSE(guide(*c).visible);
    CHECK(stateHash(*c) == stateHash(*b));
}
