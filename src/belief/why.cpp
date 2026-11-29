// 「なぜ？」 (docs/detail-observation-belief.md section 4). The believed coefficients turn the observed causes of the two
// days into expectations with the formulas of model/; no true coefficient and no expected value of the world comes here.
#include "belief/why.h"

#include <array>
#include <cmath>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include "model/demand.h"
#include "model/effects.h"

namespace sm {

namespace {

constexpr int kBands = 3;
constexpr int kNoBand = -1;   // the band argument of effectInScope for the targets without a band (as model/demand.cpp passes)

// One effect that the expectation reads, and the name of the cause it reads.
struct EffectUse {
    const EffectDef* effect;
    std::string key;
};

int bandSum(const std::array<int, 3>& bands) { return bands[0] + bands[1] + bands[2]; }

// Whether the effect reaches at least one of the calls that the expectation makes for its target: every segment, with the
// three bands for visit_rate and category_rate and no band for store_attraction and utility (the calls of model/demand.cpp).
bool reaches(const GameData& data, const EffectDef& e, const std::string& category, bool withBand) {
    for (const SegmentDef& segment : data.segments) {
        if (!withBand) {
            if (effectInScope(e, segment.id, category, kNoBand)) return true;
            continue;
        }
        for (int band = 0; band < kBands; ++band) {
            if (effectInScope(e, segment.id, category, band)) return true;
        }
    }
    return false;
}

// The effects that the expectation reads, in effect id order, each with the name of its cause as the calls of model/demand.cpp
// build it: the visits always; the category's rate and the product's utility when a product is given.
std::vector<EffectUse> effectUses(const GameData& data, const std::string& productId, const std::string& category) {
    std::vector<EffectUse> uses;
    for (const EffectDef& e : data.effects) {   // id order: the loader sorts the table by id
        if (e.target == "visit_rate") {
            if (reaches(data, e, "", true)) uses.push_back(EffectUse{&e, sourceKey(e, "", "")});
        } else if (e.target == "store_attraction") {
            if (reaches(data, e, "", false)) uses.push_back(EffectUse{&e, sourceKey(e, "", "")});
        } else if (e.target == "comp_attraction") {
            // The competitors' moves (tasks/m3-rivals): one part for the effect over every competitor (the swap renames its
            // source, so all the competitors' causes take the day's values together).
            if (reaches(data, e, "", false) && !data.competitors.empty()) uses.push_back(EffectUse{&e, sourceKey(e, "", "")});
        } else if (!category.empty() && e.target == "category_rate") {
            if (reaches(data, e, category, true)) uses.push_back(EffectUse{&e, sourceKey(e, "", category)});
        } else if (!productId.empty() && e.target == "utility") {
            if (reaches(data, e, category, false)) uses.push_back(EffectUse{&e, sourceKey(e, productId, category)});
        }
    }
    return uses;
}

// The sequential swap (docs/detail-observation-belief.md section 4.2): x starts as the previous day's causes; the cause of
// each effect, in effect id order, then takes the day's value, and the change of ln f is the effect's part. Zero parts are
// left out. 「その他」 is what is left of ln(now/previous). False when f has no logarithm along the way: nothing is written.
// Sequential swap per effect (docs/detail-observation-belief.md section 4.2): when two effects read the same cause, each one is
// swapped on its own. A copy of the data renames the swapped effects' sources to "now:<source>", and the causes hold both the
// previous value (under the old name) and today's value (under the new name), so the effects not yet swapped still read the
// previous day.
template <typename Expectation>
bool split(WhyResult& out, const GameData& data, const std::vector<EffectUse>& uses, const Causes& previous, const Causes& now,
           Expectation f) {
    GameData swapped = data;
    Causes x = previous;
    for (const auto& [key, value] : now) x["now:" + key] = value;   // today's values for every item an effect reads
    double lnBefore = std::log(f(swapped, x));
    if (!std::isfinite(lnBefore)) return false;
    std::vector<WhyPart> parts;
    double total = 0.0;
    for (const EffectUse& use : uses) {
        for (EffectDef& e : swapped.effects) if (e.id == use.effect->id) e.source = "now:" + e.source;
        const double lnAfter = std::log(f(swapped, x));
        if (!std::isfinite(lnAfter)) return false;
        const double part = lnAfter - lnBefore;
        lnBefore = lnAfter;
        if (part == 0.0) continue;
        parts.push_back(WhyPart{use.effect->id, use.effect->label, part});
        total += part;
    }
    // The competitors' openings (tasks/m3-rivals B2, bug list B25): comp.open is no effect's source, so no swap above reaches
    // it; it takes the day's values last, as one part.
    bool opened = false;
    for (const auto& [key, value] : now) {
        if (key.rfind("comp.open[", 0) != 0) continue;
        const auto before = x.find(key);
        if (before != x.end() && before->second == value) continue;
        x[key] = value;
        opened = true;
    }
    if (opened) {
        const double lnAfter = std::log(f(swapped, x));
        if (!std::isfinite(lnAfter)) return false;
        const double part = lnAfter - lnBefore;
        if (part != 0.0) {
            parts.push_back(WhyPart{"comp.open", "近くの店の開店", part});
            total += part;
        }
    }
    out.parts = std::move(parts);
    out.logOther = std::log(out.now / out.previous) - total;
    return true;
}

std::array<double, kBands> visitsByBand(const GameData& data, const Coefs& coefs, const Causes& x,
                                        const std::string& segment) {
    std::array<double, kBands> visits{};
    for (const DistrictDef& district : data.districts) {
        for (int band = 0; band < kBands; ++band) visits[band] += expectedVisits(data, coefs, x, segment, district.id, band);
    }
    return visits;
}

// The day's expected visitors (all bands, all segments): what the customers are measured against.
double expectedVisitors(const GameData& data, const Coefs& coefs, const Causes& x) {
    double visitors = 0.0;
    for (const SegmentDef& segment : data.segments) {   // id order
        const std::array<double, kBands> visits = visitsByBand(data, coefs, x, segment.id);
        for (int band = 0; band < kBands; ++band) visitors += visits[band];
    }
    return visitors;
}

// The day's expected units of one product: sum over the segments and the bands of the visitors of the band x the rate of
// buying the category x the product's share x the units one buyer takes (docs/detail-world-model.md section 4.4).
double expectedUnits(const GameData& data, const Coefs& coefs, const Causes& x, const ProductDef& product,
                     const std::map<std::string, bool>& inStock) {
    double units = 0.0;
    for (const SegmentDef& segment : data.segments) {   // id order
        const std::array<double, kBands> visits = visitsByBand(data, coefs, x, segment.id);
        const std::map<std::string, double> shares = productShares(data, coefs, x, segment.id, product.category, inStock);
        const auto own = shares.find(product.id);
        const double share = own != shares.end() ? own->second : 0.0;
        for (int band = 0; band < kBands; ++band) {
            units += visits[band] * categoryRate(data, coefs, x, segment.id, product.category, band) * share
                     * product.unitsPerBuyer;
        }
    }
    return units;
}

// The product's row of the day (nullptr: the product was neither sold nor out of stock that day).
const ProductDay* productDay(const ObsLog& log, int day, const std::string& productId) {
    for (const ProductDay& p : log.products) {
        if (p.day == day && p.productId == productId) return &p;
    }
    return nullptr;
}

}  // namespace

WhyResult explainCustomers(const GameData& data, const Beliefs& beliefs, const ObsLog& log, int day) {
    WhyResult out;
    const DaySummary* now = log.summary(day);
    const DaySummary* previous = log.summary(day - 1);
    const DayCauses* nowCauses = log.causesOf(day);
    const DayCauses* previousCauses = log.causesOf(day - 1);
    if (now == nullptr || previous == nullptr || nowCauses == nullptr || previousCauses == nullptr) return out;
    out.now = bandSum(now->customers);
    out.previous = bandSum(previous->customers);
    if (out.now <= 0 || out.previous <= 0) return out;   // a zero value has no ratio
    const Coefs coefs = believedCoefs(beliefs);
    out.available = split(out, data, effectUses(data, "", ""), previousCauses->causes, nowCauses->causes,
                          [&coefs](const GameData& d, const Causes& x) { return expectedVisitors(d, coefs, x); });
    return out;
}

WhyResult explainProductUnits(const GameData& data, const Beliefs& beliefs, const ObsLog& log, int day,
                              const std::string& productId) {
    WhyResult out;
    const ProductDef* product = data.product(productId);
    const DaySummary* now = log.summary(day);
    const DaySummary* previous = log.summary(day - 1);
    const DayCauses* nowCauses = log.causesOf(day);
    const DayCauses* previousCauses = log.causesOf(day - 1);
    if (product == nullptr || now == nullptr || previous == nullptr || nowCauses == nullptr || previousCauses == nullptr) {
        return out;
    }
    const ProductDay* soldNow = productDay(log, day, productId);
    const ProductDay* soldBefore = productDay(log, day - 1, productId);
    out.now = soldNow != nullptr ? bandSum(soldNow->sold) : 0;
    out.previous = soldBefore != nullptr ? bandSum(soldBefore->sold) : 0;
    if (out.now <= 0 || out.previous <= 0) return out;   // a zero value has no ratio
    // Every product of the category counts as on the shelf on both days: the stock is not part of the explanation.
    std::map<std::string, bool> inStock;
    for (const ProductDef& p : data.products) {
        if (p.category == product->category) inStock[p.id] = true;
    }
    const Coefs coefs = believedCoefs(beliefs);
    out.available = split(out, data, effectUses(data, product->id, product->category), previousCauses->causes, nowCauses->causes,
                          [&coefs, product, &inStock](const GameData& d, const Causes& x) {
                              return expectedUnits(d, coefs, x, *product, inStock);
                          });
    return out;
}

}  // namespace sm
