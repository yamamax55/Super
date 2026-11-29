#pragma once
// 「もし〜なら」 (docs/detail-observation-belief.md section 5, MVP form): a price change of one product over 7 days, under K = 32
// coefficient sets drawn from the beliefs (beliefSeed, purposes "whatif"/"whatif2", key "<effectId>/<k>", day 0). The causes are
// the latest observed day's, with the product's price ratio replaced. The truth is never read.
#include <cstdint>
#include <set>
#include <string>
#include "belief/beliefs.h"
#include "observe/obs_log.h"
#include "world/public.h"

namespace sm {

struct Band3 { double p10 = 0, p50 = 0, p90 = 0; };
struct WhatIfResult {
    bool available = false;        // false: no observed day yet, or an unknown product
    Band3 unitsNow, unitsNew;      // 7-day units at the current and the new price
    Band3 revenueNew, marginNew;   // 7-day revenue and gross margin at the new price (yen)
    Band3 marginDiff;              // new minus current gross margin, per coefficient set (yen)
};
// currentPrice and newPrice in yen; unitCost from the product's base price and cost rate. offShelf: the products off the shelf
// now (VisibleStore::offShelf, tasks/m1-assort review), which take no share of the category. rivals: the competitors' week as
// the player sees it now (VisibleStore::rivals, m3-rivals review): their open, price move and sale causes replace the latest
// day's, so a Monday's what-if sees this week's sales. Empty: the latest day's causes as they are.
WhatIfResult whatIfPrice(const GameData& data, const Beliefs& beliefs, const ObsLog& log, std::uint64_t beliefSeed,
                         const std::string& productId, long long currentPrice, long long newPrice,
                         const std::set<std::string>& offShelf = {}, const std::map<std::string, RivalView>& rivals = {});

}  // namespace sm
