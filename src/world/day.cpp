// One day of the true world (docs/detail-world-model.md sections 2.3, 4, 5.1, 6). Called only by sim/.
#include "world/day.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <set>
#include "core/rng.h"
#include "model/demand.h"
#include "model/queue.h"
#include "model/stocking.h"

namespace sm {

namespace {

// MVP: the weather place of docs/detail-world-model.md section 3.5's table (the calendar's normals are Tokyo's).
constexpr const char* kWeatherPlace = "tokyo";
// MVP: the visitors who pass the registers, as a share of the visitors (what the registers count).
constexpr double kRegisterShare = 0.9;
// A rainy day is this much colder than the normal.
constexpr int kRainCooling = 2;

int roundToInt(double x) { return static_cast<int>(std::llround(x)); }

// The key of a per-band draw: "<a>/<b>/<band>".
std::string bandKey(const std::string& a, const std::string& b, int band) {
    return a + "/" + b + "/" + std::to_string(band);
}

// The product's price tag; its base price when no tag is set.
Yen priceOf(const WorldState& w, const ProductDef& p) {
    if (w.flyerNow.on(w.day)) {   // the flyer's sale price over the tag for its week (tasks/m1-flyer)
        for (const FlyerItem& item : w.flyerNow.items)
            if (item.productId == p.id) return item.price;
    }
    const auto it = w.prices.find(p.id);
    return it == w.prices.end() ? p.basePrice : it->second;
}

// The value under key, or 0 when the key is missing.
double valueOrZero(const std::map<std::string, double>& values, const std::string& key) {
    const auto it = values.find(key);
    return it == values.end() ? 0.0 : it->second;
}

}  // namespace

Weather weatherOfDay(const GameData& data, std::uint64_t seed, int day) {
    const int month = dateOfDay(data.calendar, day).month - 1;   // 0 = January
    Weather weather;
    weather.rain = uniform(seed, "weather", kWeatherPlace, day) < data.calendar.rainRate[month];
    weather.maxTemp = roundToInt(data.calendar.tempMean[month]
                                 + data.calendar.tempSd * normal(seed, "weather2", kWeatherPlace, day));
    if (weather.rain) weather.maxTemp -= kRainCooling;
    return weather;
}

Causes dayCauses(const GameData& data, const WorldState& w, const Weather& weather) {
    Causes causes;
    causes["weather.rain"] = weather.rain ? 1.0 : 0.0;
    causes["weather.temp"] = static_cast<double>(weather.maxTemp - 20);
    causes["cal.weekend"] = isWeekend(data.calendar, w.day) ? 1.0 : 0.0;
    causes["cal.payday"] = isPaydayEffect(data.calendar, w.day) ? 1.0 : 0.0;
    // The town's changes up to the day (tasks/m3-town): the households each change added (or took), per segment and district.
    for (const TownChange& change : data.townChanges)   // id order
        if (change.day <= w.day) causes["town.homes[" + change.segment + "@" + change.district + "]"] += change.households;
    // The seasons (tasks/m3-season): each category's value of the month, and the day's yearly events.
    const Date date = dateOfDay(data.calendar, w.day);
    for (const CategoryDef& category : data.categories)   // id order
        causes["cal.month_season[" + category.id + "]"] = monthSeason(data.seasons, category.id, date.month);
    const EventDay events = eventDay(data.seasons, date);
    causes["cal.event_visit"] = events.visit;
    for (const auto& [category, value] : events.categories) causes["cal.event_cat[" + category + "]"] = value;
    // The competitors (tasks/m3-compete, m3-rivals): whether each is open, its price move ln(index / first index), whether it
    // holds a sale this week, and per category how many open stores hold a sale on it. A store not open moves nothing.
    for (const CompetitorDef& competitor : data.competitors) {   // id order
        const bool open = rivalOpen(competitor, w.day);
        const auto state = w.rivals.find(competitor.id);
        const RivalState rival = state != w.rivals.end() ? state->second : RivalState{startIndexPermille(competitor), ""};
        causes["comp.open[" + competitor.id + "]"] = open ? 1.0 : 0.0;
        causes["comp.price_move[" + competitor.id + "]"] =
            open ? std::log(static_cast<double>(rival.indexPermille) / static_cast<double>(startIndexPermille(competitor))) : 0.0;
        causes["comp.sale[" + competitor.id + "]"] = open && !rival.saleCategory.empty() ? 1.0 : 0.0;
        if (open && !rival.saleCategory.empty()) causes["comp.sale_cat[" + rival.saleCategory + "]"] += 1.0;
    }

    // Every price tag over the base price, and their mean: the store's price image.
    double ratioSum = 0.0;
    for (const ProductDef& p : data.products) {   // id order
        const double ratio = static_cast<double>(priceOf(w, p)) / static_cast<double>(p.basePrice);
        causes["price.ratio[" + p.id + "]"] = ratio;
        ratioSum += ratio;
    }
    causes["price.image"] = data.products.empty() ? 0.0 : ratioSum / static_cast<double>(data.products.size());

    // The shelf's oldest lot of each product: (day - receivedDay) / shelfLifeDays; 0 without an expiry.
    std::map<std::string, int> oldest;   // productId -> the received day of the oldest lot on the shelf
    for (const Lot& lot : w.lots) {
        if (lot.qty <= 0) continue;
        const auto it = oldest.find(lot.productId);
        if (it == oldest.end()) oldest[lot.productId] = lot.receivedDay;
        else if (lot.receivedDay < it->second) it->second = lot.receivedDay;
    }
    for (const ProductDef& p : data.products) {   // id order
        const auto it = oldest.find(p.id);
        if (it == oldest.end()) continue;   // not on the shelf
        const double freshness = p.shelfLifeDays > 0
            ? static_cast<double>(w.day - it->second) / static_cast<double>(p.shelfLifeDays) : 0.0;
        causes["stock.freshness[" + p.id + "]"] = freshness;
    }
    causes["rep.level"] = static_cast<double>(w.reputation) / 1000.0;
    causes["rep.gap"] = 0.5 - static_cast<double>(w.reputation) / 1000.0;   // how far below the town's normal (tasks/m1-staff)
    // The business hours and the registers of the day (tasks/m1-staff): the store manager decides them, so they are observed.
    for (int band = 0; band < 3; ++band) {
        causes[hoursCause(band)] = worldBandHours(w, band);
        causes["store.registers[" + std::to_string(band) + "]"] = static_cast<double>(w.registers[band]);
        causes["store.stockers[" + std::to_string(band) + "]"] = static_cast<double>(w.stockers[band]);
    }
    // This week's flyer (tasks/m1-flyer): its items and the districts it went to.
    if (w.flyerNow.on(w.day)) {
        for (const FlyerItem& item : w.flyerNow.items) causes["flyer.item[" + item.productId + "]"] = 1.0;
        for (const std::string& district : w.flyerNow.districts) causes["flyer.reach[" + district + "]"] = 1.0;
    }
    // Yesterday's shelf gaps (tasks/m1-staff-ui): what the stocking staff could not keep up with.
    for (const auto& [category, gap] : w.shelfGapPrev) causes["shelf.gap[" + category + "]"] = gap;

    // Yesterday's bands out of stock, over every product's bands of a day.
    int outBands = 0;
    for (const auto& item : w.stockoutBandsPrev) outBands += item.second;
    causes["stock.out_rate"] = data.products.empty() ? 0.0 : static_cast<double>(outBands) / (3.0 * static_cast<double>(data.products.size()));
    return causes;
}

void decideRivals(const GameData& data, std::uint64_t seed, WorldState& w) {
    // What the competitors see of us: the price image (as the cause price.image) and the categories on this week's flyer.
    RivalInputs inputs;
    double ratioSum = 0.0;
    for (const ProductDef& p : data.products) ratioSum += static_cast<double>(priceOf(w, p)) / static_cast<double>(p.basePrice);
    inputs.ourPriceImage = data.products.empty() ? 1.0 : ratioSum / static_cast<double>(data.products.size());
    if (w.flyerNow.on(w.day)) {
        std::set<std::string> categories;
        for (const FlyerItem& item : w.flyerNow.items)
            if (const ProductDef* p = data.product(item.productId)) categories.insert(p->category);
        inputs.ourFlyerCategories.assign(categories.begin(), categories.end());   // id order
    }
    for (const CompetitorDef& competitor : data.competitors) {   // id order
        const auto state = w.rivals.find(competitor.id);
        const RivalState now = state != w.rivals.end() ? state->second : RivalState{startIndexPermille(competitor), ""};
        w.rivals[competitor.id] = decideRival(competitor, now, inputs, data.categories, seed, w.day);
    }
}

void startMorning(const GameData& data, std::uint64_t seed, WorldState& w, DayResult& out) {
    out = DayResult{};   // the new day's record
    w.phase = 0;
    receiveOrders(data, w);
    // The flyer planned for today becomes this week's; last week's ends (tasks/m1-flyer).
    if (w.flyerNow.startDay >= 0 && !w.flyerNow.on(w.day)) w.flyerNow = Flyer{};
    if (w.flyerNext.startDay == w.day) {
        w.flyerNow = w.flyerNext;
        w.flyerNext = Flyer{};
    }
    // Monday: each competitor decides its week (tasks/m3-rivals), after our flyer of the week is in place.
    if (weekdayOfDay(data.calendar, w.day) == 0) decideRivals(data, seed, w);
    out.discards = discardExpired(w);
    for (const Discard& d : out.discards) out.waste += d.cost;
    out.weather = weatherOfDay(data, seed, w.day);
    out.day = w.day;
}

void sellMarkdown(const GameData& data, const TrueParams& truth, std::uint64_t seed, WorldState& w, DayResult& out) {
    if (w.markdown.empty()) return;
    // The registers of the last band with business hours take the buyers before closing (tasks/m1-sweep B8): with nobody
    // there nobody buys, and the marked-down units stay on the shelf.
    for (int band = 2; band >= 0; --band) {
        if (worldBandHours(w, band) > 0.0) {
            if (w.registers[band] <= 0) return;
            break;
        }
    }
    const auto scaleCoef = truth.coefs.find("eff_markdown_scale");
    const double scale = std::max(5.0, scaleCoef != truth.coefs.end() ? scaleCoef->second : 30.0);
    const int day = w.day;
    for (const ProductDef& p : data.products) {   // id order
        const auto rate = w.markdown.find(p.category);
        if (rate == w.markdown.end() || rate->second <= 0 || !onShelf(w, p.id)) continue;   // off the shelf: not sold (m1-assort)
        const auto eligible = [day, &p](const Lot& lot) { return lot.productId == p.id && lot.qty > 0 && lot.expiryDay <= day + 1; };
        int units = 0;
        for (const Lot& lot : w.lots) if (eligible(lot)) units += lot.qty;
        if (units <= 0) continue;
        const double share = 1.0 - std::exp(-static_cast<double>(rate->second) / scale);
        units = std::min(units, poissonDraw(static_cast<double>(units) * share, seed, "markdown", p.id, day));
        if (units <= 0) continue;
        Yen cost = 0;
        int left = units;   // the lots are in receivedDay order within the product: the oldest go first
        for (auto it = w.lots.begin(); it != w.lots.end() && left > 0;) {
            if (!eligible(*it)) { ++it; continue; }
            const int take = std::min(left, it->qty);
            it->qty -= take;
            left -= take;
            cost += static_cast<Yen>(take) * it->unitCost;
            it = it->qty == 0 ? w.lots.erase(it) : std::next(it);
        }
        const Yen unitPrice = (priceOf(w, p) * (100 - rate->second) + 50) / 100;
        ProductSale& sale = out.sales[p.id];
        sale.markdownSold = units;
        sale.revenue += static_cast<Yen>(units) * unitPrice;
        sale.cost += cost;
        out.revenue += static_cast<Yen>(units) * unitPrice;
        out.cost += cost;
    }
}

void runBusinessAndClose(const GameData& data, const TrueParams& truth, std::uint64_t seed, WorldState& w, DayResult& out) {
    runBusinessAndClose(data, truth, seed, w, out, Causes{});
}

void runBusinessAndClose(const GameData& data, const TrueParams& truth, std::uint64_t seed, WorldState& w, DayResult& out,
                         const Causes& hiddenCauses) {
    const int day = w.day;
    out.causes = dayCauses(data, w, out.weather);   // the state at the start of business
    for (const auto& [key, value] : hiddenCauses) out.causes[key] = value;   // tasks/m2: never observed (observe/record.cpp)
    const Causes& causes = out.causes;
    const std::size_t segmentCount = data.segments.size();
    std::vector<int> visitors(segmentCount, 0);                       // the segment's visitors in the band
    std::vector<double> buyers(segmentCount, 0.0);                    // the segment's buyers of the category
    std::vector<std::map<std::string, double>> shares(segmentCount);  // the segment's shares in the category
    std::vector<const ProductDef*> shelf;                             // the category's products, in id order
    std::int64_t dayVisitors = 0;
    std::map<std::string, std::array<int, 3>> soldByCategory;         // the units sold by category and band (the shelf gap)

    for (int band = 0; band < 3; ++band) {
        out.customers[band] = 0;
        const double hours = worldBandHours(w, band);
        if (hours <= 0.0) continue;   // a band of length 0: no visits, no sales, no wait

        // Section 4.1: the visitors of every segment from every district.
        std::int64_t allVisitors = 0;
        for (std::size_t s = 0; s < segmentCount; ++s) {
            const SegmentDef& segment = data.segments[s];
            int count = 0;
            for (const DistrictDef& district : data.districts) {
                const double expected = expectedVisits(data, truth.coefs, causes, segment.id, district.id, band);
                count += poissonDraw(expected, seed, "visit", bandKey(segment.id, district.id, band), day);
            }
            visitors[s] = count;
            allVisitors += count;
        }
        dayVisitors += allVisitors;

        // Section 5.3: the wait at the registers. With no register nobody buys: every visitor leaves, waited too long.
        const int registers = w.registers[band];
        out.customers[band] = registers > 0 ? roundToInt(kRegisterShare * static_cast<double>(allVisitors)) : 0;
        const BandWait wait = bandWait(out.customers[band], hours * 60.0, registers, data.store.serviceMin, data.store.maxWaitMin);
        out.waitMinutes[band] = registers > 0 ? wait.meanMinutes : data.store.maxWaitMin;
        for (std::size_t s = 0; s < segmentCount; ++s) {   // segment id order
            const SegmentDef& segment = data.segments[s];
            if (registers <= 0) { out.waitedTooLong += visitors[s]; continue; }
            const double tolerance = segment.baseWaitTolerance
                * std::exp(targetSum(data, truth.coefs, causes, "wait_tolerance", segment.id, "", "", band));
            const double expected = static_cast<double>(visitors[s]) * waitBeyond(wait, tolerance);
            out.waitedTooLong += std::min(visitors[s], poissonDraw(expected, seed, "wait", bandKey(segment.id, "", band), day));
        }
        if (registers <= 0) continue;   // no purchases: the stock stays

        // Sections 4.2-4.4: the purchases, category by category.
        for (const CategoryDef& category : data.categories) {
            shelf.clear();
            for (const ProductDef& p : data.products) {
                if (p.category == category.id && onShelf(w, p.id)) shelf.push_back(&p);   // off the shelf: never chosen (m1-assort)
            }
            if (shelf.empty()) continue;

            // What is on the shelf decides the choice set (section 4.3); what is not there is not chosen.
            std::map<std::string, bool> inStock;
            for (const ProductDef* p : shelf) inStock[p->id] = stockOf(w, p->id) > 0;
            for (std::size_t s = 0; s < segmentCount; ++s) {
                const SegmentDef& segment = data.segments[s];
                // Section 4.2: the segment's buyers of the category (an expectation, not rounded).
                buyers[s] = static_cast<double>(visitors[s]) * categoryRate(data, truth.coefs, causes, segment.id, category.id, band);
                shares[s] = productShares(data, truth.coefs, causes, segment.id, category.id, inStock);
            }
            for (const ProductDef* p : shelf) {   // id order
                // Section 4.4: the units wanted in the band, summed over the segments.
                int want = 0;
                for (std::size_t s = 0; s < segmentCount; ++s) {
                    const double expected = buyers[s] * valueOrZero(shares[s], p->id) * p->unitsPerBuyer;
                    want += poissonDraw(expected, seed, "sale", bandKey(data.segments[s].id, p->id, band), day);
                }
                // The oldest lots go first. Off the shelf for the whole band, or run dry in it: a stockout.
                const int stock = stockOf(w, p->id);
                const bool stockout = stock <= 0 || want > stock;
                Yen cost = 0;
                const int sold = takeUnits(w, p->id, stock > 0 ? std::min(want, stock) : 0, cost);
                if (sold == 0 && !stockout) continue;   // only what sold or ran out is recorded
                const Yen revenue = static_cast<Yen>(sold) * priceOf(w, *p);
                ProductSale& sale = out.sales[p->id];
                sale.sold[band] = sold;
                soldByCategory[category.id][static_cast<std::size_t>(band)] += sold;
                sale.stockout[band] = stockout;
                sale.cost += cost;
                sale.revenue += revenue;
                out.cost += cost;
                out.revenue += revenue;
            }
        }
    }

    sellMarkdown(data, truth, seed, w, out);   // section 5.4: before closing, after the evening band

    // Tomorrow's shelf gaps (section 5.2): the units sold against the stocking staff's hours.
    std::map<std::string, double> secPerUnit;
    for (const CategoryDef& category : data.categories) secPerUnit[category.id] = category.secPerUnit;
    const std::array<double, 3> bandHoursToday{worldBandHours(w, 0), worldBandHours(w, 1), worldBandHours(w, 2)};
    w.shelfGapPrev.clear();
    for (const auto& [category, gap] : shelfGaps(soldByCategory, secPerUnit, w.stockers, bandHoursToday)) {
        if (gap > 0.0) w.shelfGapPrev[category] = gap;
    }

    // The share of the day's visitors who waited too long: a cause of the reputation's move of the same day.
    out.causes["wait.over_rate"] = dayVisitors > 0 ? static_cast<double>(out.waitedTooLong) / static_cast<double>(dayVisitors) : 0.0;

    // Section 4.6: the reputation's move (the target is the store's: no segment, category, product or band).
    const double reputationDelta = targetSum(data, truth.coefs, causes, "reputation_delta", "", "", "", 0);
    // The part below one point is carried to the next day (tasks/m1-staff): rounding each day lost every small move.
    const double move = w.reputationCarry + 1000.0 * reputationDelta;
    const int step = static_cast<int>(std::trunc(move));
    w.reputationCarry = move - static_cast<double>(step);
    w.reputation = std::clamp(w.reputation + step, 0, 1000);

    // Tomorrow's causes: today's bands out of stock, per product.
    w.stockoutBandsPrev.clear();
    for (const auto& item : out.sales) {
        int bands = 0;
        for (int band = 0; band < 3; ++band) {
            if (item.second.stockout[band]) ++bands;
        }
        if (bands > 0) w.stockoutBandsPrev[item.first] = bands;
    }

    // Section 6: the day's costs and the cash. Labor and utilities follow the opening hours; the rent falls on the
    // month's last day.
    double hours = 0.0, registerHours = 0.0;
    for (int band = 0; band < 3; ++band) {
        hours += worldBandHours(w, band);
        registerHours += static_cast<double>(w.registers[band] + w.stockers[band]) * worldBandHours(w, band);   // registers and stocking
    }
    out.labor = roundToInt(static_cast<double>(data.store.laborPerHour) * hours
                           + static_cast<double>(data.store.wagePerHour) * registerHours);
    out.utilities = roundToInt(static_cast<double>(data.store.utilitiesPerHour) * hours);
    out.rent = dateOfDay(data.calendar, day + 1).month != dateOfDay(data.calendar, day).month ? data.store.rentPerMonth : 0;
    out.flyer = w.flyerNow.startDay == day ? w.flyerNow.cost : 0;   // the flyer is paid on its first day
    w.cash += out.revenue - out.labor - out.utilities - out.rent - out.flyer;
    if (w.cash < 0) w.gameOver = true;
    w.day = day + 1;
    w.phase = 0;
}

}  // namespace sm
