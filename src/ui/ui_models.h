#pragma once
// The lists the MVP screens draw (docs/detail-ui.md U1.1, U2.1 U2.3 U2.4 U2.7 U2.9): pure functions of the game data, the
// visible store, the beliefs and the observations. Standard C++ only: no ImGui, no DirectX, nothing from world/ beyond the
// types of world/public.h. Nothing here changes the game, and the same inputs always give the same list in the same order.
// The window names are written "products" (products and price tags), "orders", "books" and "why" below.
#include <string>
#include <vector>
#include "sim/public.h"

namespace sm {

// The reason of a refused command as one Japanese sentence (UTF-8). Empty for CommandError::None.
std::string commandErrorText(CommandError error);

// One product of the products window's table. soldYesterday and stockoutYesterday come from the product's record
// of the latest day in the log; recorded is false when the log has no record of that day for it (the first morning).
struct ProductRow {
    std::string productId, categoryId;
    std::string name, maker, size;        // the product's name, maker and capacity (products.json)
    std::string categoryLabel;
    Yen basePrice = 0, price = 0;         // the standard price and today's price tag
    int stock = 0;                        // units on the shelf
    int soldYesterday = 0;                // units sold on the latest recorded day, all bands
    bool recorded = false;
    bool stockoutYesterday = false;       // it was out of stock in some band that day
};
// In product id order. categoryId: only the products of that category (empty: every product).
std::vector<ProductRow> productRows(const GameData& data, const VisibleStore& store, const ObsLog& obs,
                                    const std::string& categoryId);

// One product of the orders window's table.
struct OrderRow {
    std::string productId, name;
    std::string supplierLabel;
    int leadDays = 0;                     // days until an order arrives
    int minQty = 1;                       // the smallest order, and the multiple every order is a multiple of
    int stock = 0;                        // units on the shelf
    int inbound = 0;                      // units ordered and not arrived yet
    int suggest = 0;                      // the suggested order (0: none), a multiple of minQty
    bool stockoutYesterday = false;
};
// Out-of-stock products first, then the empty shelves, then the largest suggestion, then the product id (detail-ui.md U2.4).
// suggest (detail-ui.md U-18): the mean units sold over the latest recorded days (at most 7) x (leadDays + 1) - stock -
// inbound, at least 0, rounded up to a multiple of minQty. It is 0 until the log has a day.
std::vector<OrderRow> orderRows(const GameData& data, const VisibleStore& store, const ObsLog& obs);

// One order not arrived yet, in order number order.
struct PendingOrderRow { int orderNo = 0; std::string name; int qty = 0; int daysUntil = 0; };
std::vector<PendingOrderRow> pendingOrderRows(const GameData& data, const VisibleStore& store);

// The books window's list, from the day summaries of the log.
struct BooksDay {
    int day = 0;
    std::string label;                    // the day's name in words (day 1 of the game for day 0)
    Yen revenue = 0, grossMargin = 0, waste = 0, cashEnd = 0;
};
struct BooksModel {
    std::vector<BooksDay> days;           // day order
    int totalDays = 0;                    // the number of days the totals cover (at most 7, 0 until the log has a day)
    Yen revenue7 = 0, grossMargin7 = 0, waste7 = 0;   // the totals of the latest totalDays days (cash is a balance: not added)
};
BooksModel booksModel(const ObsLog& obs);

// The why window: the change of a value from the previous day, split into rows (belief/why makes the split).
struct WhyRow {
    std::string effectId;                 // empty for the row of the rest ("other")
    std::string label;
    double percent = 0.0;                 // (exp(logContribution) - 1) x 100
    int sign = 0;                         // +1: the cause raises the value, -1: it lowers the value, 0: no change
};
struct WhyTable {
    bool available = false;               // false: there is no previous day to compare with (or the previous value is 0)
    double previous = 0.0, now = 0.0;     // the previous day's value and the day's
    double changePercent = 0.0;           // (now / previous - 1) x 100
    std::vector<WhyRow> rows;             // effect id order, the row of the rest last
};
struct WhyModel {
    WhyTable customers;                   // the day's customers against the previous day
    bool hasProduct = false;              // a product was given
    WhyTable product;                     // its units sold against the previous day
};
// day: the day to explain. productId: a product for its units sold (empty: the customers only).
WhyModel whyModel(const GameData& data, const Beliefs& beliefs, const ObsLog& obs, int day, const std::string& productId);

}  // namespace sm
