#pragma once
// The effect table's evaluation (docs/detail-world-model.md section 3). Pure functions: coefficients come in as Coefs, cause values
// as Causes. world/ passes the true coefficients, belief/ the believed ones.
#include <map>
#include <string>
#include "core/game_data.h"

namespace sm {

using Coefs = std::map<std::string, double>;    // effect id -> coefficient (missing: 0)
using Causes = std::map<std::string, double>;   // source name -> value (missing: 0). Per-item sources use "price.ratio[u_001]".

// The value one effect adds to its target: linear b*x, log b*ln(max(x,1e-6)/ref), saturate b*(1-exp(-x/scale)),
// threshold (x >= line ? b : 0). Unknown forms add 0 (data validation rejects them).
double effectValue(const EffectDef& e, double coef, double x);
// Whether e applies to the segment / category / band (empty scope or "*" matches all; an empty argument matches only "all" scopes).
bool effectInScope(const EffectDef& e, const std::string& segment, const std::string& category, int band);
// The source name of e for an item: e.source with "[p]" replaced by "[<productId>]", "[c]" by "[<categoryId>]" and "[d]" by
// "[<districtId>]" (tasks/m1-flyer) and "[k]" by "[<competitorId>]" (tasks/m3-compete).
std::string sourceKey(const EffectDef& e, const std::string& productId, const std::string& categoryId,
                      const std::string& districtId = std::string(), const std::string& competitorId = std::string());
// Sum over the effects with this target in scope, in effect id order: effectValue(e, coefs[e.id], causes[sourceKey(...)]),
// times the segment's priceSens for an effect with segmentScale "priceSens" (B1).
// districtId: the district of a visit_rate call (model/demand.cpp), for the sources with "[d]"; competitorId: the competitor
// of a comp_attraction call, for the sources with "[k]".
double targetSum(const GameData& data, const Coefs& coefs, const Causes& causes, const std::string& target,
                 const std::string& segment, const std::string& category, const std::string& productId, int band,
                 const std::string& districtId = std::string(), const std::string& competitorId = std::string());

}  // namespace sm
