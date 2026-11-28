// The player's beliefs (docs/detail-observation-belief.md section 3; MVP: the priors only, no updates yet).
#include "belief/beliefs.h"

namespace sm {

Beliefs initialBeliefs(const GameData& data) {
    Beliefs beliefs;
    for (const EffectDef& e : data.effects) {   // id order: the loader sorts the table by id
        if (!e.observable) continue;            // the effects nobody has seen yet stay out of the picture
        beliefs.rows.push_back(BeliefRow{e.id, e.priorMean, e.priorSd});
    }
    return beliefs;
}

Coefs believedCoefs(const Beliefs& beliefs) {
    Coefs coefs;
    for (const BeliefRow& row : beliefs.rows) coefs[row.effectId] = row.mean;
    return coefs;
}

}  // namespace sm
