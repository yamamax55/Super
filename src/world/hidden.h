#pragma once
// Hidden causes (docs/detail-world-model.md section 3.4; tasks/m2): values made again from the seed and the day, never saved,
// never observed. world/ and sim/ only.
#include <cstdint>
#include <map>
#include <string>
#include <vector>
#include "core/game_data.h"
#include "model/effects.h"
#include "world/true_params.h"

namespace sm {

// One hidden event of assets/events.json.
//   fixed window: active for from <= day <= to.
//   chance: a start on day d when uniform(seed, "hidden", id, d) < chance; active on d .. d + duration - 1. For "hidden.tv[p]"
//   the product is products[draw(seed, "hidden2", id, d) % products.size()] of the start day (the latest start wins).
struct HiddenEventDef {
    std::string id, source, effectId;          // source: "hidden.construction" or "hidden.tv[p]"
    int from = -1, to = -1;                    // fixed window (from >= 0)
    double chance = 0.0; int duration = 0;     // chance events (chance > 0)
    std::vector<std::string> products;         // the candidates of a [p] source
    bool decoy = false;                        // a decoy of the inquiry: its effect's true coefficient is 0 (world/ only)
};
// assets/events.json ({"events":[...]}); problems are appended (missing file: no events, no problem).
std::vector<HiddenEventDef> loadHiddenEvents(const std::string& dir, std::vector<std::string>& problems);
// The hidden causes of the day (source keys with "[p]" replaced by the product id), value 1 when active.
Causes hiddenCausesOf(const std::vector<HiddenEventDef>& events, std::uint64_t seed, int day);
// The effect ids of the events active on the day (id order), for the hints.
std::vector<std::string> activeHiddenEffects(const std::vector<HiddenEventDef>& events, std::uint64_t seed, int day);
// Sets the true coefficient of every decoy event's effect to 0 (M2 review P1: the decoy mark lives in events.json, read by world/
// and sim/ only, never in the effect's id).
void zeroDecoys(TrueParams& truth, const std::vector<HiddenEventDef>& events);

}  // namespace sm
