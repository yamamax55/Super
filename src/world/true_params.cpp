// The true coefficients (docs/detail-world-model.md section 3.4). world/ and sim/ only: never passed to observe/, belief/ or ui/.
#include "world/true_params.h"

#include "core/rng.h"

namespace sm {

TrueParams makeTrueParams(const GameData& data, std::uint64_t seed) {
    TrueParams truth;
    for (const EffectDef& e : data.effects) {   // id order
        const bool decoy = e.id.rfind("eff_decoy_", 0) == 0;
        // The decoys of the inquiry (eff_decoy_*, tasks/m2) move nothing: their true coefficient is 0, whatever the prior says.
        truth.coefs[e.id] = decoy ? 0.0 : e.priorMean + e.priorSd * normal(seed, "coef", e.id, 0);
    }
    return truth;
}

}  // namespace sm
