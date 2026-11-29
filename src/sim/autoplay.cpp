#include "sim/autoplay.h"

#include <algorithm>

#include "core/rng.h"

namespace sm {

// keep: order each product up to about three days of its recent sales (no price change). random: the same orders, and on each
// morning a few price tags moved by up to 20% (draw "policy"). Both only through the commands, like a player.
void autoMorning(Game& game, bool randomPrices, std::uint64_t seed) {
    const GameData& data = gameData(game);
    const VisibleStore store = visibleStore(game);
    const ObsLog& log = observations(game);
    for (const auto& p : data.products) {
        if (store.offShelf.count(p.id) != 0) continue;   // nothing to sell off the shelf (tasks/m1-assort)
        // The last 7 days' sales over the days on record (fewer than 7 at the start), at least 3 a day.
        int recent = 0;
        for (const auto& d : log.products)
            if (d.productId == p.id && d.day >= store.day - 7) recent += d.sold[0] + d.sold[1] + d.sold[2];
        const int daysOnRecord = std::min(7, static_cast<int>(log.days.size()));
        const double perDay = std::max(3.0, daysOnRecord > 0 ? static_cast<double>(recent) / daysOnRecord : 3.0);
        int onOrder = 0;
        for (const auto& o : store.orders) if (o.productId == p.id) onOrder += o.qty;
        // The supplier with today's lower unit cost among those without a stockout, the main one on a tie (tasks/m3-supply):
        // the second one during a price rise or a stockout of the main one. Neither: no order.
        std::string chosen;
        Yen best = 0;
        for (const std::string& id : {p.supplier, p.altSupplier}) {
            const SupplierDef* candidate = id.empty() ? nullptr : data.supplier(id);
            if (!candidate || supplyStopped(data.supply, id, store.day)) continue;
            const Yen cost = orderUnitCost(p.basePrice, p.costRate, candidate->costFactor, supplyPriceFactor(data.supply, id, store.day));
            if (chosen.empty() || cost < best) { chosen = id; best = cost; }
        }
        if (chosen.empty()) continue;
        const SupplierDef* s = data.supplier(chosen);
        const int target = static_cast<int>(perDay * ((s ? s->leadDays : 1) + 2));
        int need = target - store.stock.at(p.id) - onOrder;
        if (need <= 0 || !s) continue;
        need = ((need + s->minQty - 1) / s->minQty) * s->minQty;
        placeOrder(game, p.id, need, chosen);
    }
    if (randomPrices) {
        for (const auto& p : data.products) {
            const double u = uniform(seed, "policy", p.id, store.day);
            if (u < 0.05) setPrice(game, p.id, static_cast<Yen>(p.basePrice * (0.8 + 0.4 * uniform(seed, "policy2", p.id, store.day))));
        }
    }
}


}  // namespace sm
