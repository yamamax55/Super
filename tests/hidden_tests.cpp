// Hidden causes (src/world/hidden.cpp) with the real data: the loader's checks, the boundaries of the fixed window, the same
// values from the same seed and day, how often the chance event is on, and the true coefficient of 0 of the decoys.
#include "vendor/doctest/doctest.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "core/game_data.h"
#include "observe/record.h"
#include "test_paths.h"
#include "world/hidden.h"
#include "world/true_params.h"

namespace sm {
namespace {

const std::uint64_t kSeed = 20261129ull;
constexpr int kDays = 365;

// A folder for the files a test writes (work/ is not part of the repository).
std::filesystem::path tempDir(const char* name) {
    const std::filesystem::path dir = std::filesystem::path(test::repoDir()) / "work" / "tests-tmp" / name;
    std::filesystem::create_directories(dir);
    return dir;
}

// Writes events.json into its own folder and reads it back.
std::vector<HiddenEventDef> loadText(const char* name, const std::string& text, std::vector<std::string>& problems) {
    const std::filesystem::path dir = tempDir(name);
    { std::ofstream out(dir / "events.json"); out << text; }
    return loadHiddenEvents(dir.string(), problems);
}

bool startsWith(const std::string& text, const char* prefix) { return text.rfind(prefix, 0) == 0; }

// Whether one of the problems contains the text.
bool names(const std::vector<std::string>& problems, const std::string& text) {
    for (const std::string& problem : problems) {
        if (problem.find(text) != std::string::npos) return true;
    }
    return false;
}

// One row of a broken table: the id, the source and the other members ("" for none).
std::string row(const char* id, const char* source, const char* rest) {
    const std::string others = rest[0] == '\0' ? std::string() : "," + std::string(rest);
    return "{\"id\":\"" + std::string(id) + "\",\"source\":\"" + source + "\",\"effectId\":\"eff_x\"" + others + "}";
}

// The causes the chance event can have: its source, with "[p]" replaced by each candidate.
std::vector<std::string> causeKeys(const HiddenEventDef& event) {
    const std::size_t item = event.source.find("[p]");
    if (item == std::string::npos) return {event.source};
    std::vector<std::string> keys;
    for (const std::string& candidate : event.products) {
        keys.push_back(event.source.substr(0, item) + "[" + candidate + "]");
    }
    return keys;
}

// The days on which one of the keys is a cause: how many, how many of them with a value other than 1, and " day:key" for each.
struct ActiveDays { int count = 0; int otherValue = 0; std::string text; };
ActiveDays activeDays(const std::vector<HiddenEventDef>& events, std::uint64_t seed, const std::vector<std::string>& keys) {
    ActiveDays active;
    for (int day = 0; day < kDays; ++day) {
        const Causes causes = hiddenCausesOf(events, seed, day);
        for (const std::string& key : keys) {
            const auto it = causes.find(key);
            if (it == causes.end()) continue;
            ++active.count;
            if (it->second != 1.0) ++active.otherValue;
            active.text += " " + std::to_string(day) + ":" + key;
        }
    }
    return active;
}

}  // namespace
}  // namespace sm

using namespace sm;

