#pragma once
// The automatic morning (the headless policies, the capture scenes and the desk's 「おまかせ発注」): orders and, for
// randomPrices, a few price moves, made only through the commands like a player.
#include <cstdint>
#include "sim/public.h"

namespace sm {
// Orders each product on the shelf (tasks/m1-assort) from its cheaper supplier of the day without a stockout (m3-supply) up to about (lead days + 2) days of its last 7 days' sales (at least 3 a day), in product id order.
void autoMorning(Game& game, bool randomPrices, std::uint64_t seed);
}
