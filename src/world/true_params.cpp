// The true coefficients (docs/detail-world-model.md section 3.4). world/ and sim/ only: never passed to observe/, belief/ or ui/.
#include "world/true_params.h"

#include "core/rng.h"

namespace sm {

TrueParams makeTrueParams(const GameData& data, std::uint64_t seed) {
    TrueParams truth;
    for (const EffectDef& e : data.effects) {   // id order
        truth.coefs[e.id] = e.priorMean + e.priorSd * normal(seed, "coef", e.id, 0);
    }
    return truth;
}

}  // namespace sm
