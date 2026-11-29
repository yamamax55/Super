#pragma once
// The game's data read from assets/*.json (docs/detail-save-data.md section 2). MVP scope (tasks/mvp/task.md): one store, no
// competitors' AI, no flyers, no staff detail, no experiments.
#include <cstdint>
#include <array>
#include <map>
#include <string>
#include <vector>
#include "core/calendar.h"
#include "core/competitor_def.h"
#include "core/seasons.h"
#include "core/supply.h"

namespace sm {

using Yen = std::int64_t;

struct ProductDef {
    std::string id;          // "u_001"
    std::string jan;         // may be empty
    std::string name, maker, size;   // UTF-8
    std::string category;    // category id
    Yen basePrice = 0;       // yen
    double costRate = 0.7;   // 0..1
    int shelfLifeDays = 0;   // 0: no expiry
    std::string supplier;
    double unitsPerBuyer = 1.0;   // q
    double baseUtility = 0.0;
    bool startShelved = true;     // on the shelf at the start (tasks/m1-assort)
    std::string altSupplier;      // a second supplier to order from ("" none, tasks/m3-supply)
};
// u0: the "do not buy" utility; secPerUnit: seconds to stock one unit; slots: the most products on its shelf (tasks/m1-assort)
struct CategoryDef { std::string id, label; double u0 = 0.0; double secPerUnit = 0.0; int slots = 1; };
// costFactor: its unit costs against the standard (tasks/m3-supply; a second supplier is a little cheaper and slower).
struct SupplierDef { std::string id, label; int leadDays = 1; int minQty = 1; double costFactor = 1.0; };
struct SegmentDef {
    std::string id, label;
    double priceSens = 1.0;                       // multiplies the effects with segmentScale "priceSens" (eff_price_util)
    double baseWaitTolerance = 5.0;               // minutes at the registers before the wait is too long (tasks/m1-staff)
    double distCoef = 0.0;                        // how much a km to a competitor lowers its attraction (tasks/m3-compete)
    double baseVisit[3] = {0.0, 0.0, 0.0};        // log visits per household-hour, by band
    std::map<std::string, double> baseCategory;   // category id -> log rate of buying the category
};
struct DistrictDef { std::string id, label; std::map<std::string, double> households; };   // segment id -> households
// A change of the town (tasks/m3-town): from its day on, the households of a segment in a district move by households.
struct TownChange { std::string id, label, district, segment; int day = 0; double households = 0.0; };
struct EffectDef {
    std::string id, target, source, form, label;  // target: visit_rate | store_attraction | category_rate | utility | reputation_delta
    std::vector<std::string> scopeSegments, scopeCategories, scopeBands;   // empty or "*": all
    double priorMean = 0.0, priorSd = 0.0;
    double ref = 1.0, scale = 1.0, line = 0.0;   // log / saturate / threshold
    bool observable = true;
    std::string segmentScale;                    // "" or "priceSens": the term is multiplied by the segment's priceSens (B1)
};
struct StoreDef {
    Yen startCash = 0, rentPerMonth = 0, utilitiesPerHour = 0;
    Yen laborPerHour = 0;     // the staff off the registers, per hour of business
    int openMinute = 9 * 60, closeMinute = 21 * 60;   // band lengths: morning [open, 12:00), afternoon 12-17, evening [17:00, close)
    // The registers (tasks/m1-staff): the staff, the wage of one at a register, the most hours one works in a day, the registers
    // staffed at the start by band, the minutes to serve one customer and the longest wait counted.
    int staffCount = 0;
    Yen wagePerHour = 0;
    int maxHoursPerDay = 8;
    int startRegisters[3] = {0, 0, 0};
    int startStockers[3] = {0, 0, 0};   // the stocking staff at the start by band (tasks/m1-staff-ui)
    double serviceMin = 1.2, maxWaitMin = 30.0;
    Yen flyerCostPerHousehold = 0;   // the weekly flyer's cost per household of a district it goes to (tasks/m1-flyer)
    int flyerMaxItems = 20;          // the most sale items on one flyer
    double baseAttraction = 0.0, outsideAttraction = 0.0;
    int startReputation = 500;   // 0..1000
    double minPriceRatio = 0.3, maxPriceRatio = 3.0;
};

// The band's hours for the business hours: morning [open, 12:00), afternoon 12-17 (fixed), evening [17:00, close); never
// negative.
double bandHours(int openMinute, int closeMinute, int band);
// The fewest staff who can work the registers by band when one works at most maxHoursPerDay hours in a day and stays the
// whole of each band worked (tasks/m1-staff). A band of 0 hours needs nobody. INT_MAX when a band alone is longer than
// maxHoursPerDay and has a register. The counts are expected within 0..staffCount (the callers check it first: the search
// is over the counts).
int minStaffNeeded(const std::array<int, 3>& registers, const std::array<double, 3>& hours, int maxHoursPerDay);

// The scenario (docs/requirements.md F17, tasks/m1-goals): its deadline in months, the cash to reach by then, and the
// monthly goals (gross margin at least, customers a day at least, waste as a percent of revenue at most).
// One card of the first morning's guidance (docs/detail-ui.md U5, tasks/m1-guide): open names a window ("" none, "orders",
// "products", "staff"); doneWhen is the kind of command that marks it done ("none": only its own button, "order", "price",
// "staffing", "advance").
struct GuideStep { std::string title, body, open, doneWhen; };

struct ScenarioDef {
    std::string id, label;
    std::vector<GuideStep> guidance;
    int months = 12;
    Yen targetCash = 0;
    Yen goalGrossMargin = 0;
    double goalCustomersPerDay = 0.0, goalWasteRatePct = 0.0;
};

struct GameData {
    std::vector<ProductDef> products;      // id order
    std::vector<CategoryDef> categories;   // id order
    std::vector<SupplierDef> suppliers;
    std::vector<SegmentDef> segments;      // id order
    std::vector<DistrictDef> districts;    // id order
    std::vector<TownChange> townChanges;   // town.json "changes", id order (tasks/m3-town)
    std::vector<EffectDef> effects;        // id order
    StoreDef store;
    Calendar calendar;
    ScenarioDef scenario;                  // scenarios.json: the first scenario (one for now)
    std::vector<CompetitorDef> competitors;   // competitors.json, id order: their price tables (tasks/m1-compprice)
    SeasonData seasons;                    // seasons.json: the categories' months and the yearly events (tasks/m3-season)
    std::vector<SupplyEvent> supply;       // supply.json: the suppliers' price rises and stockouts (tasks/m3-supply), id order
    std::string rulesFingerprint;          // 16 hex digits (docs/detail-save-data.md section 3.2)
    std::string assetsDir;                 // where it was read from (sim/ reads events.json from it in the causal mode)

    const ProductDef* product(const std::string& id) const;
    const CategoryDef* category(const std::string& id) const;
    const SupplierDef* supplier(const std::string& id) const;
};

struct DataResult { GameData data; std::vector<std::string> problems; bool ok() const { return problems.empty(); } };
// Reads calendar.json, competitors.json, effects.json, products.json, scenarios.json, store.json and town.json from dir, sorts by id, validates everything
// (docs/detail-save-data.md section 2.2) and collects all problems. The fingerprint is FNV-1a 64 of those files in name order with
// line ends normalized to LF.
DataResult loadGameData(const std::string& dir);
std::vector<std::string> validateGameData(const GameData& data);

}  // namespace sm
