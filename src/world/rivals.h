#pragma once
// The competitors' weekly decision (tasks/m3-rivals): the price index and the sale category of each nearby store. Pure functions;
// sim/ calls them on a Monday morning and keeps the result in the world's state.
#include <cstdint>
#include <string>
#include <vector>
#include "core/competitors.h"
#include "core/game_data.h"

namespace sm {

// A competitor's state (tasks/m3-rivals): its price index per mille and this week's sale category ("" none).
struct RivalState { int indexPermille = 1000; std::string saleCategory; };
// What the competitors see of our store on a Monday morning: our price image (the mean of our price tags over the base
// prices) and the categories of the products on our flyer this week (id order, each once).
struct RivalInputs { double ourPriceImage = 1.0; std::vector<std::string> ourFlyerCategories; };
// startIndexPermille (round(priceIndex x 1000)) is in core/competitors.h: belief/ needs it too (m3-rivals review).
// Open on the day: day >= openDay, and before closeDay when it closes (tasks/m3-close).
bool rivalOpen(const CompetitorDef& competitor, int day);
// The competitor's state for the week from this Monday (docs: tasks/m3-rivals/task.md, the policy table). Pure: the only
// random values are draw/uniform(seed, "rival", competitor.id, day) and (seed, "rival2", competitor.id, day). A competitor
// not open on the day keeps its state. The sale category is always one the competitor sells (sellsCategory) from the
// given categories (the game's categories, id order), or "".
RivalState decideRival(const CompetitorDef& competitor, const RivalState& now, const RivalInputs& inputs,
                       const std::vector<CategoryDef>& categories, std::uint64_t seed, int day);

}  // namespace sm
