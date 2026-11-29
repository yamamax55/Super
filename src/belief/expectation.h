#pragma once
// The expected units of one product in one day under given coefficients and causes (all segments, districts and bands; the
// shelf is taken as full). Shared by 「もし〜なら」 and the experiments' conversions. Pure: no state, no draw.
#include <string>
#include "model/effects.h"

namespace sm {
double expectedProductUnits(const GameData& data, const Coefs& coefs, const Causes& causes, const std::string& productId);
}
