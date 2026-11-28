#pragma once
// The player's beliefs (docs/detail-observation-belief.md section 3; MVP: the priors only, no updates yet).
#include <string>
#include <vector>
#include "core/game_data.h"
#include "model/effects.h"

namespace sm {
struct BeliefRow { std::string effectId; double mean = 0.0, sd = 0.0; };
struct Beliefs { std::vector<BeliefRow> rows; };   // effectId order
Beliefs initialBeliefs(const GameData& data);      // the observable effects' priors
Coefs believedCoefs(const Beliefs& beliefs);
}  // namespace sm
