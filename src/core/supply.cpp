#include "core/supply.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <set>

namespace sm {

double supplyPriceFactor(const std::vector<SupplyEvent>& events, const std::string& supplierId, int day) {
    double factor = 1.0;
    for (const SupplyEvent& e : events) {
        if (e.kind == "price" && e.supplierId == supplierId && e.from <= day && day <= e.to)
            factor *= e.factor;
    }
    return factor;
}

bool supplyStopped(const std::vector<SupplyEvent>& events, const std::string& supplierId, int day) {
    for (const SupplyEvent& e : events) {
        if (e.kind == "stockout" && e.supplierId == supplierId && e.from <= day && day <= e.to)
            return true;
    }
    return false;
}

std::vector<const SupplyEvent*> supplyEventsStarting(const std::vector<SupplyEvent>& events, int day) {
    std::vector<const SupplyEvent*> out;
    for (const SupplyEvent& e : events) {
        if (e.from == day)
            out.push_back(&e);
    }
    return out;
}

std::vector<const SupplyEvent*> supplyEventsEnded(const std::vector<SupplyEvent>& events, int day) {
    std::vector<const SupplyEvent*> out;
    for (const SupplyEvent& e : events) {
        // Wide arithmetic: to + 1 must not run over the top of int.
        if (static_cast<std::int64_t>(e.to) + 1 == day)
            out.push_back(&e);
    }
    return out;
}

Yen orderUnitCost(Yen basePrice, double costRate, double supplierFactor, double priceFactor) {
    // The factors are multiplied in this order (the game must stay deterministic).
    const double value = static_cast<double>(basePrice) * costRate * supplierFactor * priceFactor;
    return std::max<Yen>(0, static_cast<Yen>(std::llround(value)));
}

std::vector<std::string> supplyProblems(const std::vector<SupplyEvent>& events, const std::vector<std::string>& supplierIds) {
    std::vector<std::string> problems;
    std::set<std::string> seen;
    for (const SupplyEvent& e : events) {
        const std::string prefix = "supply event \"" + e.id + "\": ";
        if (e.id.empty())
            problems.push_back(prefix + "the id is empty");
        else if (!seen.insert(e.id).second)
            problems.push_back(prefix + "the id is a duplicate");
        if (std::find(supplierIds.begin(), supplierIds.end(), e.supplierId) == supplierIds.end())
            problems.push_back(prefix + "unknown supplier \"" + e.supplierId + "\"");
        if (e.kind != "price" && e.kind != "stockout")
            problems.push_back(prefix + "unknown kind \"" + e.kind + "\"");
        if (e.from < 0)
            problems.push_back(prefix + "from (" + std::to_string(e.from) + ") is below 0");
        if (e.to < e.from)
            problems.push_back(prefix + "to (" + std::to_string(e.to) + ") is before from (" + std::to_string(e.from) + ")");
        // !(x > 0) also catches a factor that is not a number.
        if (e.kind == "price" && !(e.factor > 0.0))
            problems.push_back(prefix + "the factor (" + std::to_string(e.factor) + ") is 0 or less");
    }
    return problems;
}

}  // namespace sm
