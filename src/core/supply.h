#pragma once
// The supplier events: a price rise or a stockout of a supplier over a span of days (tasks/m3-supply).
#include <cstdint>
#include <string>
#include <vector>

namespace sm {

// The same alias as core/game_data.h, which includes this header (the commander's fix: the worker's include of
// core/game_data.h made the two headers include each other).
using Yen = std::int64_t;

// A supplier event (tasks/m3-supply): from day to day (both included), a price rise by factor or a stockout.
struct SupplyEvent {
    std::string id, supplierId, kind;   // kind: "price" | "stockout"
    int from = 0, to = 0;               // days, both included
    double factor = 1.0;                // the price rise (kind "price" only)
};

// The product of the factors of the price events of the supplier on the day (1 without one), in the order of the events.
double supplyPriceFactor(const std::vector<SupplyEvent>& events, const std::string& supplierId, int day);

// Whether a stockout event of the supplier covers the day.
bool supplyStopped(const std::vector<SupplyEvent>& events, const std::string& supplierId, int day);

// The events that start on the day / that ended the day before (day == to + 1), in the order of the events.
std::vector<const SupplyEvent*> supplyEventsStarting(const std::vector<SupplyEvent>& events, int day);
std::vector<const SupplyEvent*> supplyEventsEnded(const std::vector<SupplyEvent>& events, int day);

// The unit cost of an order: round(basePrice x costRate x supplierFactor x priceFactor) with std::llround, at least 0.
// With both factors 1 it equals round(basePrice x costRate), the cost before stage D.
Yen orderUnitCost(Yen basePrice, double costRate, double supplierFactor, double priceFactor);

// The problems of the events, in their order: an empty or duplicate id, an unknown supplier (not in supplierIds), an
// unknown kind, from < 0, to < from, a price event with factor 0 or less. Each problem is one English line starting with
// "supply event \"<id>\": ". Empty: none.
std::vector<std::string> supplyProblems(const std::vector<SupplyEvent>& events, const std::vector<std::string>& supplierIds);

}  // namespace sm
