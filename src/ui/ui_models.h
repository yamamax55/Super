#pragma once
// The lists the MVP screens draw (docs/detail-ui.md U1.1, U2.1 U2.3 U2.4 U2.7 U2.9) and of the causal mode's three windows
// (tasks/m2, U2.10 U2.11 U2.12): pure functions of the game data, the visible store, the beliefs and the observations.
// Standard C++ only: no ImGui, no DirectX, nothing from world/ beyond the types of world/public.h. Nothing here changes the
// game, and the same inputs always give the same list in the same order. Nothing here decides whether a command goes through:
// the game answers that (sim/public.h), and these functions only lay out what it answered.
// The window names are written "products" (products and price tags), "orders", "books", "why", "experiments", "whatif" and
// "beliefs" below.
#include <functional>
#include <string>
#include <vector>
#include "belief/whatif.h"
#include "books/ledger.h"
#include "sim/public.h"

namespace sm {

// The reason of a refused command as one Japanese sentence (UTF-8). Empty for CommandError::None.
std::string commandErrorText(CommandError error);

// The staff window (detail-ui.md U2.5, tasks/m1-staff-ui): the business hours, the people by band and role, what the day's
// staff costs, and yesterday's waits and shelf gaps (from the log and the visible store).
struct StaffBand {
    std::string label;                    // 「朝 9:00〜12:00」; 「朝（なし）」 for a band of 0 hours
    double hours = 0.0;
    int registers = 0, stockers = 0;
    bool noRegister = false;              // hours above 0 and no register: nobody can buy in the band
    bool hasYesterday = false;            // the log has a day
    double waitMinutes = 0.0;             // yesterday's mean wait at the registers
};
struct ShelfGapRow { std::string categoryLabel; int percent = 0; };
struct StaffModel {
    int openMinute = 0, closeMinute = 0;
    std::vector<int> openChoices, closeChoices;   // the minutes the commands take, in steps of 15
    StaffBand bands[3];
    int staffCount = 0, peopleNeeded = 0;         // the fewest people who can work these counts (minStaffNeeded)
    Yen laborToday = 0;                           // the day's labor at these hours and counts (the world's rule, section 6)
    bool hasYesterday = false;
    int waitedTooLongYesterday = 0;
    std::vector<ShelfGapRow> shelfGaps;           // yesterday's categories the stocking did not keep up with, largest first
};
StaffModel staffModel(const GameData& data, const VisibleStore& store, const ObsLog& obs);
// A flyer as one line for the flyer window (tasks/m1-flyer): 「4/5（月）〜4/11（日）  3品・2地区  費用 17,550 円」, or empty
// for none.
std::string flyerLine(const GameData& data, const Flyer& flyer);
// The units of the category sold at the markdown on the latest recorded day (tasks/m1-markdown); 0 without a day.
int markdownSoldLastDay(const GameData& data, const ObsLog& obs, const std::string& categoryId);
// A time of day in minutes as 「9:00」.
std::string clockText(int minutes);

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
    bool shelved = true;                  // on its category's shelf (tasks/m1-assort)
};
// The competitors window (tasks/m1-compprice): the category's products on our shelf with our price tag and each nearby store's
// price (0: it does not sell the category, or it is not open yet), in product id order; the stores in id order. The prices
// follow each store's index of the week (tasks/m3-rivals B2).
struct CompetitorColumn {
    std::string name, distance, strategy;   // distance: 「1.8km」
    std::string week;                       // 「今週 精肉の特売・値段の指数 0.89」, 「10/28 に開店」 (tasks/m3-rivals B2)
    bool open = true;
};
struct CompetitorPriceRow {
    std::string productId, name;
    Yen ours = 0;
    std::vector<Yen> prices;              // one per column
    std::vector<bool> onSale;             // one per column: the store holds a sale on the product's category this week
    int cheaperStores = 0;                // the open stores that sell it below our price tag
};
struct CompetitorTable { std::vector<CompetitorColumn> columns; std::vector<CompetitorPriceRow> rows; };
CompetitorTable competitorTable(const GameData& data, const VisibleStore& store, const std::string& categoryId);
// The products of the category on its shelf, and its slots (tasks/m1-assort); 0 and 0 for an unknown category.
struct ShelfUse { int used = 0, slots = 0; };
ShelfUse shelfUse(const GameData& data, const VisibleStore& store, const std::string& categoryId);
// In product id order. categoryId: only the products of that category (empty: every product).
std::vector<ProductRow> productRows(const GameData& data, const VisibleStore& store, const ObsLog& obs,
                                    const std::string& categoryId);

// One product of the orders window's table.
// A supplier an order of the product can go to (tasks/m3-supply): today's unit cost (its costFactor and price rises), and
// whether it has a stockout today.
struct SupplierChoice { std::string id, label; int leadDays = 0, minQty = 1; Yen unitCost = 0; bool stopped = false; };
struct OrderRow {
    std::string productId, name;
    std::vector<SupplierChoice> choices;  // the main supplier first, then the second one when the product has it
    std::string supplierLabel;
    int leadDays = 0;                     // days until an order arrives
    int minQty = 1;                       // the smallest order, and the multiple every order is a multiple of
    int stock = 0;                        // units on the shelf
    int inbound = 0;                      // units ordered and not arrived yet
    int suggest = 0;                      // the suggested order (0: none), a multiple of minQty
    bool stockoutYesterday = false;
    bool shelved = true;                  // on its category's shelf (tasks/m1-assort)
};
// The supplier the orders window uses for the row (m3-supply review P1): the wanted one (an index into choices) unless it has a
// stockout, else the first without one; all in a stockout (or none): the wanted one, clamped (the game answers NoSupply).
std::size_t supplierIndex(const OrderRow& row, std::size_t wanted);
// The next supplier after the current one that has no stockout (wrapping), or the current one when there is none.
std::size_t nextSupplierIndex(const OrderRow& row, std::size_t current);
// The suggestion rounded up to a multiple of the supplier's smallest order (m3-supply review P2); 0 stays 0.
int suggestFor(const OrderRow& row, const SupplierChoice* supplier);
// Out-of-stock products first, then the empty shelves, then the largest suggestion, then the product id (detail-ui.md U2.4);
// the products off the shelf last (tasks/m1-assort).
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

