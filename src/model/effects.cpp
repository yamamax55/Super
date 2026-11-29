#include "model/effects.h"

#include <algorithm>
#include <cmath>

namespace sm {

double effectValue(const EffectDef& e, double coef, double x) {
    if (e.form == "linear") return coef * x;
    if (e.form == "log") return coef * std::log(std::max(x, 1e-6) / e.ref);
    if (e.form == "saturate") return coef * (1.0 - std::exp(-x / e.scale));
    if (e.form == "threshold") return x >= e.line ? coef : 0.0;
    return 0.0;
}

namespace {

// Whether one dimension of the scope covers the value. An empty scope, or one holding "*", covers everything, the empty
// value included. A listed scope covers its values only: the empty value (the dimension does not apply to the call) falls
// outside it.
bool scopeCovers(const std::vector<std::string>& scope, const std::string& value) {
    if (scope.empty() || std::find(scope.begin(), scope.end(), "*") != scope.end()) return true;
    return !value.empty() && std::find(scope.begin(), scope.end(), value) != scope.end();
}

void replaceAll(std::string& text, const std::string& from, const std::string& to) {
    for (std::size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + to.size())) {
        text.replace(at, from.size(), to);
    }
}

}  // namespace

bool effectInScope(const EffectDef& e, const std::string& segment, const std::string& category, int band) {
    // A negative band is the empty value: the target has no band (store_attraction, utility).
    return scopeCovers(e.scopeSegments, segment) && scopeCovers(e.scopeCategories, category)
        && scopeCovers(e.scopeBands, band >= 0 ? std::to_string(band) : std::string());
}

std::string sourceKey(const EffectDef& e, const std::string& productId, const std::string& categoryId,
                      const std::string& districtId, const std::string& competitorId) {
    std::string key = e.source;
    replaceAll(key, "[p]", "[" + productId + "]");
    replaceAll(key, "[c]", "[" + categoryId + "]");
    replaceAll(key, "[d]", "[" + districtId + "]");
    replaceAll(key, "[k]", "[" + competitorId + "]");
    return key;
}

double targetSum(const GameData& data, const Coefs& coefs, const Causes& causes, const std::string& target,
                 const std::string& segment, const std::string& category, const std::string& productId, int band,
                 const std::string& districtId, const std::string& competitorId) {
    // The segment's price sensitivity (B1): 1 for no segment or one not listed.
    double priceSens = 1.0;
    for (const SegmentDef& s : data.segments) {
        if (s.id == segment) priceSens = s.priceSens;
    }
    double sum = 0.0;
    for (const EffectDef& e : data.effects) {   // id order: the loader sorts the table by id
        if (e.target != target || !effectInScope(e, segment, category, band)) continue;
        const auto coef = coefs.find(e.id);
        const auto x = causes.find(sourceKey(e, productId, category, districtId, competitorId));
        const double term = effectValue(e, coef != coefs.end() ? coef->second : 0.0, x != causes.end() ? x->second : 0.0);
        sum += e.segmentScale == "priceSens" ? priceSens * term : term;
    }
    return sum;
}

}  // namespace sm
