#pragma once
// The player's beliefs (docs/detail-observation-belief.md section 3): the priors, the revealed hidden effects and the adopted
// estimates (tasks/m2).
#include <string>
#include <vector>
#include "core/game_data.h"
#include "model/effects.h"

namespace sm {
struct BeliefRow { std::string effectId; double mean = 0.0, sd = 0.0; int evidence = 0; };
struct Beliefs { std::vector<BeliefRow> rows; };   // effectId order
Beliefs initialBeliefs(const GameData& data);      // the observable effects' priors
Coefs believedCoefs(const Beliefs& beliefs);

// An estimate of one effect's coefficient taken into the beliefs (docs/detail-observation-belief.md section 3).
struct Evidence { std::string id; std::string effectId; double b = 0.0, se = 0.0; };
// The beliefs from the priors, the hidden effects revealed by hints (each added with its prior) and the adopted evidence
// (normal-normal update: precision 1/sd^2 + sum 1/se^2). The result does not depend on the order of revealed or evidence.
// Evidence for an effect not in the rows, or with se <= 0, is ignored.
Beliefs beliefsFrom(const GameData& data, const std::vector<std::string>& revealedEffects, const std::vector<Evidence>& evidence);
// 「かなり確か」 (sd / max(|mean|, 1e-3) < 0.25), 「だいたい」 (< 0.6), 「あやふや」.
const char* certaintyLabel(const BeliefRow& row);
}  // namespace sm