// The goals tab of the books window (tasks/m1-goals): the scenario, this month so far against the goals, and the closed months.
struct GoalLine { std::string label, current, goal; bool reached = false; };
struct GoalMonthRow { std::string month; bool grossMargin = false, customers = false, waste = false; int met = 0; };
struct GoalsModel {
    std::string scenario, deadline, cash;   // 「自由な経営（1年）」「2028年3月の末」「資金 3,433,135 円／目標 12,000,000 円」
    std::string monthTitle;                 // 「5月のこれまで（3日）」
    std::vector<GoalLine> month;            // gross margin, customers a day, waste rate
    std::vector<GoalMonthRow> closed;       // in time order
    std::string end;                        // the scenario's end in words; empty while it goes on
};
GoalsModel goalsModel(const Game& game);

// The weekly report and the monthly profit and loss of the books window (tasks/m1-books): a column per period, a row per item.
// The numbers come from books/ledger; this only lays them out. yen rows hold yen, the others counts.
struct LedgerRow { std::string label; bool yen = true; bool total = false; std::vector<long long> cells; };
struct LedgerTable { std::vector<std::string> columns; std::vector<LedgerRow> rows; std::string empty; };
// The latest 7 days on record against the 7 before them (the earlier column is left out without a day).
LedgerTable weekTable(const ObsLog& obs);
// A column per calendar month on record: 「4月」 when closed, 「5月（これまで）」 when not.
LedgerTable monthTable(const GameData& data, const ObsLog& obs);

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

// --- The causal mode (tasks/m2). In the basic mode the game keeps no experiment and the screens never show these. ---

// The label of an experiment's covariate as the screens word it, in kExperimentCovariates's order (the rain, the temperature,
// the weekend, the payday). The id itself for one the game does not know.
std::string covariateLabel(const std::string& covariate);
// The product's price tag today: the store's tag for it, or its standard price when the store has none.
Yen priceTagOf(const VisibleStore& store, const ProductDef& product);
// A price tag times tenths / 10 (8: 0.8, 9: 0.9) rounded to whole yen, at least 1: where the drafts of the causal windows
// start. Whole numbers only, so a tag always gives the same draft.
Yen priceTimes(Yen price, int tenths);

// One experiment of the experiments window's list (detail-ui.md U2.11).
struct ExperimentRow {
    std::string id;                        // the experiment's name ("exp1")
    std::string productId, name;
    Yen basePrice = 0, testPrice = 0;      // the price tag when it began, and the price tried
    std::string assignmentLabel;           // lottery or alternation, in the screens' words
    std::string causesLabel;               // the causes looked into, joined with a dot (empty: none)
    std::string progress;                  // the experiment's own day out of its length while it runs, "over" once it is
    bool finished = false;
    bool adopted = false;                  // its estimate was taken into the beliefs
};
// In the game's order (oldest first). today: the store's day. finished: whether the experiment of that id is over (the game's
// experimentFinished: the rule stays in sim/).
std::vector<ExperimentRow> experimentRows(const GameData& data, const std::vector<ExperimentPlan>& plans,
                                          const std::vector<Evidence>& adopted, int today,
                                          const std::function<bool(const std::string&)>& finished);

// The numbers of one finished experiment's result, as the screens' sentences (detail-ui.md U2.11). The numbers come from
// belief/experiment; only the words are made here.
struct ExperimentResultRow {
    std::string diff;                      // the difference between the two groups, as a signed percentage
    std::string range;                     // its 95% interval: the low and the high bound
    std::string chance;                    // how often chance alone gives a difference this large: "once in N", or the words
                                           // for less often than once in 10,000
    std::string groups;                    // the days of each group: those of the tried price and of the current price
    std::vector<std::string> warnings;     // the cautions, as belief/experiment wrote them
};
ExperimentResultRow experimentResultRow(const ExperimentResult& result);

// One line of the what-if window's table (detail-ui.md U2.10): a 7-day outlook with its 10 / 50 / 90% band. The line is
// named by its label (the quantity) and, under it, by its note (at which price; empty: none).
struct WhatIfRow {
    std::string label;
    std::string note;
    Band3 band;
    bool money = false;                    // yen (false: units)
};
struct WhatIfModel {
    bool available = false;                // false: no recorded day to compare with (rows is empty)
    std::vector<WhatIfRow> rows;           // units at the current price, at the new price; revenue, gross margin and the gross
                                           // margin's difference at the new price
};
WhatIfModel whatIfModel(const WhatIfResult& result);

// One row of the beliefs window's table (detail-ui.md U2.12). Its name is apart from belief/'s BeliefRow, as the design asks.
struct BeliefViewRow {
    std::string effectId;
    std::string label;                     // the effect's label (effects.json); its id when the data has no label
    double mean = 0.0, sd = 0.0;           // what is believed, and how wide that is
    std::string certainty;                 // belief/beliefs certaintyLabel: how sure the belief is, in its words
    int evidence = 0;                      // the estimates taken in
    bool fromHint = false;                 // the row was added by the inquiry (sim's inquire): its effect cannot be observed
};
// In the beliefs' order (effect id order).
std::vector<BeliefViewRow> beliefRows(const GameData& data, const Beliefs& beliefs);

}  // namespace sm
