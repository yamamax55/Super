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
        int recent = 0, n = 0;
        for (auto it = log.products.rbegin(); it != log.products.rend() && n < 400; ++it, ++n)
            if (it->productId == p.id && it->day >= store.day - 7) recent += it->sold[0] + it->sold[1] + it->sold[2];
        const double perDay = std::max(3.0, recent / 7.0);
        int onOrder = 0;
        for (const auto& o : store.orders) if (o.productId == p.id) onOrder += o.qty;
        const SupplierDef* s = data.supplier(p.supplier);
        const int target = static_cast<int>(perDay * ((s ? s->leadDays : 1) + 2));
        int need = target - store.stock.at(p.id) - onOrder;
        if (need <= 0 || !s) continue;
        need = ((need + s->minQty - 1) / s->minQty) * s->minQty;
        placeOrder(game, p.id, need);
    }
    if (randomPrices) {
        for (const auto& p : data.products) {
            const double u = uniform(seed, "policy", p.id, store.day);
            if (u < 0.05) setPrice(game, p.id, static_cast<Yen>(p.basePrice * (0.8 + 0.4 * uniform(seed, "policy2", p.id, store.day))));
        }
    }
}


}  // namespace sm
