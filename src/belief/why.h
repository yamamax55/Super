#pragma once
// 「なぜ？」 (docs/detail-observation-belief.md section 4): the change of a value from the previous day split into the believed
// effects of the observed causes, in effect id order (sequential swap), with the rest as 「その他」.
#include <string>
#include <vector>
#include "belief/beliefs.h"
#include "observe/obs_log.h"

namespace sm {
struct WhyPart { std::string effectId; std::string label; double logContribution = 0.0; };
struct WhyResult {
    bool available = false;      // false: no previous day, or a zero value
    double previous = 0, now = 0;
    std::vector<WhyPart> parts;  // effect id order; zero parts left out
    double logOther = 0.0;       // ln(now/previous) - sum of the parts
};
// The day's customers (all bands) against the previous day: visit_rate and store_attraction effects.
WhyResult explainCustomers(const GameData& data, const Beliefs& beliefs, const ObsLog& log, int day);
// One product's units against the previous day: the visit, category and utility effects.
WhyResult explainProductUnits(const GameData& data, const Beliefs& beliefs, const ObsLog& log, int day, const std::string& productId);
}  // namespace sm
