#pragma once
// The nearby competitors' price table: what each competitor sells, its price tags and the checks of its data
// (core/competitor_def.h, assets/competitors.json).
#include <string>
#include <vector>
#include "core/game_data.h"
#include "core/competitor_def.h"

namespace sm {

// Whether the competitor sells the category (an empty list: all).
bool sellsCategory(const CompetitorDef& competitor, const std::string& categoryId);

// The competitor's price tag of the product: 0 when it does not sell the product's category. raw = basePrice x priceIndex x
// categoryIndex[category] (1 when not listed). raw rounded to the nearest 10 yen decides: 100 yen or more, that value with
// 2 yen off (134.3 -> 128, 158 -> 158, 189.6 -> 188); less, raw rounded to the nearest yen, at least 1 (94.9 -> 95). So raw
// 99.4 and 99.6 both give 98 (tasks/m3-sweep B22).
Yen competitorPrice(const CompetitorDef& competitor, const ProductDef& product);
// The same at another price index per mille (tasks/m3-rivals B2: the index the competitor holds this week).
Yen competitorPriceAt(const CompetitorDef& competitor, const ProductDef& product, int indexPermille);

// The problems of the competitors' data, in the order of the rows, then of the checks below: a duplicate id, an empty id or
// name, priceIndex or a categoryIndex value 0 or less, a negative distanceKm, an unknown category in categories or in
// categoryIndex. Empty: none. Each problem is one English line starting with "competitor \"<id>\": ".
std::vector<std::string> competitorProblems(const std::vector<CompetitorDef>& competitors,
                                            const std::vector<CategoryDef>& categories);

// The competitor's first price index per mille: round(priceIndex x 1000) (tasks/m3-rivals).
int startIndexPermille(const CompetitorDef& competitor);

// The competitor's weight in a visitor's choice of store before any price move (tasks/m3-compete, docs/detail-world-model.md
// section 4.1): exp(baseAttraction - distCoef of the segment x km from the district). A district not listed counts as 0 km.
double competitorStartWeight(const CompetitorDef& competitor, const SegmentDef& segment, const std::string& districtId);
// The weight of staying home: exp(outsideAttraction) minus the start weight of every competitor open from day 0 (a store that
// opens later takes its visitors from the others when it opens, tasks/m3-rivals). With no competitor it is
// exp(outsideAttraction), so the first share of our store is the same as with the outside alone. Not above 0: a data problem.
double homeWeight(const GameData& data, const SegmentDef& segment, const std::string& districtId);
// The problems of the competitors' part of the choice of store: a district without a distance or a negative one, a negative
// distCoef, and a segment and district where the competitors' start weights leave nothing to staying home; and of their weekly
// moves (tasks/m3-rivals): an unknown policy, a minIndex outside 1..the first index per mille, a negative openDay.
std::vector<std::string> competitorShareProblems(const GameData& data);

}  // namespace sm
