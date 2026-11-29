// The scenario (tasks/m1-goals): a month closes once with its goals, the deadline ends the game won or lost by the cash, and an
// end by the cash stays one.
#include "vendor/doctest/doctest.h"

#include <filesystem>
#include <string>

#include "sim/autoplay.h"
#include "sim/public.h"
#include "test_paths.h"

using namespace sm;

namespace {
const GameData& scenarioData() {
    static DataResult loaded = loadGameData(test::assetsDir());
    REQUIRE_MESSAGE(loaded.ok(), (loaded.problems.empty() ? std::string() : loaded.problems.front()));
    return loaded.data;
}
// A day with the morning's automatic orders (a game that never orders runs out of goods and then of cash).
void day(Game& g) {
    autoMorning(g, true, 3);
    advance(g, AdvanceMode::OneDay);
}
int noticesWith(const Game& g, const std::string& text) {
    int n = 0;
    for (const Notice& notice : notices(g)) n += notice.text.find(text) != std::string::npos ? 1 : 0;
    return n;
}
}  // namespace

// R and P (tasks/m1-goals boundaries).
TEST_CASE("testScenarioEnd") {
    GameData data = scenarioData();
    REQUIRE(data.scenario.months == 12);

    // (a) April closes on the morning of day 30 (May 1): one result, one notice, and the game goes on; nothing before it.
    auto g = newGame(data, 3);
    for (int i = 0; i < 29; ++i) day(*g);
    CHECK(monthResults(*g).empty());
    day(*g);
    const std::vector<MonthResult> results = monthResults(*g);
    REQUIRE(results.size() == 1u);
    CHECK(results[0].month == 4);
    CHECK(noticesWith(*g, "4月の目標") == 1);
    CHECK(gameEnd(*g) == GameEnd::None);
    day(*g);
    CHECK(noticesWith(*g, "4月の目標") == 1);   // once
    CHECK(monthSoFar(*g).totals.days == 1);     // May so far

    // (b) A one-month scenario ends at the close of April: won when the cash reaches the target (exactly counts), lost one yen
    // short. The game takes no more days.
    data.scenario.months = 1;
    for (const bool reach : {true, false}) {
        GameData set = data;
        auto run = newGame(data, 3);   // the same game, to learn the cash at the close (the target does not move the world)
        for (int i = 0; i < 30; ++i) day(*run);
        const Yen cash = visibleStore(*run).cash;
        set.scenario.targetCash = reach ? cash : cash + 1;
        auto s = newGame(set, 3);
        for (int i = 0; i < 30; ++i) day(*s);
        CHECK(visibleStore(*s).gameOver);
        CHECK(gameEnd(*s) == (reach ? GameEnd::Won : GameEnd::Lost));
        CHECK(advance(*s, AdvanceMode::OneDay) == 0);
        CHECK(visibleStore(*s).day == 30);
        // S (m1-sweep review P1, 2 x 4 = 8): a game ended by its deadline is saved and read back with the same end.
        std::string error;
        const std::string file = (std::filesystem::path(test::repoDir()) / "work" / "tests-tmp" / "deadline.json").string();
        std::filesystem::create_directories(std::filesystem::path(file).parent_path());
        REQUIRE(saveGame(*s, file, error));
        auto back = loadGame(set, file, error);
        REQUIRE_MESSAGE(back, error);
        CHECK(stateHash(*back) == stateHash(*s));
        CHECK(gameEnd(*back) == gameEnd(*s));
    }

    // (c) The cash runs out first: the end is the cash's, not the scenario's.
    GameData poor = scenarioData();
    poor.store.startCash = 200000;
    auto p = newGame(poor, 5);
    for (int i = 0; i < 60 && !visibleStore(*p).gameOver; ++i) advance(*p, AdvanceMode::OneDay);
    REQUIRE(visibleStore(*p).gameOver);
    CHECK(gameEnd(*p) == GameEnd::CashOut);
}
