// The true world's state: stock lots and arriving orders (docs/detail-world-model.md section 5.1).
#include "world/state.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <map>
#include "model/demand.h"

namespace sm {

namespace {

// The order of WorldState::lots: productId, then receivedDay.
bool lotBefore(const Lot& a, const Lot& b) {
    return a.productId < b.productId || (a.productId == b.productId && a.receivedDay < b.receivedDay);
}

}  // namespace

int stockOf(const WorldState& w, const std::string& productId) {
    int qty = 0;
    for (const Lot& lot : w.lots)
        if (lot.productId == productId) qty += lot.qty;
    return qty;
}

void receiveOrders(const GameData& data, WorldState& w) {
    std::vector<const Order*> arriving;
    for (const Order& order : w.orders)
        if (order.arriveDay == w.day) arriving.push_back(&order);
    std::stable_sort(arriving.begin(), arriving.end(),
                     [](const Order* a, const Order* b) { return a->orderNo < b->orderNo; });
    for (const Order* order : arriving) {
        const ProductDef* p = data.product(order->productId);
        // Nothing becomes a lot for a product missing from the data, or for no units.
        if (p == nullptr || order->qty <= 0) continue;
        Lot lot;
        lot.productId = order->productId;
        lot.qty = order->qty;
        lot.receivedDay = w.day;
        lot.expiryDay = p->shelfLifeDays == 0 ? INT_MAX : w.day + p->shelfLifeDays;
        lot.unitCost = unitCost(*p);
        // After the lots that are as old or older: the lots that came first stay first.
        w.lots.insert(std::upper_bound(w.lots.begin(), w.lots.end(), lot, lotBefore), lot);
    }
    // Every order of today is spent, with a lot or without.
    w.orders.erase(std::remove_if(w.orders.begin(), w.orders.end(),
                                  [&](const Order& order) { return order.arriveDay == w.day; }),
                   w.orders.end());
}

std::vector<Discard> discardExpired(WorldState& w) {
    std::map<std::string, Discard> byProduct;   // productId order
    for (auto it = w.lots.begin(); it != w.lots.end();) {
        if (it->expiryDay >= w.day) {
            ++it;
            continue;
        }
        Discard& d = byProduct[it->productId];
        d.productId = it->productId;
        d.qty += it->qty;
        d.cost += static_cast<Yen>(it->qty) * it->unitCost;
        it = w.lots.erase(it);
    }
    std::vector<Discard> discarded;
    for (const auto& entry : byProduct) discarded.push_back(entry.second);
    return discarded;
}

int takeUnits(WorldState& w, const std::string& productId, int qty, Yen& costOut) {
    // lots are in productId, then receivedDay order, so the lots of the product come oldest first.
    // Nothing is asked (qty 0 or less): nothing is taken.
    int taken = 0;
    for (auto it = w.lots.begin(); it != w.lots.end() && taken < qty;) {
        if (it->productId != productId || it->qty <= 0) {
            ++it;
            continue;
        }
        const int t = std::min(qty - taken, it->qty);
        it->qty -= t;
        taken += t;
        costOut += static_cast<Yen>(t) * it->unitCost;
        if (it->qty == 0)
            it = w.lots.erase(it);
        else
            ++it;
    }
    return taken;
}

Yen unitCost(const ProductDef& p) {
    return static_cast<Yen>(std::llround(static_cast<double>(p.basePrice) * p.costRate));
}

double worldBandHours(const WorldState& w, int band) { return bandHours(w.openMinute, w.closeMinute, band); }

int minStaffNeeded(const std::array<int, 3>& registers, const std::array<double, 3>& hours, int maxHoursPerDay) {
    std::array<int, 3> n{};
    for (int b = 0; b < 3; ++b) {
        n[b] = hours[b] > 0.0 ? std::max(0, registers[b]) : 0;
        if (n[b] > 0 && hours[b] > maxHoursPerDay) return INT_MAX;
    }
    // Whether one person can work these bands in a day. A person works one band, two or all three.
    const auto fits = [&](bool b0, bool b1, bool b2) {
        return (b0 ? hours[0] : 0.0) + (b1 ? hours[1] : 0.0) + (b2 ? hours[2] : 0.0) <= maxHoursPerDay;
    };
    const int all = fits(true, true, true) ? std::min({n[0], n[1], n[2]}) : 0;
    int best = INT_MAX;
    for (int x012 = 0; x012 <= all; ++x012) {
        const int max01 = fits(true, true, false) ? std::min(n[0], n[1]) - x012 : 0;
        for (int x01 = 0; x01 <= max01; ++x01) {
            const int max02 = fits(true, false, true) ? std::min(n[0] - x012 - x01, n[2] - x012) : 0;
            for (int x02 = 0; x02 <= max02; ++x02) {
                const int max12 = fits(false, true, true) ? std::min(n[1] - x012 - x01, n[2] - x012 - x02) : 0;
                for (int x12 = 0; x12 <= max12; ++x12) {
                    const int r0 = n[0] - x012 - x01 - x02, r1 = n[1] - x012 - x01 - x12, r2 = n[2] - x012 - x02 - x12;
                    if (r0 < 0 || r1 < 0 || r2 < 0) continue;
                    best = std::min(best, x012 + x01 + x02 + x12 + r0 + r1 + r2);
                }
            }
        }
    }
    return best;
}

}  // namespace sm
