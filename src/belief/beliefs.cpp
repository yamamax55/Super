// The player's beliefs (docs/detail-observation-belief.md section 3): the priors, the hidden effects that the hints revealed
// and the estimates taken in. No true coefficient comes here.
#include "belief/beliefs.h"

#include <algorithm>
#include <cmath>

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

Beliefs beliefsFrom(const GameData& data, const std::vector<std::string>& revealedEffects, const std::vector<Evidence>& evidence) {
    Beliefs beliefs = initialBeliefs(data);
    // A hidden effect that a hint revealed joins the picture with its prior, once: the table is walked in id order, so neither
    // the order and the repeats of the hints nor an id that is not in the table (or is already in the picture) change anything.
    for (const EffectDef& e : data.effects) {
        if (e.observable) continue;
        if (std::find(revealedEffects.begin(), revealedEffects.end(), e.id) == revealedEffects.end()) continue;
        beliefs.rows.push_back(BeliefRow{e.id, e.priorMean, e.priorSd});
    }
    std::stable_sort(beliefs.rows.begin(), beliefs.rows.end(),
                     [](const BeliefRow& a, const BeliefRow& b) { return a.effectId < b.effectId; });
    // The estimates that can be taken in, in the order of their ids (the ties broken by the effect and the spread), so that the
    // sums below do not depend on the order the estimates were passed in.
    std::vector<const Evidence*> ordered;
    for (const Evidence& e : evidence) {
        if (!(e.se > 0.0)) continue;   // an estimate without a usable spread is ignored
        ordered.push_back(&e);
    }
    std::sort(ordered.begin(), ordered.end(), [](const Evidence* a, const Evidence* b) {
        if (a->id != b->id) return a->id < b->id;
        if (a->effectId != b->effectId) return a->effectId < b->effectId;
        return a->se < b->se;
    });
    // The normal-normal update, row by row: prec = 1/sd^2 + sum 1/se^2, mean = (mean/sd^2 + sum b/se^2) / prec, sd = 1/sqrt(prec).
    // A row whose prior has no spread is not moved; an estimate of an effect without a row is left out.
    for (BeliefRow& row : beliefs.rows) {
        if (!(row.sd > 0.0)) continue;
        double prec = 1.0 / (row.sd * row.sd);
        double weighted = row.mean / (row.sd * row.sd);
        int taken = 0;
        for (const Evidence* e : ordered) {
            if (e->effectId != row.effectId) continue;
            prec += 1.0 / (e->se * e->se);
            weighted += e->b / (e->se * e->se);
            ++taken;
        }
        if (taken == 0) continue;
        row.mean = weighted / prec;
        row.sd = 1.0 / std::sqrt(prec);
        row.evidence = taken;
    }
    return beliefs;
}

const char* certaintyLabel(const BeliefRow& row) {
    // The spread against the size of the mean: under a quarter "quite certain", under 0.6 "roughly", otherwise "vague".
    const double spread = row.sd / std::max(std::abs(row.mean), 1e-3);
    if (spread < 0.25) return "かなり確か";
    if (spread < 0.6) return "だいたい";
    return "あやふや";
}

}  // namespace sm
