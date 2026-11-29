// The expected units of one product in one day (docs/detail-world-model.md section 4.4): the formula of the unit explanation of
// belief/why.cpp (expectedUnits), with the products of the category not in offShelf taken as on the shelf and in stock.
#include "belief/expectation.h"

#include <array>
#include <map>
#include <string>
#include "model/demand.h"

namespace sm {

namespace {

constexpr int kBands = 3;

// The segment's expected visitors in each band, summed over the districts in id order (as belief/why.cpp does).
std::array<double, kBands> visitsByBand(const GameData& data, const Coefs& coefs, const Causes& causes,
                                        const std::string& segment) {
    std::array<double, kBands> visits{};
    for (const DistrictDef& district : data.districts) {
        for (int band = 0; band < kBands; ++band) visits[band] += expectedVisits(data, coefs, causes, segment, district.id, band);
    }
    return visits;
}

}  // namespace

double expectedProductUnits(const GameData& data, const Coefs& coefs, const Causes& causes, const std::string& productId,
                            const std::set<std::string>& offShelf) {
    const ProductDef* product = data.product(productId);
    if (product == nullptr) return 0.0;
    // Every product of the category on the shelf is taken as in stock.
    std::map<std::string, bool> inStock;
    for (const ProductDef& p : data.products) {
        if (p.category == product->category) inStock[p.id] = offShelf.count(p.id) == 0;
    }
    double units = 0.0;
    for (const SegmentDef& segment : data.segments) {   // id order
        const std::array<double, kBands> visits = visitsByBand(data, coefs, causes, segment.id);
        const std::map<std::string, double> shares = productShares(data, coefs, causes, segment.id, product->category, inStock);
        const auto own = shares.find(product->id);
        const double share = own != shares.end() ? own->second : 0.0;
        // Sum over the segments and the bands of the visitors of the band x the rate of buying the category x the product's
        // share x the units one buyer takes.
        for (int band = 0; band < kBands; ++band) {
            units += visits[band] * categoryRate(data, coefs, causes, segment.id, product->category, band) * share
                     * product->unitsPerBuyer;
        }
    }
    return units;
}

}  // namespace sm
