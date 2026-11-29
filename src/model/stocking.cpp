#include "model/stocking.h"

#include <algorithm>
#include <vector>

namespace sm {

namespace {

constexpr int kBands = 3;  // the bands of a day

// A negative count or a negative length of time is taken as 0.
double atLeastZero(double value) {
    return value > 0.0 ? value : 0.0;
}

}  // namespace

std::map<std::string, double> shelfGaps(const std::map<std::string, std::array<int, 3>>& soldByCategory,
                                        const std::map<std::string, double>& secPerUnit, const std::array<int, 3>& stockers,
                                        const std::array<double, 3>& hours) {
    // need[c][b] of each category, in id order (the map's). bandNeed[b] is their sum, added in that order.
    std::vector<std::array<double, kBands>> need;
    need.reserve(soldByCategory.size());
    std::array<double, kBands> bandNeed{};
    for (const auto& [category, sold] : soldByCategory) {
        std::array<double, kBands> needOfCategory{};
        const auto secondsPerUnit = secPerUnit.find(category);
        if (secondsPerUnit != secPerUnit.end()) {
            for (int b = 0; b < kBands; ++b) {
                needOfCategory[b] = static_cast<double>(sold[b]) * secondsPerUnit->second;
            }
        }
        for (int b = 0; b < kBands; ++b) {
            bandNeed[b] += needOfCategory[b];
        }
        need.push_back(needOfCategory);
    }

    // r[b]: the share of the band's need that the staff could not cover.
    std::array<double, kBands> r{};
    for (int b = 0; b < kBands; ++b) {
        if (bandNeed[b] > 0.0) {
            const double cap = atLeastZero(static_cast<double>(stockers[b])) * atLeastZero(hours[b]) * 3600.0;
            r[b] = std::max(0.0, 1.0 - cap / bandNeed[b]);
        }
    }

    // gap[c]: the need of each band weighted by its r, over the category's need, added in the order of the bands.
    std::map<std::string, double> gaps;
    auto needOfCategory = need.begin();
    for (const auto& entry : soldByCategory) {
        double uncovered = 0.0;
        double total = 0.0;
        for (int b = 0; b < kBands; ++b) {
            uncovered += (*needOfCategory)[b] * r[b];
            total += (*needOfCategory)[b];
        }
        gaps.emplace(entry.first, total > 0.0 ? uncovered / total : 0.0);
        ++needOfCategory;
    }
    return gaps;
}

}  // namespace sm
