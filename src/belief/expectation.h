#pragma once
// The expected units of one product in one day under given coefficients and causes (all segments, districts and bands; the
// products of the category on the shelf are those not in offShelf, all in stock: tasks/m1-assort review). Shared by
// 「もし〜なら」 and the experiments' conversions. Pure: no state, no draw. 0 for a product off the shelf.
#include <set>
#include <string>
#include "model/effects.h"

namespace sm {
double expectedProductUnits(const GameData& data, const Coefs& coefs, const Causes& causes, const std::string& productId,
                            const std::set<std::string>& offShelf = {});
}
