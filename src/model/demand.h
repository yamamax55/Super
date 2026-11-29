#pragma once
// Expected demand (docs/detail-world-model.md section 4) without random draws. world/ draws around these expectations;
// belief/ uses them as they are.
#include <map>
#include <string>
#include <vector>
#include "model/effects.h"

namespace sm {

double bandHours(const StoreDef& store, int band);   // morning [open,12:00), afternoon 12-17, evening [17:00,close); never negative
double bandHours(int openMinute, int closeMinute, int band);   // the same for given business hours
// The cause holding the band's hours of the day (observable; tasks/m1-staff): "store.hours[<band>]".
std::string hoursCause(int band);
// Expected visitors of the segment from the district in the band: households * exp(base + visit effects) * hours * share,
// hours: the cause hoursCause(band) when the table has it, else the store's,
// share = exp(A_self) / (exp(A_self) + exp(outside)), A_self = baseAttraction + store_attraction effects.
double expectedVisits(const GameData& data, const Coefs& coefs, const Causes& causes, const std::string& segment,
                      const std::string& district, int band);
// The probability that a visitor of the segment buys in the category: min(0.95, exp(base + category effects)).
double categoryRate(const GameData& data, const Coefs& coefs, const Causes& causes, const std::string& segment,
                    const std::string& category, int band);
// The logit shares of the products on the shelf (inStock[productId] true) in the category for the segment, with the
// "do not buy" option u0. Products not in stock get 0. Returned in product id order of the category.
std::map<std::string, double> productShares(const GameData& data, const Coefs& coefs, const Causes& causes,
                                            const std::string& segment, const std::string& category,
                                            const std::map<std::string, bool>& inStock);

}  // namespace sm
