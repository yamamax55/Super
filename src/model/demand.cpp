#include "model/demand.h"

#include <algorithm>
#include <cmath>

namespace sm {

namespace {

constexpr int kNoBand = -1;   // the band argument of targetSum for the targets that have no band

const SegmentDef* findSegment(const GameData& data, const std::string& id) {
    for (const SegmentDef& s : data.segments) {
        if (s.id == id) return &s;
    }
    return nullptr;
}

// The households of the segment in the district; 0 when the district or the segment is not listed.
double households(const GameData& data, const std::string& districtId, const std::string& segmentId) {
    for (const DistrictDef& d : data.districts) {
        if (d.id != districtId) continue;
        const auto it = d.households.find(segmentId);
        return it != d.households.end() ? it->second : 0.0;
    }
    return 0.0;
}

bool onShelf(const std::map<std::string, bool>& inStock, const std::string& productId) {
    const auto it = inStock.find(productId);
    return it != inStock.end() && it->second;
}

}  // namespace

double bandHours(int openMinute, int closeMinute, int band) {
    switch (band) {
        case 0: return std::max(0, 12 * 60 - openMinute) / 60.0;
        case 1: return 5.0;   // the afternoon is fixed
        case 2: return std::max(0, closeMinute - 17 * 60) / 60.0;
        default: return 0.0;
    }
}

double bandHours(const StoreDef& store, int band) { return bandHours(store.openMinute, store.closeMinute, band); }

std::string hoursCause(int band) { return "store.hours[" + std::to_string(band) + "]"; }

double expectedVisits(const GameData& data, const Coefs& coefs, const Causes& causes, const std::string& segment,
                      const std::string& district, int band) {
    const auto dayHours = causes.find(hoursCause(band));
    const double hours = dayHours != causes.end() ? dayHours->second : bandHours(data.store, band);
    const double homes = households(data, district, segment);
    // No band, no hours or no households: no visitors (docs/detail-world-model.md section 4.7).
    if (band < 0 || band > 2 || hours <= 0.0 || homes <= 0.0) return 0.0;
    const SegmentDef* seg = findSegment(data, segment);
    if (seg == nullptr) return 0.0;
    const double rate = seg->baseVisit[band] + targetSum(data, coefs, causes, "visit_rate", segment, "", "", band);
    const double self = std::exp(data.store.baseAttraction
                                 + targetSum(data, coefs, causes, "store_attraction", segment, "", "", kNoBand));
    const double share = self / (self + std::exp(data.store.outsideAttraction));
    return homes * std::exp(rate) * hours * share;
}

double categoryRate(const GameData& data, const Coefs& coefs, const Causes& causes, const std::string& segment,
                    const std::string& category, int band) {
    double base = 0.0;
    if (const SegmentDef* seg = findSegment(data, segment)) {
        const auto it = seg->baseCategory.find(category);
        if (it != seg->baseCategory.end()) base = it->second;
    }
    const double effects = targetSum(data, coefs, causes, "category_rate", segment, category, "", band);
    return std::min(0.95, std::exp(base + effects));
}

std::map<std::string, double> productShares(const GameData& data, const Coefs& coefs, const Causes& causes,
                                            const std::string& segment, const std::string& category,
                                            const std::map<std::string, bool>& inStock) {
    const CategoryDef* cat = data.category(category);
    double denom = std::exp(cat != nullptr ? cat->u0 : 0.0);
    std::vector<double> weights;   // exp(utility) of the products on the shelf, in product id order
    for (const ProductDef& p : data.products) {
        if (p.category != category || !onShelf(inStock, p.id)) continue;
        const double utility = p.baseUtility + targetSum(data, coefs, causes, "utility", segment, category, p.id, kNoBand);
        weights.push_back(std::exp(utility));
        denom += weights.back();
    }
    std::map<std::string, double> shares;   // keyed by product id, so the map iterates in product id order
    std::size_t next = 0;
    for (const ProductDef& p : data.products) {
        if (p.category != category) continue;
        shares[p.id] = onShelf(inStock, p.id) ? weights[next++] / denom : 0.0;
    }
    return shares;
}

}  // namespace sm
