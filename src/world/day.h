#pragma once
// One day of the true world (docs/detail-world-model.md sections 2.3, 4, 5, 6). Called only by sim/.
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>
#include "model/effects.h"
#include "world/state.h"
#include "world/true_params.h"

namespace sm {

struct Weather { bool rain = false; int maxTemp = 20; };
// The day's weather from the month's normals in data.calendar (rain rate, temperature mean and sd): draws "weather"/"weather2".
Weather weatherOfDay(const GameData& data, std::uint64_t seed, int day);
// The observable causes of the day (docs/detail-world-model.md section 3.3; MVP: weather.rain, weather.temp, cal.weekend,
// cal.payday, price.ratio[p], price.image, stock.freshness[p], rep.level, stock.out_rate) from the state at the start of business.
Causes dayCauses(const GameData& data, const WorldState& w, const Weather& weather);

struct ProductSale {
    std::array<int, 3> sold{}; std::array<bool, 3> stockout{}; Yen revenue = 0; Yen cost = 0;
    int markdownSold = 0;   // sold before closing at the markdown (tasks/m1-markdown)
};
struct DayResult {
    int day = 0;
    Weather weather;
    Causes causes;                              // as dayCauses gave them
    std::array<int, 3> customers{};             // visitors who bought something, by band (what the registers count)
    std::array<double, 3> waitMinutes{};        // the mean wait at the registers by band (tasks/m1-staff)
    int waitedTooLong = 0;                      // visitors who waited longer than they would, or found no register
    std::map<std::string, ProductSale> sales;   // productId -> the day's sales (only products sold or out of stock)
    std::vector<Discard> discards;              // this morning's discards
    Yen revenue = 0, cost = 0, waste = 0, labor = 0, utilities = 0, rent = 0;
    Yen flyer = 0;                               // the flyer paid today (tasks/m1-flyer)
};

// Monday's step (tasks/m3-rivals): every competitor decides its price index and sale for the week (world/rivals.h), seeing our
// price image and the categories on this week's flyer. Called by startMorning on Mondays after the flyer of the week is set.
void decideRivals(const GameData& data, std::uint64_t seed, WorldState& w);
// Morning steps 1-3: receive the orders, discard the expired lots, fix the weather. phase becomes 0 (the desk).
void startMorning(const GameData& data, std::uint64_t seed, WorldState& w, DayResult& out);
// Business and closing (sections 2.3, 4.1-4.6, 6): the three bands (visits, purchases, FIFO stock), the reputation's move,
// the day's costs (labor and utilities by the opening hours, rent on the month's last day) and the cash; gameOver when the cash
// is below zero after the closing. Then day+1, phase 0. All sums in id order; draws as in section 3.5's table.
void runBusinessAndClose(const GameData& data, const TrueParams& truth, std::uint64_t seed, WorldState& w, DayResult& out);
// The markdown before closing (section 5.4, tasks/m1-markdown): for each product of a category with a markdown m, the lots on
// the shelf whose expiry day is tomorrow or earlier sell min(n, poissonDraw(n x (1 - exp(-m / scale)), seed, "markdown",
// productId, day)) units, oldest first, at round(price x (1 - m / 100)) each; scale is the true eff_markdown_scale, at least 5.
// Adds to out.sales, out.revenue and out.cost. Called by runBusinessAndClose after the evening band.
void sellMarkdown(const GameData& data, const TrueParams& truth, std::uint64_t seed, WorldState& w, DayResult& out);
// The same with the day's hidden causes (tasks/m2, the causal mode): merged into the causes the true world uses. out.causes
// keeps them (sim/ hands the result to observe/record, which never writes a hidden cause).
void runBusinessAndClose(const GameData& data, const TrueParams& truth, std::uint64_t seed, WorldState& w, DayResult& out,
                         const Causes& hiddenCauses);

}  // namespace sm
