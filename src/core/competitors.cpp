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
    const long long tens = std::llround(raw / 10.0) * 10;
    // The border is the rounded tens, not raw (tasks/m3-sweep B22): 94.9 -> 90 -> 95 yen, 99.4 -> 100 -> 98. Halfway (x5) goes
    // up: 105 -> 110 -> 108.
    if (tens >= 100) return static_cast<Yen>(tens - 2);
    return std::max<Yen>(1, static_cast<Yen>(std::llround(raw)));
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

Yen competitorPriceAt(const CompetitorDef& competitor, const ProductDef& product, int indexPermille) {
    CompetitorDef moved = competitor;
    moved.priceIndex = static_cast<double>(indexPermille) / 1000.0;
    return competitorPrice(moved, product);
}

int startIndexPermille(const CompetitorDef& competitor) {
    return static_cast<int>(std::lround(competitor.priceIndex * 1000.0));
}

double competitorStartWeight(const CompetitorDef& competitor, const SegmentDef& segment, const std::string& districtId) {
    const auto km = competitor.districtKm.find(districtId);
    return std::exp(competitor.baseAttraction - segment.distCoef * (km != competitor.districtKm.end() ? km->second : 0.0));
}

double homeWeight(const GameData& data, const SegmentDef& segment, const std::string& districtId) {
    double weight = std::exp(data.store.outsideAttraction);
    for (const CompetitorDef& competitor : data.competitors) {   // id order; a store that opens later is not there at the start
        if (competitor.openDay <= 0) weight -= competitorStartWeight(competitor, segment, districtId);
    }
    return weight;
}

std::vector<std::string> competitorShareProblems(const GameData& data) {
    std::vector<std::string> problems;
    for (const CompetitorDef& competitor : data.competitors) {
        // The weekly moves (tasks/m3-rivals): a known policy, a floor between 1 and its first index, a day 0 or later.
        static const char* const kPolicies[] = {"discount", "follow", "premium", "react", "steady", "weekly_sale"};
        bool known = false;
        for (const char* policy : kPolicies) known = known || competitor.policy == policy;
        if (!known) problems.push_back(problemStart(competitor) + "unknown policy \"" + competitor.policy + "\"");
        const long long first = std::llround(competitor.priceIndex * 1000.0);
        if (competitor.minIndex < 1 || competitor.minIndex > first) {
            problems.push_back(problemStart(competitor) + "minIndex must be within 1..its first index (" + std::to_string(first) + ")");
        }
        if (competitor.openDay < 0) problems.push_back(problemStart(competitor) + "openDay must be 0 or more");
        if (competitor.closeDay >= 0 && competitor.closeDay <= competitor.openDay)   // tasks/m3-close
            problems.push_back(problemStart(competitor) + "closeDay must come after openDay");
        for (const DistrictDef& district : data.districts) {
            const auto km = competitor.districtKm.find(district.id);
            if (km == competitor.districtKm.end()) {
                problems.push_back(problemStart(competitor) + "no distance from district \"" + district.id + "\"");
            } else if (!(km->second >= 0.0)) {
                problems.push_back(problemStart(competitor) + "a negative distance from district \"" + district.id + "\"");
            }
        }
    }
    for (const SegmentDef& segment : data.segments) {
        if (!(segment.distCoef >= 0.0)) problems.push_back("segment \"" + segment.id + "\": distCoef must be 0 or more");
        for (const DistrictDef& district : data.districts) {
            if (!(homeWeight(data, segment, district.id) > 0.0)) {
                problems.push_back("segment \"" + segment.id + "\" in district \"" + district.id
                                   + "\": the competitors leave nothing to staying home (outsideAttraction)");
            }
        }
    }
    return problems;
}

}  // namespace sm
