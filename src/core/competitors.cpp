#include "core/competitors.h"

#include <algorithm>
#include <cmath>

namespace sm {

namespace {

// The start of every problem line about the competitor.
std::string problemStart(const CompetitorDef& competitor) {
    return "competitor \"" + competitor.id + "\": ";
}

}  // namespace

bool sellsCategory(const CompetitorDef& competitor, const std::string& categoryId) {
    if (competitor.categories.empty()) return true;
    return std::find(competitor.categories.begin(), competitor.categories.end(), categoryId) != competitor.categories.end();
}

Yen competitorPrice(const CompetitorDef& competitor, const ProductDef& product) {
    if (!sellsCategory(competitor, product.category)) return 0;
    double categoryIndex = 1.0;
    const auto listed = competitor.categoryIndex.find(product.category);
    if (listed != competitor.categoryIndex.end()) categoryIndex = listed->second;
    // Multiplied in this order only.
    const double raw = static_cast<double>(product.basePrice) * competitor.priceIndex * categoryIndex;
    if (raw < 100.0) return std::max<Yen>(1, static_cast<Yen>(std::llround(raw)));
    // Halfway (x5) goes up: 105 -> 110 -> 108.
    return static_cast<Yen>(std::llround(raw / 10.0) * 10 - 2);
}

std::vector<std::string> competitorProblems(const std::vector<CompetitorDef>& competitors,
                                            const std::vector<CategoryDef>& categories) {
    const auto known = [&categories](const std::string& categoryId) {
        return std::any_of(categories.begin(), categories.end(),
                           [&categoryId](const CategoryDef& category) { return category.id == categoryId; });
    };
    std::vector<std::string> problems;
    std::vector<std::string> seenIds;
    for (const CompetitorDef& competitor : competitors) {
        const std::string start = problemStart(competitor);
        if (std::find(seenIds.begin(), seenIds.end(), competitor.id) != seenIds.end()) {
            problems.push_back(start + "the id is a duplicate of an earlier row");
        }
        seenIds.push_back(competitor.id);
        if (competitor.id.empty()) problems.push_back(start + "the id is empty");
        if (competitor.name.empty()) problems.push_back(start + "the name is empty");
        if (competitor.priceIndex <= 0.0) problems.push_back(start + "priceIndex is 0 or less");
        for (const auto& entry : competitor.categoryIndex) {
            if (entry.second <= 0.0) problems.push_back(start + "categoryIndex \"" + entry.first + "\" is 0 or less");
        }
        if (competitor.distanceKm < 0.0) problems.push_back(start + "distanceKm is negative");
        for (const std::string& categoryId : competitor.categories) {
            if (!known(categoryId)) problems.push_back(start + "unknown category \"" + categoryId + "\" in categories");
        }
        for (const auto& entry : competitor.categoryIndex) {
            if (!known(entry.first)) problems.push_back(start + "unknown category \"" + entry.first + "\" in categoryIndex");
        }
    }
    return problems;
}

}  // namespace sm
