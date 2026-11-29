#include "world/rivals.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include "core/competitors.h"
#include "core/rng.h"

namespace sm {
namespace {

// The ids of the given categories the competitor sells, in id order.
std::vector<std::string> soldCategoryIds(const CompetitorDef& competitor, const std::vector<CategoryDef>& categories) {
    std::vector<std::string> sold;
    for (const CategoryDef& category : categories)
        if (sellsCategory(competitor, category.id)) sold.push_back(category.id);
    std::sort(sold.begin(), sold.end());
    return sold;
}

}  // namespace

int startIndexPermille(const CompetitorDef& competitor) {
    return static_cast<int>(std::lround(competitor.priceIndex * 1000.0));
}

bool rivalOpen(const CompetitorDef& competitor, int day) {
    return day >= competitor.openDay;
}

RivalState decideRival(const CompetitorDef& competitor, const RivalState& now, const RivalInputs& inputs,
                       const std::vector<CategoryDef>& categories, std::uint64_t seed, int day) {
    RivalState next = now;
    if (!rivalOpen(competitor, day)) return next;

    // The price index stays between the lowest index it goes to and the one it starts at. Only follow and discount move it.
    const int low = competitor.minIndex;
    const int start = startIndexPermille(competitor);
    if (competitor.policy == "follow") {
        // It goes down while we look the cheaper store, and part of the way back up while we look clearly the dearer one. The
        // comparison is in whole per mille (our image rounded), so the edges 0.01 and 0.05 are exact (commander's fix of the
        // worker's double comparison: 0.9 + 0.05 is above 0.95 in double).
        const long long ours = std::llround(inputs.ourPriceImage * 1000.0);
        if (ours <= now.indexPermille - 10) next.indexPermille = std::max(now.indexPermille - 10, low);
        else if (ours >= now.indexPermille + 50) next.indexPermille = std::min(now.indexPermille + 5, start);
    } else if (competitor.policy == "discount") {
        const int step = uniform(seed, "rival", competitor.id, day) < 0.5 ? -10 : 10;
        next.indexPermille = std::min(start, std::max(low, now.indexPermille + step));
    }

    // This week's sale category, "" without a sale. A sale by the weekly roll ("rival2") takes the (draw % count)-th of the
    // categories it sells, in id order; a store that sells none of the given categories never has one.
    const std::vector<std::string> sold = soldCategoryIds(competitor, categories);
    const double roll = uniform(seed, "rival2", competitor.id, day);
    bool byRoll = competitor.policy == "weekly_sale";
    if (competitor.policy == "discount" || competitor.policy == "react") byRoll = roll < 0.5;
    if (competitor.policy == "premium") byRoll = roll < 0.1;
    next.saleCategory.clear();
    if (byRoll && !sold.empty()) {
        const auto count = static_cast<std::uint32_t>(sold.size());
        next.saleCategory = sold[draw(seed, "rival2", competitor.id, day) % count];
    }
    // A store that reacts answers our flyer instead: the smallest id among the flyer's categories it sells. Without one, its
    // sale is the one by the roll above.
    if (competitor.policy == "react") {
        for (const std::string& id : sold) {
            const auto onFlyer = std::find(inputs.ourFlyerCategories.begin(), inputs.ourFlyerCategories.end(), id);
            if (onFlyer != inputs.ourFlyerCategories.end()) {
                next.saleCategory = id;
                break;
            }
        }
    }
    return next;
}

}  // namespace sm