// D and E: the hidden events are made from the seed and the day alone, a row that breaks a rule is reported, and the decoys
// and the hidden causes stay out of what the store manager can know.
TEST_CASE("testHiddenEventsDeterministic") {
    // The real file: no problem, in id order, one fixed window and one chance event whose candidates are the chilled products.
    std::vector<std::string> problems;
    const std::vector<HiddenEventDef> events = loadHiddenEvents(test::assetsDir(), problems);
    CHECK(problems.empty());
    REQUIRE(events.size() == 4);   // the construction and the TV, and two decoys of the inquiry (M2 review P1)
    for (size_t i = 1; i < events.size(); ++i) CHECK(events[i - 1].id < events[i].id);
    const DataResult loaded = loadGameData(test::assetsDir());
    const std::string problem = loaded.problems.empty() ? std::string("the data is valid") : loaded.problems.front();
    REQUIRE_MESSAGE(loaded.ok(), problem);
    const HiddenEventDef* fixed = nullptr;
    const HiddenEventDef* chance = nullptr;
    for (const HiddenEventDef& event : events) {
        if (event.id == "hid_construction") fixed = &event;
        if (event.id == "hid_tv") chance = &event;
        CHECK(event.decoy == (event.id == "hid_parking" || event.id == "hid_school"));
    }
    REQUIRE(fixed != nullptr);
    REQUIRE(chance != nullptr);
    REQUIRE(fixed->from == 40);
    REQUIRE(fixed->to == 70);
    std::vector<std::string> chilled;   // the products are in id order; on the shelf at the start (m1-assort review)
    for (const ProductDef& p : loaded.data.products) {
        if (p.category == "chilled" && p.startShelved) chilled.push_back(p.id);
    }
    std::vector<std::string> candidates = chance->products;
    std::sort(candidates.begin(), candidates.end());
    CHECK(candidates == chilled);
    const std::vector<std::string> keys = causeKeys(*chance);
    REQUIRE_FALSE(keys.empty());

    // The boundaries of the fixed window: off the day before, on from the first to the last day, off the day after.
    struct Edge { int day; bool on; };
    const Edge edges[] = {{39, false}, {40, true}, {70, true}, {71, false}};
    for (const Edge& edge : edges) {
        const Causes causes = hiddenCausesOf(events, kSeed, edge.day);
        const auto it = causes.find(fixed->source);
        const bool on = it != causes.end() && it->second == 1.0;
        CHECK(on == edge.on);
        const std::vector<std::string> effects = activeHiddenEffects(events, kSeed, edge.day);
        const bool hinted = std::find(effects.begin(), effects.end(), fixed->effectId) != effects.end();
        CHECK(hinted == edge.on);
    }

    // The same seed and the same day give the same values, whatever the order of the events and of the calls; a hidden cause
    // is 1 and starts with "hidden.".
    const std::vector<HiddenEventDef> reversed(events.rbegin(), events.rend());
    for (int day = 0; day < 120; ++day) {
        const Causes first = hiddenCausesOf(events, kSeed, day);
        CHECK(first == hiddenCausesOf(events, kSeed, day));
        CHECK(first == hiddenCausesOf(reversed, kSeed, day));
        for (const auto& [source, value] : first) {
            CHECK(value == 1.0);
            CHECK(startsWith(source, "hidden."));
        }
    }

    // The chance event is on about chance x duration of the days: 0.03 x 3 x 365 is 33 (a day counts once: the latest start
    // wins). Another seed gives other days.
    REQUIRE(chance->chance == 0.03);
    REQUIRE(chance->duration == 3);
    const ActiveDays on = activeDays(events, kSeed, keys);
    CHECK_MESSAGE(on.count >= 15, ("days on: " + std::to_string(on.count)));
    CHECK_MESSAGE(on.count <= 60, ("days on: " + std::to_string(on.count)));
    CHECK(on.otherValue == 0);
    const ActiveDays other = activeDays(events, kSeed + 1, keys);
    CHECK_FALSE(other.text.empty());
    CHECK(on.text != other.text);

    // A row that breaks a rule gives one problem naming it (one broken rule per row here).
    const struct { const char* id; const char* source; const char* rest; } broken[] = {
        {"b_both", "hidden.x", "\"from\":1,\"to\":2,\"chance\":0.5,\"duration\":3"},   // a window and a chance
        {"b_source", "weather.rain", "\"from\":1,\"to\":2"},                          // not a hidden source
        {"b_neither", "hidden.x", ""},                                                // neither a window nor a chance
        {"b_range", "hidden.x", "\"chance\":1.5,\"duration\":3"},                     // chance above 1
        {"b_duration", "hidden.x", "\"chance\":0.5"},                                 // no duration (0)
        {"b_products", "hidden.x[p]", "\"chance\":0.5,\"duration\":3"},               // [p] without candidates
        {"b_half", "hidden.x", "\"from\":1"},                                         // a window without to
        {"b_negative", "hidden.x", "\"from\":-1,\"to\":2"},                           // a window before the first day
        {"b_dup", "hidden.x", "\"from\":1,\"to\":2"},
        {"b_dup", "hidden.x", "\"from\":3,\"to\":4"},                                 // the same id twice
    };
    std::string table;
    for (const auto& r : broken) table += (table.empty() ? "" : ",") + row(r.id, r.source, r.rest);
    problems.clear();
    loadText("hidden-broken", "{\"events\":[" + table + "]}", problems);
    // One problem per broken rule: the ten rows break nine rules (the two rows of b_dup break one together).
    REQUIRE(problems.size() == sizeof(broken) / sizeof(broken[0]) - 1);
    for (const auto& r : broken) {
        const std::string id = std::string("\"") + r.id + "\"";   // the problems quote the id
        CHECK_MESSAGE(names(problems, id), id);
    }

    // A member of the wrong type is one problem naming its place; a missing file is no event and no problem (hidden.h).
    problems.clear();
    const std::string typed = "{\"events\":[" + row("b_type", "hidden.x", "\"from\":\"40\",\"to\":2") + "]}";
    CHECK(loadText("hidden-type", typed, problems).empty());
    REQUIRE(problems.size() == 1);
    CHECK(names(problems, "events[0].from"));
    problems.clear();
    CHECK(loadHiddenEvents(tempDir("hidden-missing").string(), problems).empty());
    CHECK(problems.empty());

    // The decoys never move anything: their true coefficient is 0. The real hidden effects keep their draw.
    TrueParams truth = makeTrueParams(loaded.data, kSeed);
    std::vector<std::string> eventProblems;
    zeroDecoys(truth, loadHiddenEvents(sm::test::assetsDir(), eventProblems));
    REQUIRE(eventProblems.empty());
    CHECK(truth.coefs.at("eff_parking_visit") == 0.0);
    CHECK(truth.coefs.at("eff_school_cat") == 0.0);
    CHECK(truth.coefs.at("eff_construction_visit") != 0.0);
    CHECK(truth.coefs.at("eff_tv_util") != 0.0);
    CHECK(makeTrueParams(loaded.data, kSeed).coefs == makeTrueParams(loaded.data, kSeed).coefs);

    // The record leaves the hidden causes out (observe/record.cpp): the day's table of the world has them, the ObsLog not.
    DayResult result;
    result.day = fixed->to;
    result.causes = hiddenCausesOf(events, kSeed, result.day);
    REQUIRE(result.causes.count(fixed->source) == 1);
    result.causes["weather.rain"] = 1.0;
    ObsLog log;
    recordDay(loaded.data, result, WorldState(), log);
    REQUIRE(log.causes.size() == 1);
    CHECK(log.causes.front().causes.count("weather.rain") == 1);
    for (const auto& cause : log.causes.front().causes) CHECK_FALSE(startsWith(cause.first, "hidden."));
}
