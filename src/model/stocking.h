#pragma once
// The shelf's gap (docs/detail-world-model.md section 5.2): how much of each category the stocking staff could not keep up with.
#include <array>
#include <map>
#include <string>

namespace sm {

// need[c][b] = soldByCategory[c][b] x secPerUnit[c] (seconds; a category without secPerUnit needs nothing);
// cap[b] = stockers[b] x hours[b] x 3600. The band's shortfall r[b] = max(0, 1 - cap[b] / need[b]) with need[b] the sum of
// need[c][b] over the categories, and 0 when need[b] is 0. gap[c] = sum over b of need[c][b] r[b], divided by the sum over b
// of need[c][b]; 0 when the category needs nothing. One entry per category of soldByCategory, in id order (the map's).
std::map<std::string, double> shelfGaps(const std::map<std::string, std::array<int, 3>>& soldByCategory,
                                        const std::map<std::string, double>& secPerUnit, const std::array<int, 3>& stockers,
                                        const std::array<double, 3>& hours);

}  // namespace sm
