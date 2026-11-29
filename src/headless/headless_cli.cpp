#include "headless/headless_cli.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

#include "core/rng.h"
#include "sim/autoplay.h"
#include "sim/public.h"
#include "vendor/json.hpp"

namespace sm {

int runHeadless(const std::vector<std::string>& args, std::string& report) {
    int days = 0;
    long long seed = -1;
    std::string out = ".", policy = "keep", assets = "assets", mode = "basic";
    for (size_t i = 0; i < args.size(); ++i) {
        const bool hasValue = i + 1 < args.size();
        if (args[i] == "--days" && hasValue) days = std::atoi(args[++i].c_str());
        else if (args[i] == "--seed" && hasValue) seed = std::atoll(args[++i].c_str());
        else if (args[i] == "--out" && hasValue) out = args[++i];
        else if (args[i] == "--policy" && hasValue) policy = args[++i];
        else if (args[i] == "--assets" && hasValue) assets = args[++i];
        else if (args[i] == "--mode" && hasValue) mode = args[++i];
        else { report = "headless: unknown argument " + args[i]; return 2; }
    }
    if (days < 1 || days > 3660 || seed < 0 || (policy != "keep" && policy != "random") || (mode != "basic" && mode != "causal")) {
        report = "headless: usage --days 1..3660 --seed S>=0 [--policy keep|random] [--mode basic|causal] [--out folder]";
        return 2;
    }
    DataResult loaded = loadGameData(assets);
    if (!loaded.ok()) { report = "headless: data problems: " + loaded.problems.front(); return 2; }
    if (mode == "causal") {
        const auto causalProblems = causalDataProblems(loaded.data);
        if (!causalProblems.empty()) { report = "headless: causal data problems: " + causalProblems.front(); return 2; }
    }
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::u8path(out), ec);
    std::ofstream csv(std::filesystem::u8path(out) / "daily.csv");
    if (!csv) { report = "headless: cannot write " + out; return 2; }
    csv << "day,customers,revenue,gross_margin,waste,cash_end,state_hash\n";
    auto game = newGame(loaded.data, static_cast<std::uint64_t>(seed), mode == "causal" ? GameMode::Causal : GameMode::Basic);
    std::string end = "completed", violation;
    int run = 0;
    const auto t0 = std::chrono::steady_clock::now();
    while (run < days) {
        autoMorning(*game, policy == "random", static_cast<std::uint64_t>(seed));
        if (mode == "causal") inquire(*game);   // the causal mode: a hint every morning, and an experiment now and then
        if (mode == "causal" && experiments(*game).size() < 3 && visibleStore(*game).day % 60 == 10) {
            const GameData& d = gameData(*game);
            ExperimentPlan plan;
            plan.productId = d.products[static_cast<size_t>(visibleStore(*game).day) % d.products.size()].id;
            plan.testPrice = static_cast<long long>(d.product(plan.productId)->basePrice * 0.8);
            plan.days = 14;
            plan.covariates = {"weather.rain", "cal.weekend"};
            if (startExperiment(*game, plan).accepted) {}
        }
        if (mode == "causal")
            for (const auto& e : experiments(*game)) adoptEstimate(*game, e.id);
        const int before = visibleStore(*game).day;
        const int n = advance(*game, AdvanceMode::OneDay);
        const VisibleStore v = visibleStore(*game);
        if (n != 1 || (!v.gameOver && v.day != before + 1)) { end = "violation"; violation = "the day did not advance"; break; }
        ++run;
        const DaySummary* s = observations(*game).summary(before);
        if (!s) { end = "violation"; violation = "no observation for the day"; break; }
        // The state hash costs a whole save body, so only every 30 days and on the last day.
        char hash[24] = "";
        if (run % 30 == 0 || run == days || v.gameOver)
            std::snprintf(hash, sizeof hash, "%016llx", static_cast<unsigned long long>(stateHash(*game)));
        char line[256];
        std::snprintf(line, sizeof line, "%d,%d,%lld,%lld,%lld,%lld,%s\n", before, s->customers[0] + s->customers[1] + s->customers[2],
                      static_cast<long long>(s->revenue), static_cast<long long>(s->grossMargin), static_cast<long long>(s->waste),
                      static_cast<long long>(s->cashEnd), hash);
        csv << line;
        for (const auto& [id, units] : v.stock) if (units < 0) { end = "violation"; violation = "negative stock: " + id; }
        if (!v.gameOver && v.cash < 0) { end = "violation"; violation = "negative cash without the end"; }
        if (end == "violation") break;
        if (v.gameOver) {   // the cash ran out (game_over) or the scenario's deadline came (scenario_end, tasks/m1-goals): both exit 0
            end = gameEnd(*game) == GameEnd::CashOut ? "game_over" : "scenario_end";
            break;
        }
    }
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    nlohmann::json result = {{"seed", seed}, {"policy", policy}, {"mode", mode}, {"days", days}, {"days_run", run}, {"end", end},
                             {"violation", violation}, {"final_state_hash", stateHash(*game)}, {"elapsed_ms", ms}};
    std::ofstream(std::filesystem::u8path(out) / "result.json") << result.dump(2);
    const int code = end == "violation" ? 12 : 0;
    report = "headless: mode=" + mode + " policy=" + policy + " seed=" + std::to_string(seed) + " days=" + std::to_string(run) + "/" +
             std::to_string(days) + " end=" + end + (violation.empty() ? "" : " (" + violation + ")") + " exit=" + std::to_string(code);
    return code;
}

}  // namespace sm
