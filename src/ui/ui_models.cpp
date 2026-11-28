// The lists the MVP screens draw (ui/ui_models.h). Standard C++ only: no ImGui, no DirectX, and nothing from world/ except the
// types of world/public.h. Nothing here changes the game.
#include "ui/ui_models.h"

#include <algorithm>
#include <cmath>
#include <map>

#include "belief/why.h"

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
        rows.push_back(row);
    }
    // The rows are in product id order here; a stable sort keeps that order for equal keys.
    std::stable_sort(rows.begin(), rows.end(), [](const OrderRow& a, const OrderRow& b) {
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

}  // namespace sm
