// The day's record (docs/detail-observation-belief.md sections 1 and 2.1): only what the store manager can know. The true
// coefficients, the expected values, the visitors by segment and the lost demand never reach the ObsLog.
#include "observe/record.h"

#include <cmath>
#include <iterator>

namespace sm {

namespace {

// The value of a cause in the day's table; 0 when the table does not have it (as model/effects.h reads a missing cause).
double causeValue(const Causes& causes, const std::string& name) {
    const auto it = causes.find(name);
    return it != causes.end() ? it->second : 0.0;
}

}  // namespace

void recordDay(const GameData& data, const DayResult& result, const WorldState& afterClose, ObsLog& log) {
    DaySummary summary;
    summary.day = result.day;
    // The weather and the calendar are read from the observable causes. weather.temp is the highest temperature minus 20
    // (docs/detail-world-model.md section 3.3).
    summary.rain = causeValue(result.causes, "weather.rain") != 0.0;
    summary.maxTemp = static_cast<int>(std::lround(causeValue(result.causes, "weather.temp"))) + 20;
    summary.weekend = causeValue(result.causes, "cal.weekend") != 0.0;
    summary.payday = causeValue(result.causes, "cal.payday") != 0.0;
    summary.customers = result.customers;
    summary.revenue = result.revenue;
    summary.grossMargin = result.revenue - result.cost;
    summary.waste = result.waste;
    summary.costs = result.labor + result.utilities + result.rent + result.flyer;
    summary.labor = result.labor;
    summary.utilities = result.utilities;
    summary.rent = result.rent;
    summary.flyer = result.flyer;
    summary.cashEnd = afterClose.cash;
    summary.waitMinutes = result.waitMinutes;
    summary.waitedTooLong = result.waitedTooLong;
    log.days.push_back(summary);

    for (const auto& [productId, sale] : result.sales) {   // productId order (the map's)
        ProductDay product;
        product.day = result.day;
        product.productId = productId;
        product.sold = sale.sold;
        product.stockout = sale.stockout;
        product.revenue = sale.revenue;
        product.markdownSold = sale.markdownSold;
        log.products.push_back(product);
    }
    for (const Discard& discard : result.discards) {   // this morning's discards go to the product's row of the day
        // The log is in day, then product id order: a product that did not sell today gets a row of its own before the first
        // later one (tasks/m1-sweep B2), with nothing sold.
        auto it = log.products.begin();
        while (it != log.products.end() && (it->day < result.day || (it->day == result.day && it->productId < discard.productId))) ++it;
        if (it != log.products.end() && it->day == result.day && it->productId == discard.productId) it->discarded += discard.qty;
        else log.products.insert(it, ProductDay{result.day, discard.productId, {}, {}, 0, discard.qty, 0});
    }
    // The information wall (review P1, tasks/mvp/checks.md M13): the store manager sees the reputation as five stars, never the
    // inner 0..1000 value (with it the true coefficient of the reputation's move could be read back from two days).
    Causes observed = result.causes;
    const auto rep = observed.find("rep.level");
    if (rep != observed.end()) {
        rep->second = reputationShown(rep->second);
        const auto gap = observed.find("rep.gap");   // the same wall for the gap to the normal (tasks/m1-staff)
        if (gap != observed.end()) gap->second = 0.5 - rep->second;
    }
    // The hidden causes (hidden.*, tasks/m2) never reach the record either: only the world and sim know them.
    for (auto it = observed.begin(); it != observed.end();) {
        it = it->first.rfind("hidden.", 0) == 0 ? observed.erase(it) : std::next(it);
    }
    log.causes.push_back(DayCauses{result.day, observed});
}

}  // namespace sm
