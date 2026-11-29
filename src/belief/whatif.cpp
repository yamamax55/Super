// The what-if of a price change (docs/detail-observation-belief.md section 5, MVP form; belief/whatif.h). The K = 32 coefficient
// sets come from keyed draws of the beliefs, so the answer depends on its arguments only, and the sets are the same for the
// current and the new price. Only the expectation formulas of model/ run: no draw of the world, no true coefficient.
#include "belief/whatif.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <map>
#include <string>
#include <vector>
#include "belief/expectation.h"
#include "core/competitors.h"
#include "core/rng.h"
#include "model/effects.h"

namespace sm {

namespace {

constexpr int kSets = 32;
constexpr int kDays = 7;
constexpr std::size_t kP10 = 3, kP50 = 15, kP90 = 28;   // the 10%, 50% and 90% values: the 4th, 16th and 29th of the 32 sets

// The 10%, 50% and 90% values of one quantity over the 32 sets.
Band3 bandOf(std::vector<double> values) {
    std::sort(values.begin(), values.end());
    return Band3{values[kP10], values[kP50], values[kP90]};
}

}  // namespace

WhatIfResult whatIfPrice(const GameData& data, const Beliefs& beliefs, const ObsLog& log, std::uint64_t beliefSeed,
                         const std::string& productId, long long currentPrice, long long newPrice,
                         const std::set<std::string>& offShelf, const std::map<std::string, RivalView>& rivals) {
    WhatIfResult out;
    const ProductDef* product = data.product(productId);
    if (product == nullptr || log.causes.empty()) return out;
    // The latest observed day's causes, with the product's price tag (its price over its base price) at each of the two prices.
    const double base = static_cast<double>(product->basePrice);
    const double priceNow = static_cast<double>(currentPrice);
    const double priceNew = static_cast<double>(newPrice);
    Causes causesNow = log.causes.back().causes;
    if (!rivals.empty()) {   // this week's competitors (the causes as world/day.cpp makes them from the same states)
        for (auto it = causesNow.begin(); it != causesNow.end();) {
            it = it->first.rfind("comp.sale_cat[", 0) == 0 ? causesNow.erase(it) : std::next(it);
        }
        for (const CompetitorDef& k : data.competitors) {   // id order
            const auto view = rivals.find(k.id);
            if (view == rivals.end()) continue;
            const bool open = view->second.open;
            causesNow["comp.open[" + k.id + "]"] = open ? 1.0 : 0.0;
            causesNow["comp.price_move[" + k.id + "]"] =
                open ? std::log(static_cast<double>(view->second.indexPermille) / static_cast<double>(startIndexPermille(k))) : 0.0;
            causesNow["comp.sale[" + k.id + "]"] = open && !view->second.saleCategory.empty() ? 1.0 : 0.0;
            if (open && !view->second.saleCategory.empty()) causesNow["comp.sale_cat[" + view->second.saleCategory + "]"] += 1.0;
        }
    }
    Causes causesNew = causesNow;
    causesNow["price.ratio[" + productId + "]"] = priceNow / base;
    causesNew["price.ratio[" + productId + "]"] = priceNew / base;
    const double unitCost = static_cast<double>(std::llround(base * product->costRate));
    std::vector<double> unitsNow, unitsNew, revenueNew, marginNew, marginDiff;
    for (int k = 0; k < kSets; ++k) {
        // The k-th set: every effect's coefficient at its mean plus sd times a standard normal value. Every draw has its own
        // key, so the sets are the same whatever the order of the rows and of the calls.
        const std::string suffix = "/" + std::to_string(k);
        Coefs coefs;
        for (const BeliefRow& row : beliefs.rows) {
            coefs[row.effectId] = row.mean + row.sd * normal(beliefSeed, "whatif", row.effectId + suffix, 0);
        }
        const double now = expectedProductUnits(data, coefs, causesNow, productId, offShelf) * kDays;
        const double next = expectedProductUnits(data, coefs, causesNew, productId, offShelf) * kDays;
        const double marginNow = now * (priceNow - unitCost);
        const double marginNext = next * (priceNew - unitCost);
        unitsNow.push_back(now);
        unitsNew.push_back(next);
        revenueNew.push_back(next * priceNew);
        marginNew.push_back(marginNext);
        marginDiff.push_back(marginNext - marginNow);
    }
    out.available = true;
    out.unitsNow = bandOf(unitsNow);
    out.unitsNew = bandOf(unitsNew);
    out.revenueNew = bandOf(revenueNew);
    out.marginNew = bandOf(marginNew);
    out.marginDiff = bandOf(marginDiff);
    return out;
}

}  // namespace sm
