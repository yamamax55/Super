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
// categoryIndex[category] (1 when not listed). Below 100 yen: rounded to the nearest yen, at least 1. From 100 yen: rounded
// to the nearest 10 yen, then 2 yen off (134.3 -> 128, 158 -> 158, 189.6 -> 188).
Yen competitorPrice(const CompetitorDef& competitor, const ProductDef& product);

// The problems of the competitors' data, in the order of the rows, then of the checks below: a duplicate id, an empty id or
// name, priceIndex or a categoryIndex value 0 or less, a negative distanceKm, an unknown category in categories or in
// categoryIndex. Empty: none. Each problem is one English line starting with "competitor \"<id>\": ".
std::vector<std::string> competitorProblems(const std::vector<CompetitorDef>& competitors,
                                            const std::vector<CategoryDef>& categories);

}  // namespace sm
