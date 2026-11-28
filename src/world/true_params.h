#pragma once
// The true coefficients (docs/detail-world-model.md section 3.4). world/ and sim/ only: never passed to observe/, belief/ or ui/.
#include <cstdint>
#include "model/effects.h"

namespace sm {
struct TrueParams { Coefs coefs; };
// beta_true(e) = priorMean + priorSd * normal(seed, "coef", e.id, 0). Never saved: made again from the seed and the data.
TrueParams makeTrueParams(const GameData& data, std::uint64_t seed);
}  // namespace sm
