// The lists the MVP screens and the causal mode's windows draw (ui/ui_models.h). Standard C++ only: no ImGui, no DirectX, and
// nothing from world/ except the types of world/public.h. Nothing here changes the game.
#include "ui/ui_models.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>

#include "belief/why.h"
#include "core/competitors.h"

namespace sm {
namespace {

using Units = long long;

int unitsSold(const ProductDay& record) { return record.sold[0] + record.sold[1] + record.sold[2]; }
bool anyStockout(const ProductDay& record) { return record.stockout[0] || record.stockout[1] || record.stockout[2]; }

int stockOf(const VisibleStore& store, const std::string& productId) {
    const auto it = store.stock.find(productId);
    return it == store.stock.end() ? 0 : it->second;
}
Yen priceOf(const VisibleStore& store, Yen standard, const std::string& productId) {
    const auto it = store.prices.find(productId);
    return it == store.prices.end() ? standard : it->second;
}
Units inboundOf(const VisibleStore& store, const std::string& productId) {
    Units units = 0;
    for (const OrderView& order : store.orders)
        if (order.productId == productId) units += order.qty;
    return units;
}
// The name the screens show (the id when the data has no name: the screens never draw an empty cell).
std::string shownName(const ProductDef& product) { return product.name.empty() ? product.id : product.name; }

// The products' records of the latest recorded day: productId -> its record. The log is in day order, so the latest day's
// records are its last ones; the first older record ends them.
std::map<std::string, const ProductDay*> latestRecords(const ObsLog& obs) {
    std::map<std::string, const ProductDay*> out;
    if (obs.days.empty()) return out;
    const int latest = obs.days.back().day;
    for (size_t i = obs.products.size(); i > 0; --i) {
        const ProductDay& record = obs.products[i - 1];
        if (record.day != latest) break;
        out[record.productId] = &record;
    }
    return out;
}

// The units each product sold over the latest recorded days (at most 7), and how many days that is.
std::map<std::string, Units> recentSold(const ObsLog& obs, int& days) {
    std::map<std::string, Units> out;
    const size_t kept = (std::min)(static_cast<size_t>(7), obs.days.size());
    days = static_cast<int>(kept);
    if (kept == 0) return out;
    const int firstDay = obs.days[obs.days.size() - kept].day;
    for (size_t i = obs.products.size(); i > 0; --i) {
        const ProductDay& record = obs.products[i - 1];
        if (record.day < firstDay) break;
        out[record.productId] += unitsSold(record);
    }
    return out;
}

WhyTable toTable(const WhyResult& result) {
    WhyTable table;
    table.available = result.available;
    table.previous = result.previous;
    table.now = result.now;
    if (!result.available) return table;
    table.changePercent = (result.now / result.previous - 1.0) * 100.0;
    const auto add = [&table](const std::string& effectId, const std::string& label, double logContribution) {
        WhyRow row;
        row.effectId = effectId;
        row.label = label;
        row.percent = (std::exp(logContribution) - 1.0) * 100.0;
        row.sign = row.percent > 0.0 ? 1 : (row.percent < 0.0 ? -1 : 0);
        table.rows.push_back(row);
    };
    for (const WhyPart& part : result.parts) add(part.effectId, part.label.empty() ? part.effectId : part.label, part.logContribution);
    add(std::string(), "その他", result.logOther);
    return table;
}

// A whole number with a comma every three digits.
std::string groupedText(long long value) {
    const bool negative = value < 0;
    // The size as an unsigned number (the sign is put back in front): -(value + 1) is safe for the smallest long long too.
    const unsigned long long magnitude = negative ? static_cast<unsigned long long>(-(value + 1)) + 1ULL
                                                  : static_cast<unsigned long long>(value);
    std::string out = std::to_string(magnitude);
    for (int i = static_cast<int>(out.size()) - 3; i > 0; i -= 3) out.insert(static_cast<size_t>(i), 1, ',');
    if (negative) out.insert(0, 1, '-');
    return out;
}
// 「+12.3%」, 「-5.0%」, or 「0.0%」 for what rounds to zero.
std::string signedPercent(double percent) {
    char buffer[48];
    if (std::fabs(percent) < 0.05) std::snprintf(buffer, sizeof(buffer), "0.0%%");
    else std::snprintf(buffer, sizeof(buffer), "%+.1f%%", percent);
    return std::string(buffer);
}

}  // namespace

std::string commandErrorText(CommandError error) {
    switch (error) {
    case CommandError::None: return std::string();
    case CommandError::NotMorning: return "今は変更できません。朝の机で決めてください。";
    case CommandError::Locked: return "今はこの操作はできません。";
    case CommandError::BadValue: return "その値にはできません。";
    case CommandError::TooSmall: return "数が小さすぎます。";
    case CommandError::NoMoney: return "資金が足りません。";
    case CommandError::Unknown: return "その商品は取り扱っていません。";
    case CommandError::TooLarge: return "人が足りません。";
    case CommandError::NoRoom: return "棚の枠に空きがありません。先にほかの商品を外してください。";
    case CommandError::NoSupply: return "その仕入れ先は欠品しています。ほかの仕入れ先を選んでください。";
    }
    return "できませんでした。";
}

std::vector<ProductRow> productRows(const GameData& data, const VisibleStore& store, const ObsLog& obs,
                                    const std::string& categoryId) {
    const auto latest = latestRecords(obs);
    std::vector<ProductRow> rows;
    for (const ProductDef& product : data.products) {
        if (!categoryId.empty() && product.category != categoryId) continue;
        ProductRow row;
        row.productId = product.id;
        row.categoryId = product.category;
        row.name = shownName(product);
        row.maker = product.maker;
        row.size = product.size;
        const CategoryDef* category = data.category(product.category);
        row.categoryLabel = category ? (category->label.empty() ? category->id : category->label) : product.category;
        row.basePrice = product.basePrice;
        row.price = priceOf(store, product.basePrice, product.id);
        row.stock = stockOf(store, product.id);
        row.shelved = store.offShelf.count(product.id) == 0;
        const auto record = latest.find(product.id);
        if (record != latest.end()) {
            row.recorded = true;
            row.soldYesterday = unitsSold(*record->second);
            row.stockoutYesterday = anyStockout(*record->second);
        }
        rows.push_back(row);
    }
    return rows;
}

CompetitorTable competitorTable(const GameData& data, const VisibleStore& store, const std::string& categoryId) {
    CompetitorTable table;
    for (const CompetitorDef& competitor : data.competitors) {
        char distance[32];
        std::snprintf(distance, sizeof distance, "%.1fkm", competitor.distanceKm);
        CompetitorColumn column{competitor.name, distance, competitor.strategy, "", true};
        const auto view = store.rivals.find(competitor.id);
        const RivalView rival = view != store.rivals.end() ? view->second : RivalView{startIndexPermille(competitor), "", true};
        column.open = rival.open;
        if (!rival.open && competitor.closeDay >= 0 && store.day >= competitor.closeDay) {   // tasks/m3-close
            const Date closed = dateOfDay(data.calendar, competitor.closeDay);
            column.week = std::to_string(closed.month) + "/" + std::to_string(closed.day) + " に閉店";
        } else if (!rival.open) {
            const Date opens = dateOfDay(data.calendar, competitor.openDay);
            column.week = std::to_string(opens.month) + "/" + std::to_string(opens.day) + " に開店";
        } else {
            const CategoryDef* sale = rival.saleCategory.empty() ? nullptr : data.category(rival.saleCategory);
            char index[48];
            std::snprintf(index, sizeof index, "値段の指数 %.2f", static_cast<double>(rival.indexPermille) / 1000.0);
            column.week = (sale ? "今週 " + sale->label + "の特売・" : std::string("今週は特売なし・")) + index;
        }
        table.columns.push_back(column);
    }
    for (const ProductDef& product : data.products) {
        if (product.category != categoryId || store.offShelf.count(product.id) != 0) continue;
        CompetitorPriceRow row;
        row.productId = product.id;
        row.name = shownName(product);
        row.ours = priceOf(store, product.basePrice, product.id);
        for (const CompetitorDef& competitor : data.competitors) {
            const auto view = store.rivals.find(competitor.id);
            const RivalView rival = view != store.rivals.end() ? view->second : RivalView{startIndexPermille(competitor), "", true};
            const Yen price = rival.open ? competitorPriceAt(competitor, product, rival.indexPermille) : 0;
            row.prices.push_back(price);
            row.onSale.push_back(rival.open && rival.saleCategory == product.category);
            if (price > 0 && price < row.ours) ++row.cheaperStores;
        }
        table.rows.push_back(std::move(row));
    }
    return table;
}

std::size_t supplierIndex(const OrderRow& row, std::size_t wanted) {
    if (row.choices.empty()) return 0;
    if (wanted < row.choices.size() && !row.choices[wanted].stopped) return wanted;
    for (std::size_t i = 0; i < row.choices.size(); ++i)
        if (!row.choices[i].stopped) return i;
    return wanted < row.choices.size() ? wanted : 0;
}

std::size_t nextSupplierIndex(const OrderRow& row, std::size_t current) {
    for (std::size_t step = 1; step <= row.choices.size(); ++step) {
        const std::size_t i = (current + step) % row.choices.size();
        if (!row.choices[i].stopped) return i;
    }
    return current;
}

int suggestFor(const OrderRow& row, const SupplierChoice* supplier) {
    const int minQty = supplier ? supplier->minQty : row.minQty;
    if (row.suggest <= 0 || minQty <= 1) return row.suggest;
    return (row.suggest + minQty - 1) / minQty * minQty;
}

ShelfUse shelfUse(const GameData& data, const VisibleStore& store, const std::string& categoryId) {
    ShelfUse use;
    const CategoryDef* category = data.category(categoryId);
    if (!category) return use;
    use.slots = category->slots;
    for (const ProductDef& product : data.products)
        use.used += product.category == categoryId && store.offShelf.count(product.id) == 0 ? 1 : 0;
    return use;
}

std::vector<OrderRow> orderRows(const GameData& data, const VisibleStore& store, const ObsLog& obs) {
    const auto latest = latestRecords(obs);
    int days = 0;
    const auto sold = recentSold(obs, days);
    std::vector<OrderRow> rows;
    for (const ProductDef& product : data.products) {
        OrderRow row;
        row.productId = product.id;
        row.name = shownName(product);
        const SupplierDef* supplier = data.supplier(product.supplier);
        if (supplier) {
            row.supplierLabel = supplier->label.empty() ? supplier->id : supplier->label;
            row.leadDays = supplier->leadDays;
            row.minQty = supplier->minQty > 0 ? supplier->minQty : 1;
        } else {
            row.supplierLabel = product.supplier;
        }
        for (const std::string& id : {product.supplier, product.altSupplier}) {   // tasks/m3-supply
            const SupplierDef* s = id.empty() ? nullptr : data.supplier(id);
            if (!s) continue;
            row.choices.push_back(SupplierChoice{s->id, s->label.empty() ? s->id : s->label, s->leadDays, s->minQty > 0 ? s->minQty : 1,
                                                 orderUnitCost(product.basePrice, product.costRate, s->costFactor,
                                                               supplyPriceFactor(data.supply, s->id, store.day)),
                                                 supplyStopped(data.supply, s->id, store.day)});
        }
        row.stock = stockOf(store, product.id);
        row.inbound = static_cast<int>(inboundOf(store, product.id));
        const auto soldIt = sold.find(product.id);
        const Units soldUnits = soldIt == sold.end() ? 0 : soldIt->second;
        // Whole numbers only: (sold x (leadDays + 1) - days x (stock + inbound)) / (days x minQty), rounded up when positive.
        const Units needed = soldUnits * static_cast<Units>(row.leadDays + 1)
                          - static_cast<Units>(days) * (static_cast<Units>(row.stock) + row.inbound);
        if (needed > 0) {
            const Units multiple = static_cast<Units>(days) * static_cast<Units>(row.minQty);
            row.suggest = static_cast<int>((needed + multiple - 1) / multiple) * row.minQty;
        }
        const auto record = latest.find(product.id);
        if (record != latest.end()) row.stockoutYesterday = anyStockout(*record->second);
        row.shelved = store.offShelf.count(product.id) == 0;
        rows.push_back(row);
    }
    // The rows are in product id order here; a stable sort keeps that order for equal keys.
    std::stable_sort(rows.begin(), rows.end(), [](const OrderRow& a, const OrderRow& b) {
        if (a.shelved != b.shelved) return a.shelved;
        if (a.stockoutYesterday != b.stockoutYesterday) return a.stockoutYesterday;
        const bool aEmpty = a.stock <= 0;
        const bool bEmpty = b.stock <= 0;
        if (aEmpty != bEmpty) return aEmpty;
        if (a.suggest != b.suggest) return a.suggest > b.suggest;
        return a.productId < b.productId;
    });
    return rows;
}

std::vector<PendingOrderRow> pendingOrderRows(const GameData& data, const VisibleStore& store) {
    std::vector<PendingOrderRow> rows;
    for (const OrderView& order : store.orders) {
        PendingOrderRow row;
        row.orderNo = order.orderNo;
        row.qty = order.qty;
        row.daysUntil = order.arriveDay - store.day;
        const ProductDef* product = data.product(order.productId);
        row.name = product ? shownName(*product) : order.productId;
        rows.push_back(row);
    }
    return rows;
}

BooksModel booksModel(const ObsLog& obs) {
    BooksModel model;
    for (const DaySummary& day : obs.days) {
        BooksDay row;
        row.day = day.day;
        row.label = std::to_string(day.day + 1) + "日目";
        row.revenue = day.revenue;
        row.grossMargin = day.grossMargin;
        row.waste = day.waste;
        row.cashEnd = day.cashEnd;
        model.days.push_back(row);
    }
    const size_t kept = (std::min)(static_cast<size_t>(7), obs.days.size());
    model.totalDays = static_cast<int>(kept);
    for (size_t i = obs.days.size() - kept; i < obs.days.size(); ++i) {
        model.revenue7 += obs.days[i].revenue;
        model.grossMargin7 += obs.days[i].grossMargin;
        model.waste7 += obs.days[i].waste;
    }
    return model;
}

WhyModel whyModel(const GameData& data, const Beliefs& beliefs, const ObsLog& obs, int day, const std::string& productId) {
    WhyModel model;
    model.customers = toTable(explainCustomers(data, beliefs, obs, day));
    model.hasProduct = !productId.empty();
    if (model.hasProduct) model.product = toTable(explainProductUnits(data, beliefs, obs, day, productId));
    return model;
}

std::string covariateLabel(const std::string& covariate) {
    // One per entry of kExperimentCovariates, in its order.
    static const char* const labels[] = {"雨", "気温", "週末", "給料日"};
    constexpr size_t count = sizeof(kExperimentCovariates) / sizeof(kExperimentCovariates[0]);
    static_assert(sizeof(labels) / sizeof(labels[0]) == count, "one label for each covariate");
    for (size_t i = 0; i < count; ++i) {
        if (covariate == kExperimentCovariates[i]) return labels[i];
    }
    return covariate;
}

Yen priceTagOf(const VisibleStore& store, const ProductDef& product) { return priceOf(store, product.basePrice, product.id); }

Yen priceTimes(Yen price, int tenths) {
    if (price <= 0 || tenths <= 0) return 1;
    // (price x tenths + 5) / 10 rounds to the nearest yen: 248 yen at 0.8 gives 198, at 0.9 gives 223.
    const Yen scaled = (price * static_cast<Yen>(tenths) + 5) / 10;
    return scaled > 0 ? scaled : 1;
}

std::vector<ExperimentRow> experimentRows(const GameData& data, const std::vector<ExperimentPlan>& plans,
                                          const std::vector<Evidence>& adopted, int today,
                                          const std::function<bool(const std::string&)>& finished) {
    std::vector<ExperimentRow> rows;
    for (const ExperimentPlan& plan : plans) {
        ExperimentRow row;
        row.id = plan.id;
        row.productId = plan.productId;
        const ProductDef* product = data.product(plan.productId);
        row.name = product ? shownName(*product) : plan.productId;
        row.basePrice = plan.basePrice;
        row.testPrice = plan.testPrice;
        row.assignmentLabel = plan.assignment == Assignment::Alternate ? "交互" : "くじ";
        for (size_t i = 0; i < plan.covariates.size(); ++i) {
            // Joined without spaces: four causes still fit the column.
            if (i > 0) row.causesLabel += "・";
            row.causesLabel += covariateLabel(plan.covariates[i]);
        }
        row.finished = finished(plan.id);
        if (row.finished) {
            row.progress = "終わり";
        } else {
            // The experiment's own day count starts at 1 on its first morning (a day before it is shown as the first one).
            row.progress = std::to_string((std::max)(1, today - plan.startDay + 1)) + "日目／" + std::to_string(plan.days) + "日";
        }
        for (const Evidence& evidence : adopted) {
            if (evidence.id == plan.id) row.adopted = true;
        }
        rows.push_back(row);
    }
    return rows;
}

ExperimentResultRow experimentResultRow(const ExperimentResult& result) {
    ExperimentResultRow row;
    row.diff = signedPercent(result.effectPercent);
    row.range = signedPercent(result.lowPercent) + " 〜 " + signedPercent(result.highPercent);
    // How often chance alone gives a difference this large: 1 / p, rounded to a whole number of times. Under 0.0001 (one in
    // 10,000) the number is not shown. (A p that is not a number counts as the rare case.)
    if (!(result.pValue >= 0.0001)) {
        row.chance = "偶然でもこのくらいの差が出るのは 1万回に1回より少ない";
    } else {
        const long long times = static_cast<long long>(std::lround(1.0 / result.pValue));
        row.chance = "偶然でもこのくらいの差が出るのは " + groupedText((std::max)(1LL, times)) + "回に1回";
    }
    row.groups = "試す値段の日 " + std::to_string(result.nTreated) + "日 ・ 今の値段の日 " + std::to_string(result.nControl) + "日";
    row.warnings = result.warnings;
    return row;
}

WhatIfModel whatIfModel(const WhatIfResult& result) {
    WhatIfModel model;
    model.available = result.available;
    if (!result.available) return model;
    const auto add = [&model](const char* label, const char* note, const Band3& band, bool money) {
        model.rows.push_back(WhatIfRow{label, note, band, money});
    };
    add("売れる数", "今の値段で", result.unitsNow, false);
    add("売れる数", "新しい値段で", result.unitsNew, false);
    add("売上", "新しい値段で", result.revenueNew, true);
    add("粗利", "新しい値段で", result.marginNew, true);
    add("粗利の差", "今の値段に比べて", result.marginDiff, true);
    return model;
}

std::vector<BeliefViewRow> beliefRows(const GameData& data, const Beliefs& beliefs) {
    std::vector<BeliefViewRow> rows;
    for (const BeliefRow& belief : beliefs.rows) {
        BeliefViewRow row;
        row.effectId = belief.effectId;
        row.mean = belief.mean;
        row.sd = belief.sd;
        row.evidence = belief.evidence;
        row.certainty = certaintyLabel(belief);
        for (const EffectDef& effect : data.effects) {
            if (effect.id != belief.effectId) continue;
            row.label = effect.label.empty() ? effect.id : effect.label;
            // An effect that cannot be observed is in the beliefs only because 「聞き込み」 revealed it.
            row.fromHint = !effect.observable;
        }
        if (row.label.empty()) row.label = belief.effectId;   // the screens never draw an empty cell
        rows.push_back(row);
    }
    return rows;
}

std::string clockText(int minutes) {
    char text[16];
    std::snprintf(text, sizeof text, "%d:%02d", minutes / 60, minutes % 60);
    return text;
}

StaffModel staffModel(const GameData& data, const VisibleStore& store, const ObsLog& obs) {
    StaffModel model;
    model.openMinute = store.openMinute;
    model.closeMinute = store.closeMinute;
    for (int m = 0; m <= 12 * 60; m += 15) model.openChoices.push_back(m);
    for (int m = 17 * 60; m <= 24 * 60; m += 15) model.closeChoices.push_back(m);
    model.staffCount = store.staffCount;
    const DaySummary* yesterday = obs.days.empty() ? nullptr : &obs.days.back();
    model.hasYesterday = yesterday != nullptr;
    const char* const names[3] = {"朝", "昼", "夕"};
    const int starts[3] = {store.openMinute, 12 * 60, 17 * 60};
    const int ends[3] = {12 * 60, 17 * 60, store.closeMinute};
    std::array<int, 3> people{};
    std::array<double, 3> hours{};
    double personHours = 0.0, openHours = 0.0;
    for (int b = 0; b < 3; ++b) {
        StaffBand& band = model.bands[b];
        band.hours = bandHours(store.openMinute, store.closeMinute, b);
        band.label = band.hours > 0.0 ? std::string(names[b]) + " " + clockText(starts[b]) + "〜" + clockText(ends[b])
                                      : std::string(names[b]) + "（なし）";
        band.registers = store.registers[b];
        band.stockers = store.stockers[b];
        band.noRegister = band.hours > 0.0 && band.registers == 0;
        band.hasYesterday = model.hasYesterday;
        if (yesterday) band.waitMinutes = yesterday->waitMinutes[static_cast<std::size_t>(b)];
        people[static_cast<std::size_t>(b)] = band.registers + band.stockers;
        hours[static_cast<std::size_t>(b)] = band.hours;
        personHours += band.hours * (band.registers + band.stockers);
        openHours += band.hours;
    }
    model.peopleNeeded = minStaffNeeded(people, hours, store.maxHoursPerDay);
    model.laborToday = static_cast<Yen>(std::llround(static_cast<double>(data.store.laborPerHour) * openHours
                                                    + static_cast<double>(data.store.wagePerHour) * personHours));
    if (yesterday) model.waitedTooLongYesterday = yesterday->waitedTooLong;
    for (const auto& [categoryId, gap] : store.shelfGaps) {   // category id order, then the largest first (stable)
        const CategoryDef* category = data.category(categoryId);
        ShelfGapRow row;
        row.categoryLabel = category && !category->label.empty() ? category->label : categoryId;
        row.percent = static_cast<int>(std::lround(gap * 100.0));
        if (row.percent > 0) model.shelfGaps.push_back(row);
    }
    std::stable_sort(model.shelfGaps.begin(), model.shelfGaps.end(),
                     [](const ShelfGapRow& a, const ShelfGapRow& b) { return a.percent > b.percent; });
    return model;
}

int markdownSoldLastDay(const GameData& data, const ObsLog& obs, const std::string& categoryId) {
    if (obs.days.empty()) return 0;
    const int day = obs.days.back().day;
    int units = 0;
    for (const ProductDay& row : obs.products) {
        if (row.day != day) continue;
        const ProductDef* product = data.product(row.productId);
        if (product && product->category == categoryId) units += row.markdownSold;
    }
    return units;
}

std::string flyerLine(const GameData& data, const Flyer& flyer) {
    if (flyer.startDay < 0) return std::string();
    const Date first = dateOfDay(data.calendar, flyer.startDay), last = dateOfDay(data.calendar, flyer.startDay + 6);
    char text[160];
    std::snprintf(text, sizeof text, "%d/%d〜%d/%d  %d品・%d地区  費用 %lld 円", first.month, first.day, last.month, last.day,
                  static_cast<int>(flyer.items.size()), static_cast<int>(flyer.districts.size()), static_cast<long long>(flyer.cost));
    return text;
}

namespace {
// The rows of a ledger table from totals, one column per entry.
LedgerTable ledgerTable(const std::vector<std::string>& columns, const std::vector<LedgerTotals>& totals) {
    LedgerTable table;
    table.columns = columns;
    const auto row = [&](const char* label, bool yen, bool total, auto value) {
        LedgerRow r{label, yen, total, {}};
        for (const LedgerTotals& t : totals) r.cells.push_back(static_cast<long long>(value(t)));
        table.rows.push_back(std::move(r));
    };
    row("日数", false, false, [](const LedgerTotals& t) { return t.days; });
    row("客数", false, false, [](const LedgerTotals& t) { return t.customers; });
    row("売上", true, false, [](const LedgerTotals& t) { return t.revenue; });
    row("原価", true, false, [](const LedgerTotals& t) { return t.costOfGoods(); });
    row("粗利", true, true, [](const LedgerTotals& t) { return t.grossMargin; });
    row("廃棄", true, false, [](const LedgerTotals& t) { return t.waste; });
    row("人件費", true, false, [](const LedgerTotals& t) { return t.labor; });
    row("光熱費", true, false, [](const LedgerTotals& t) { return t.utilities; });
    row("家賃", true, false, [](const LedgerTotals& t) { return t.rent; });
    row("チラシ", true, false, [](const LedgerTotals& t) { return t.flyer; });
    row("営業の利益", true, true, [](const LedgerTotals& t) { return t.operatingProfit(); });
    return table;
}
}  // namespace

LedgerTable weekTable(const ObsLog& obs) {
    if (obs.days.empty()) return LedgerTable{{}, {}, "まだ週報はありません"};
    const WeekLedger week = weekLedger(obs);
    std::vector<std::string> columns{"直近7日"};
    std::vector<LedgerTotals> totals{week.latest};
    if (week.before.days > 0) {
        columns.push_back("その前の7日");
        totals.push_back(week.before);
    }
    return ledgerTable(columns, totals);
}

LedgerTable monthTable(const GameData& data, const ObsLog& obs) {
    const std::vector<MonthLedger> months = monthLedgers(data.calendar, obs);
    if (months.empty()) return LedgerTable{{}, {}, "まだ月の損益はありません"};
    // Over the end of a year the same month is on record twice: then every column carries its year (tasks/m1-sweep B11).
    const bool withYear = months.front().year != months.back().year;
    std::vector<std::string> columns;
    std::vector<LedgerTotals> totals;
    for (const MonthLedger& m : months) {
        columns.push_back((withYear ? std::to_string(m.year) + "年" : std::string()) + std::to_string(m.month)
                          + (m.complete ? "月" : "月（これまで）"));
        totals.push_back(m.totals);
    }
    return ledgerTable(columns, totals);
}

namespace {
std::string withCommas(long long value) {
    const bool negative = value < 0;
    std::string digits = std::to_string(negative ? -value : value), out;
    for (std::size_t i = 0; i < digits.size(); ++i) {
        if (i > 0 && (digits.size() - i) % 3 == 0) out += ',';
        out += digits[i];
    }
    return negative ? "-" + out : out;
}
std::string oneDecimal(double value) {
    char text[32];
    std::snprintf(text, sizeof text, "%.1f", value);
    return text;
}
}  // namespace

GoalsModel goalsModel(const Game& game) {
    const GameData& data = gameData(game);
    const ScenarioDef& scenario = data.scenario;
    GoalsModel model;
    model.scenario = scenario.label;
    const int lastMonth = data.calendar.start.month - 1 + scenario.months - 1;   // 0-based from January of the start year
    model.deadline = std::to_string(data.calendar.start.year + lastMonth / 12) + "年" + std::to_string(lastMonth % 12 + 1) + "月の末";
    const VisibleStore store = visibleStore(game);
    model.cash = "資金 " + withCommas(store.cash) + " 円／目標 " + withCommas(scenario.targetCash) + " 円";
    const MonthSoFar now = monthSoFar(game);
    model.monthTitle = std::to_string(now.month) + "月のこれまで（" + std::to_string(now.totals.days) + "日）";
    model.month.push_back(GoalLine{"粗利", withCommas(now.totals.grossMargin) + " 円", withCommas(scenario.goalGrossMargin) + " 円以上",
                                   now.check.grossMargin});
    model.month.push_back(GoalLine{"1日の客数", oneDecimal(now.check.customersPerDay) + " 人", oneDecimal(scenario.goalCustomersPerDay) + " 人以上",
                                   now.check.customers});
    model.month.push_back(GoalLine{"廃棄の率", oneDecimal(now.check.wasteRatePct) + "%", oneDecimal(scenario.goalWasteRatePct) + "% 以下",
                                   now.check.waste});
    for (const MonthResult& r : monthResults(game))
        model.closed.push_back(GoalMonthRow{std::to_string(r.year) + "年" + std::to_string(r.month) + "月", r.check.grossMargin,
                                            r.check.customers, r.check.waste, r.check.met()});
    switch (gameEnd(game)) {
        case GameEnd::Won: model.end = "期限に資金の目標に届きました。経営は成功です。"; break;
        case GameEnd::Lost: model.end = "期限に資金の目標に届きませんでした。"; break;
        case GameEnd::CashOut: model.end = "資金が尽きました。"; break;
        case GameEnd::None: break;
    }
    return model;
}

}  // namespace sm
