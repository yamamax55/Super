#include "core/game_data.h"

#include <array>
#include <algorithm>
#include <climits>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/competitors.h"
#include "core/rng.h"
#include "vendor/json.hpp"

namespace sm {
namespace {

using nlohmann::json;

// The files of the game data, in name order (the fingerprint follows this order).
constexpr const char* const kFiles[] = {"calendar.json", "competitors.json", "effects.json", "products.json", "scenarios.json", "seasons.json",
                                        "store.json", "supply.json", "town.json"};
constexpr const char* const kTargets[] = {"category_rate", "comp_attraction", "markdown_scale", "reputation_delta",
                                           "store_attraction", "utility", "visit_rate", "wait_tolerance"};
constexpr const char* const kForms[] = {"linear", "log", "saturate", "threshold"};

std::string hex16(std::uint64_t value) {
    static const char* const digits = "0123456789abcdef";
    std::string out(16, '0');
    for (std::size_t i = out.size(); i-- > 0;) {
        out[i] = digits[static_cast<std::size_t>(value & 0xFu)];
        value >>= 4;
    }
    return out;
}

// The bytes of the file. False when it cannot be read.
bool readText(const std::string& path, std::string& out) {
    // u8path: the path is UTF-8. The narrow API of Windows would take it in the ANSI code page and miss a Japanese folder name.
    std::ifstream in(std::filesystem::u8path(path), std::ios::binary);
    if (!in) return false;
    std::ostringstream buffer;
    buffer << in.rdbuf();
    out = buffer.str();
    return true;
}

// CRLF becomes LF. A lone CR stays.
std::string toLf(std::string_view bytes) {
    std::string out;
    out.reserve(bytes.size());
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        if (bytes[i] == '\r' && i + 1 < bytes.size() && bytes[i + 1] == '\n') continue;
        out.push_back(bytes[i]);
    }
    return out;
}

[[noreturn]] void fail(const std::string& message) { throw std::runtime_error(message); }

// Places in a file for the messages, like "segments[2].baseVisit[1]".
std::string fieldAt(const std::string& place, const std::string& key) { return place + "." + key; }
std::string itemAt(const std::string& place, std::size_t index) { return place + "[" + std::to_string(index) + "]"; }
std::string quoted(const std::string& value) { return "\"" + value + "\""; }

// One value of another type than expected is an error naming its place.
std::string asText(const json& value, const std::string& place) {
    if (!value.is_string()) fail(place + " is not a string");
    return value.get<std::string>();
}
double asNumber(const json& value, const std::string& place) {
    if (!value.is_number()) fail(place + " is not a number");
    return value.get<double>();
}
std::int64_t asInteger(const json& value, const std::string& place) {
    if (!value.is_number_integer()) fail(place + " is not an integer");
    return value.get<std::int64_t>();
}
bool asFlag(const json& value, const std::string& place) {
    if (!value.is_boolean()) fail(place + " is not a boolean");
    return value.get<bool>();
}
std::vector<std::string> asTexts(const json& value, const std::string& place) {
    if (!value.is_array()) fail(place + " is not an array");
    std::vector<std::string> items;
    for (std::size_t i = 0; i < value.size(); ++i) items.push_back(asText(value.at(i), itemAt(place, i)));
    return items;
}
std::map<std::string, double> asNumbers(const json& value, const std::string& place) {
    if (!value.is_object()) fail(place + " is not an object");
    std::map<std::string, double> items;
    for (json::const_iterator it = value.begin(); it != value.end(); ++it) {
        items.emplace(it.key(), asNumber(it.value(), fieldAt(place, it.key())));
    }
    return items;
}

// Members of an object. A missing member is an error naming its place.
const json& field(const json& object, const char* key, const std::string& place) {
    if (!object.is_object()) fail(place + " is not an object");
    const json::const_iterator it = object.find(key);
    if (it == object.end()) fail(fieldAt(place, key) + " is missing");
    return *it;
}
// Null when the member is absent (for the members with a default).
const json* opt(const json& object, const char* key) {
    const json::const_iterator it = object.find(key);
    return it == object.end() ? nullptr : &*it;
}
std::string getText(const json& object, const char* key, const std::string& place) {
    return asText(field(object, key, place), fieldAt(place, key));
}
double getNumber(const json& object, const char* key, const std::string& place) {
    return asNumber(field(object, key, place), fieldAt(place, key));
}
std::int64_t getInteger(const json& object, const char* key, const std::string& place) {
    return asInteger(field(object, key, place), fieldAt(place, key));
}
double getNumberOr(const json& object, const char* key, double fallback, const std::string& place) {
    const json* value = opt(object, key);
    return value == nullptr ? fallback : asNumber(*value, fieldAt(place, key));
}
const json& getTable(const json& doc, const char* key, const char* file) {
    const std::string place(file);
    const json& value = field(doc, key, place);
    if (!value.is_array()) fail(place + "." + key + " is not an array");
    return value;
}

template <class Row>
void sortById(std::vector<Row>& rows) {
    std::stable_sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.id < b.id; });
}

// Each reader stores nothing unless the whole file was read.
void readCatalog(const json& doc, GameData& data) {
    GameData part;
    const json& categories = getTable(doc, "categories", "products.json");
    for (std::size_t i = 0; i < categories.size(); ++i) {
        const json& row = categories.at(i);
        const std::string place = itemAt("categories", i);
        part.categories.push_back(
            CategoryDef{getText(row, "id", place), getText(row, "label", place), getNumber(row, "u0", place), getNumber(row, "secPerUnit", place),
                        static_cast<int>(getInteger(row, "slots", place))});
    }
    const json& suppliers = getTable(doc, "suppliers", "products.json");
    for (std::size_t i = 0; i < suppliers.size(); ++i) {
        const json& row = suppliers.at(i);
        const std::string place = itemAt("suppliers", i);
        SupplierDef supplier;
        supplier.id = getText(row, "id", place);
        supplier.label = getText(row, "label", place);
        supplier.leadDays = static_cast<int>(getInteger(row, "leadDays", place));
        supplier.minQty = static_cast<int>(getInteger(row, "minQty", place));
        supplier.costFactor = getNumberOr(row, "costFactor", 1.0, place);
        part.suppliers.push_back(std::move(supplier));
    }
    const json& products = getTable(doc, "products", "products.json");
    for (std::size_t i = 0; i < products.size(); ++i) {
        const json& row = products.at(i);
        const std::string place = itemAt("products", i);
        ProductDef product;
        product.id = getText(row, "id", place);
        product.jan = getText(row, "jan", place);
        product.name = getText(row, "name", place);
        product.maker = getText(row, "maker", place);
        product.size = getText(row, "size", place);
        product.category = getText(row, "category", place);
        product.basePrice = getInteger(row, "basePrice", place);
        product.costRate = getNumber(row, "costRate", place);
        product.shelfLifeDays = static_cast<int>(getInteger(row, "shelfLifeDays", place));
        product.supplier = getText(row, "supplier", place);
        if (const json* alt = opt(row, "altSupplier")) product.altSupplier = asText(*alt, fieldAt(place, "altSupplier"));
        product.unitsPerBuyer = getNumber(row, "unitsPerBuyer", place);
        product.baseUtility = getNumber(row, "baseUtility", place);
        if (const json* shelved = opt(row, "startShelved")) product.startShelved = asFlag(*shelved, fieldAt(place, "startShelved"));
        part.products.push_back(std::move(product));
    }
    sortById(part.categories);
    sortById(part.suppliers);
    sortById(part.products);
    data.categories = std::move(part.categories);
    data.suppliers = std::move(part.suppliers);
    data.products = std::move(part.products);
}

void readStore(const json& doc, GameData& data) {
    const std::string place = "store";
    StoreDef store;
    store.startCash = getInteger(doc, "startCash", place);
    store.rentPerMonth = getInteger(doc, "rentPerMonth", place);
    store.utilitiesPerHour = getInteger(doc, "utilitiesPerHour", place);
    store.laborPerHour = getInteger(doc, "laborPerHour", place);
    store.openMinute = static_cast<int>(getInteger(doc, "openMinute", place));
    store.closeMinute = static_cast<int>(getInteger(doc, "closeMinute", place));
    store.staffCount = static_cast<int>(getInteger(doc, "staffCount", place));
    store.wagePerHour = getInteger(doc, "wagePerHour", place);
    store.maxHoursPerDay = static_cast<int>(getInteger(doc, "maxHoursPerDay", place));
    for (const char* key : {"startRegisters", "startStockers"}) {
        const std::string countsPlace = fieldAt(place, key);
        const json& counts = field(doc, key, place);
        if (!counts.is_array() || counts.size() != 3) fail(countsPlace + " is not an array of 3 integers");
        int* into = std::string(key) == "startRegisters" ? store.startRegisters : store.startStockers;
        for (std::size_t band = 0; band < 3; ++band) {
            const json& count = counts.at(band);
            if (!count.is_number_integer()) fail(itemAt(countsPlace, band) + " is not an integer");
            into[band] = count.get<int>();
        }
    }
    store.serviceMin = getNumber(doc, "serviceMin", place);
    store.maxWaitMin = getNumber(doc, "maxWaitMin", place);
    store.flyerCostPerHousehold = getInteger(doc, "flyerCostPerHousehold", place);
    store.flyerMaxItems = static_cast<int>(getInteger(doc, "flyerMaxItems", place));
    store.baseAttraction = getNumber(doc, "baseAttraction", place);
    store.outsideAttraction = getNumber(doc, "outsideAttraction", place);
    store.startReputation = static_cast<int>(getInteger(doc, "startReputation", place));
    store.minPriceRatio = getNumber(doc, "minPriceRatio", place);
    store.maxPriceRatio = getNumber(doc, "maxPriceRatio", place);
    data.store = store;
}

void readTown(const json& doc, GameData& data) {
    std::vector<SegmentDef> segments;
    const json& segmentRows = getTable(doc, "segments", "town.json");
    for (std::size_t i = 0; i < segmentRows.size(); ++i) {
        const json& row = segmentRows.at(i);
        const std::string place = itemAt("segments", i);
        SegmentDef segment;
        segment.id = getText(row, "id", place);
        segment.label = getText(row, "label", place);
        segment.priceSens = getNumber(row, "priceSens", place);
        segment.baseWaitTolerance = getNumber(row, "baseWaitTolerance", place);
        segment.distCoef = getNumber(row, "distCoef", place);
        const std::string visitPlace = fieldAt(place, "baseVisit");
        const json& visit = field(row, "baseVisit", place);
        if (!visit.is_array() || visit.size() != 3) fail(visitPlace + " is not an array of 3 numbers");
        for (std::size_t band = 0; band < 3; ++band) segment.baseVisit[band] = asNumber(visit.at(band), itemAt(visitPlace, band));
        segment.baseCategory = asNumbers(field(row, "baseCategory", place), fieldAt(place, "baseCategory"));
        segments.push_back(std::move(segment));
    }
    std::vector<DistrictDef> districts;
    const json& districtRows = getTable(doc, "districts", "town.json");
    for (std::size_t i = 0; i < districtRows.size(); ++i) {
        const json& row = districtRows.at(i);
        const std::string place = itemAt("districts", i);
        DistrictDef district;
        district.id = getText(row, "id", place);
        district.label = getText(row, "label", place);
        district.households = asNumbers(field(row, "households", place), fieldAt(place, "households"));
        districts.push_back(std::move(district));
    }
    // The town's changes over the year (tasks/m3-town), optional.
    std::vector<TownChange> changes;
    if (const json* rows = opt(doc, "changes")) {
        if (!rows->is_array()) fail("town.json: changes is not an array");
        for (std::size_t i = 0; i < rows->size(); ++i) {
            const json& row = rows->at(i);
            const std::string place = itemAt("changes", i);
            TownChange change;
            change.id = getText(row, "id", place);
            change.label = getText(row, "label", place);
            change.district = getText(row, "district", place);
            change.segment = getText(row, "segment", place);
            change.day = static_cast<int>(getInteger(row, "day", place));
            change.households = getNumber(row, "households", place);
            changes.push_back(std::move(change));
        }
    }
    sortById(segments);
    sortById(districts);
    sortById(changes);
    data.segments = std::move(segments);
    data.districts = std::move(districts);
    data.townChanges = std::move(changes);
}

void readEffects(const json& doc, GameData& data) {
    std::vector<EffectDef> effects;
    const json& effectRows = getTable(doc, "effects", "effects.json");
    for (std::size_t i = 0; i < effectRows.size(); ++i) {
        const json& row = effectRows.at(i);
        const std::string place = itemAt("effects", i);
        EffectDef effect;
        effect.id = getText(row, "id", place);
        effect.target = getText(row, "target", place);
        effect.source = getText(row, "source", place);
        effect.form = getText(row, "form", place);
        effect.label = getText(row, "label", place);
        if (const json* scope = opt(row, "scopeSegments")) effect.scopeSegments = asTexts(*scope, fieldAt(place, "scopeSegments"));
        if (const json* scope = opt(row, "scopeCategories")) {
            effect.scopeCategories = asTexts(*scope, fieldAt(place, "scopeCategories"));
        }
        if (const json* scope = opt(row, "scopeBands")) effect.scopeBands = asTexts(*scope, fieldAt(place, "scopeBands"));
        effect.priorMean = getNumber(row, "priorMean", place);
        effect.priorSd = getNumber(row, "priorSd", place);
        effect.ref = getNumberOr(row, "ref", 1.0, place);
        effect.scale = getNumberOr(row, "scale", 1.0, place);
        effect.line = getNumberOr(row, "line", 0.0, place);
        if (const json* observable = opt(row, "observable")) effect.observable = asFlag(*observable, fieldAt(place, "observable"));
        if (opt(row, "segmentScale")) effect.segmentScale = getText(row, "segmentScale", place);
        effects.push_back(std::move(effect));
    }
    sortById(effects);
    data.effects = std::move(effects);
}

// competitors.json (tasks/m1-compprice): the nearby stores and what their price tables are made from.
void readCompetitors(const json& doc, GameData& data) {
    const json& rows = getTable(doc, "competitors", "competitors.json");
    std::vector<CompetitorDef> competitors;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const json& row = rows.at(i);
        const std::string place = itemAt("competitors", i);
        CompetitorDef competitor;
        competitor.id = getText(row, "id", place);
        competitor.name = getText(row, "name", place);
        competitor.strategy = getText(row, "strategy", place);
        competitor.note = getText(row, "note", place);
        competitor.distanceKm = getNumber(row, "distanceKm", place);
        competitor.priceIndex = getNumber(row, "priceIndex", place);
        competitor.baseAttraction = getNumber(row, "baseAttraction", place);
        competitor.policy = getText(row, "policy", place);
        competitor.minIndex = static_cast<int>(getInteger(row, "minIndex", place));
        competitor.openDay = static_cast<int>(getInteger(row, "openDay", place));
        if (const json* close = opt(row, "closeDay")) competitor.closeDay = static_cast<int>(asInteger(*close, fieldAt(place, "closeDay")));
        const json& km = field(row, "districtKm", place);
        if (!km.is_object()) fail(fieldAt(place, "districtKm") + " is not an object");
        for (auto it = km.begin(); it != km.end(); ++it)
            competitor.districtKm[it.key()] = asNumber(it.value(), fieldAt(fieldAt(place, "districtKm"), it.key()));
        competitor.categories = asTexts(field(row, "categories", place), fieldAt(place, "categories"));
        const json& index = field(row, "categoryIndex", place);
        if (!index.is_object()) fail(fieldAt(place, "categoryIndex") + " is not an object");
        for (auto it = index.begin(); it != index.end(); ++it)
            competitor.categoryIndex[it.key()] = asNumber(it.value(), fieldAt(fieldAt(place, "categoryIndex"), it.key().c_str()));
        competitors.push_back(std::move(competitor));
    }
    sortById(competitors);
    data.competitors = std::move(competitors);
}

// seasons.json (tasks/m3-season): each category's twelve months and the yearly events, sorted by id.
void readSeasons(const json& doc, GameData& data) {
    SeasonData seasons;
    const std::string file = "seasons.json";
    const json& months = field(doc, "monthSeason", file);
    if (!months.is_object()) fail("seasons.json: monthSeason is not an object");
    for (auto it = months.begin(); it != months.end(); ++it) {
        const std::string place = fieldAt("monthSeason", it.key());
        if (!it.value().is_array() || it.value().size() != 12) fail(place + " is not twelve numbers");
        std::array<double, 12> values{};
        for (std::size_t m = 0; m < 12; ++m) values[m] = asNumber(it.value().at(m), itemAt(place, m));
        seasons.monthSeason[it.key()] = values;
    }
    const json& events = getTable(doc, "events", "seasons.json");
    for (std::size_t i = 0; i < events.size(); ++i) {
        const json& row = events.at(i);
        const std::string place = itemAt("events", i);
        SeasonEvent event;
        event.id = getText(row, "id", place);
        event.label = getText(row, "label", place);
        const json& from = field(row, "from", place);
        const json& to = field(row, "to", place);
        event.from = MonthDay{static_cast<int>(getInteger(from, "month", fieldAt(place, "from"))),
                              static_cast<int>(getInteger(from, "day", fieldAt(place, "from")))};
        event.to = MonthDay{static_cast<int>(getInteger(to, "month", fieldAt(place, "to"))),
                            static_cast<int>(getInteger(to, "day", fieldAt(place, "to")))};
        event.visit = getNumber(row, "visit", place);
        const json& categories = field(row, "categories", place);
        if (!categories.is_object()) fail(fieldAt(place, "categories") + " is not an object");
        for (auto it = categories.begin(); it != categories.end(); ++it)
            event.categories[it.key()] = asNumber(it.value(), fieldAt(fieldAt(place, "categories"), it.key()));
        seasons.events.push_back(std::move(event));
    }
    sortById(seasons.events);
    data.seasons = std::move(seasons);
}

// supply.json (tasks/m3-supply): the suppliers' events, sorted by id.
void readSupply(const json& doc, GameData& data) {
    const json& rows = getTable(doc, "events", "supply.json");
    std::vector<SupplyEvent> events;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const json& row = rows.at(i);
        const std::string place = itemAt("events", i);
        SupplyEvent event;
        event.id = getText(row, "id", place);
        event.supplierId = getText(row, "supplier", place);
        event.kind = getText(row, "kind", place);
        event.from = static_cast<int>(getInteger(row, "from", place));
        event.to = static_cast<int>(getInteger(row, "to", place));
        event.factor = getNumber(row, "factor", place);
        events.push_back(std::move(event));
    }
    sortById(events);
    data.supply = std::move(events);
}

void readScenarios(const json& doc, GameData& data) {
    const json& rows = getTable(doc, "scenarios", "scenarios.json");
    if (rows.empty()) fail("scenarios.json: no scenario");
    const json& row = rows.at(0);
    const std::string place = itemAt("scenarios", 0);
    ScenarioDef scenario;
    scenario.id = getText(row, "id", place);
    scenario.label = getText(row, "label", place);
    scenario.months = static_cast<int>(getInteger(row, "months", place));
    scenario.targetCash = getInteger(row, "targetCash", place);
    const std::string goalsPlace = fieldAt(place, "goals");
    const json& goals = field(row, "goals", place);
    scenario.goalGrossMargin = getInteger(goals, "grossMargin", goalsPlace);
    scenario.goalCustomersPerDay = getNumber(goals, "customersPerDay", goalsPlace);
    scenario.goalWasteRatePct = getNumber(goals, "wasteRatePct", goalsPlace);
    if (const json* steps = opt(row, "guidance")) {
        if (!steps->is_array()) fail(fieldAt(place, "guidance") + " is not an array");
        for (std::size_t i = 0; i < steps->size(); ++i) {
            const json& step = steps->at(i);
            const std::string stepPlace = itemAt(fieldAt(place, "guidance"), i);
            scenario.guidance.push_back(GuideStep{getText(step, "title", stepPlace), getText(step, "body", stepPlace),
                                                  getText(step, "open", stepPlace), getText(step, "doneWhen", stepPlace)});
        }
    }
    data.scenario = scenario;
}

void readCalendar(const json& doc, GameData& data) {
    const std::string place = "calendar";
    const std::string startPlace = fieldAt(place, "start");
    const json& start = field(doc, "start", place);
    Calendar calendar;
    calendar.start.year = static_cast<int>(getInteger(start, "year", startPlace));
    calendar.start.month = static_cast<int>(getInteger(start, "month", startPlace));
    calendar.start.day = static_cast<int>(getInteger(start, "day", startPlace));
    calendar.paydayOfMonth = static_cast<int>(getInteger(doc, "paydayOfMonth", place));
    data.calendar = calendar;
}

// Ids must be unique inside a table.
template <class Row>
void checkIds(const char* table, const std::vector<Row>& rows, std::vector<std::string>& problems) {
    std::set<std::string> ids;
    for (const Row& row : rows) {
        if (!ids.insert(row.id).second) problems.push_back(std::string(table) + ": duplicate id " + quoted(row.id));
    }
}

template <std::size_t N>
bool oneOf(const char* const (&names)[N], const std::string& name) {
    for (const char* candidate : names) {
        if (name == candidate) return true;
    }
    return false;
}

// The value in a message, like "(0)".
std::string counted(int value) { return "(" + std::to_string(value) + ")"; }
std::string counted(std::int64_t value) { return "(" + std::to_string(value) + ")"; }
std::string counted(double value) { return "(" + std::to_string(value) + ")"; }

std::vector<std::string> collectProblems(const GameData& data) {
    std::vector<std::string> problems;
    std::set<std::string> categoryIds, supplierIds;   // what the products may refer to
    for (const CategoryDef& category : data.categories) categoryIds.insert(category.id);
    for (const SupplierDef& supplier : data.suppliers) supplierIds.insert(supplier.id);
    checkIds("categories", data.categories, problems);
    checkIds("suppliers", data.suppliers, problems);
    checkIds("products", data.products, problems);
    for (const ProductDef& product : data.products) {
        const std::string place = "product " + quoted(product.id);
        if (categoryIds.count(product.category) == 0) problems.push_back(place + ": unknown category " + quoted(product.category));
        if (supplierIds.count(product.supplier) == 0) problems.push_back(place + ": unknown supplier " + quoted(product.supplier));
        if (!product.altSupplier.empty() && (supplierIds.count(product.altSupplier) == 0 || product.altSupplier == product.supplier)) {
            problems.push_back(place + ": altSupplier must be another known supplier " + quoted(product.altSupplier));   // m3-supply
        }
        if (product.basePrice <= 0) problems.push_back(place + ": basePrice must be above 0 " + counted(product.basePrice));
        if (!(product.costRate >= 0.0 && product.costRate <= 1.0)) {
            problems.push_back(place + ": costRate must be within 0..1 " + counted(product.costRate));
        }
        if (product.shelfLifeDays < 0) problems.push_back(place + ": shelfLifeDays must be 0 or more " + counted(product.shelfLifeDays));
    }
    for (const CategoryDef& category : data.categories) {
        if (!(category.secPerUnit >= 0.0)) {
            problems.push_back("category " + quoted(category.id) + ": secPerUnit must be 0 or more " + counted(category.secPerUnit));
        }
        int shelved = 0;   // the products on its shelf at the start (tasks/m1-assort)
        for (const ProductDef& product : data.products) shelved += product.category == category.id && product.startShelved ? 1 : 0;
        if (category.slots < 1) problems.push_back("category " + quoted(category.id) + ": slots must be 1 or more " + counted(category.slots));
        else if (shelved > category.slots) {
            problems.push_back("category " + quoted(category.id) + ": more products start on the shelf than its slots " + counted(shelved));
        }
    }
    for (const SupplierDef& supplier : data.suppliers) {
        const std::string place = "supplier " + quoted(supplier.id);
        if (supplier.minQty < 1) problems.push_back(place + ": minQty must be 1 or more " + counted(supplier.minQty));
        if (supplier.leadDays < 0) problems.push_back(place + ": leadDays must be 0 or more " + counted(supplier.leadDays));
        if (!(supplier.costFactor > 0.0)) problems.push_back(place + ": costFactor must be above 0 " + counted(supplier.costFactor));
    }
    const StoreDef& store = data.store;
    if (!(store.openMinute >= 0 && store.openMinute <= 12 * 60)) problems.push_back("store: openMinute must be within 0..720 " + counted(store.openMinute));
    if (!(store.closeMinute >= 17 * 60 && store.closeMinute <= 24 * 60)) problems.push_back("store: closeMinute must be within 1020..1440 " + counted(store.closeMinute));
    if (!(store.minPriceRatio > 0.0 && store.minPriceRatio <= 1.0 && store.maxPriceRatio >= 1.0)) {
        problems.push_back("store: the price ratios must be 0 < min <= 1 <= max");
    }
    if (store.startCash < 0) problems.push_back("store: startCash must be 0 or more " + counted(store.startCash));
    if (store.staffCount < 0 || store.wagePerHour < 0 || store.maxHoursPerDay < 1) {
        problems.push_back("store: staffCount and wagePerHour must be 0 or more, maxHoursPerDay 1 or more");
    }
    bool registersInRange = true;
    for (int band = 0; band < 3; ++band) {
        if (store.startRegisters[band] < 0 || store.startStockers[band] < 0
            || store.startRegisters[band] + store.startStockers[band] > store.staffCount) {
            problems.push_back("store: startRegisters + startStockers must be within 0..staffCount "
                               + counted(store.startRegisters[band] + store.startStockers[band]));
            registersInRange = false;
        }
    }
    // The start must pass the same checks as a save of it (m1-staff reviews P2): steps of 15 minutes, and registers the staff
    // can work.
    if (store.openMinute % 15 != 0 || store.closeMinute % 15 != 0) problems.push_back("store: the business hours must be in steps of 15 minutes");
    const std::array<int, 3> start{store.startRegisters[0] + store.startStockers[0], store.startRegisters[1] + store.startStockers[1],
                                   store.startRegisters[2] + store.startStockers[2]};
    const std::array<double, 3> hours{bandHours(store.openMinute, store.closeMinute, 0), bandHours(store.openMinute, store.closeMinute, 1),
                                      bandHours(store.openMinute, store.closeMinute, 2)};
    if (registersInRange && minStaffNeeded(start, hours, store.maxHoursPerDay) > store.staffCount) {
        problems.push_back("store: the staff cannot work startRegisters and startStockers in the business hours");
    }
    if (!(store.serviceMin > 0.0 && store.maxWaitMin > 0.0)) problems.push_back("store: serviceMin and maxWaitMin must be above 0");
    if (store.flyerCostPerHousehold < 0 || store.flyerMaxItems < 1) {
        problems.push_back("store: flyerCostPerHousehold must be 0 or more, flyerMaxItems 1 or more");
    }
    const ScenarioDef& scenario = data.scenario;
    if (scenario.months < 1 || scenario.targetCash < 0 || scenario.goalGrossMargin < 0 || !(scenario.goalCustomersPerDay >= 0.0)
        || !(scenario.goalWasteRatePct >= 0.0)) {
        problems.push_back("scenario " + quoted(scenario.id) + ": months must be 1 or more and the goals 0 or more");
    }
    constexpr const char* const kOpens[] = {"", "orders", "products", "staff"};
    constexpr const char* const kDoneWhen[] = {"none", "order", "price", "staffing", "advance"};
    for (const GuideStep& step : scenario.guidance) {
        if (!oneOf(kOpens, step.open) || !oneOf(kDoneWhen, step.doneWhen)) {
            problems.push_back("scenario " + quoted(scenario.id) + ": guidance " + quoted(step.title) + " has an unknown open or doneWhen");
        }
    }
    checkIds("segments", data.segments, problems);
    for (const SegmentDef& segment : data.segments) {
        if (!(segment.baseWaitTolerance > 0.0)) {
            problems.push_back("segment " + quoted(segment.id) + ": baseWaitTolerance must be above 0 " + counted(segment.baseWaitTolerance));
        }
    }
    checkIds("districts", data.districts, problems);
    // The town's changes (tasks/m3-town): a known district and segment, a day 0 or later, a label, and never fewer than 0
    // households once every change of the pair is in.
    checkIds("town changes", data.townChanges, problems);
    std::map<std::string, double> households;   // "segment@district" -> households after every change
    for (const DistrictDef& district : data.districts)
        for (const auto& [segment, homes] : district.households) households[segment + "@" + district.id] = homes;
    for (const TownChange& change : data.townChanges) {
        const std::string place = "town change " + quoted(change.id);
        bool knownDistrict = false, knownSegment = false;
        for (const DistrictDef& d : data.districts) knownDistrict = knownDistrict || d.id == change.district;
        for (const SegmentDef& s : data.segments) knownSegment = knownSegment || s.id == change.segment;
        if (!knownDistrict || !knownSegment) problems.push_back(place + ": unknown district or segment");
        if (change.day < 0) problems.push_back(place + ": day must be 0 or more " + counted(change.day));
        if (change.label.empty()) problems.push_back(place + ": the label is empty");
        households[change.segment + "@" + change.district] += change.households;
    }
    for (const auto& [pair, homes] : households)
        if (homes < 0.0) problems.push_back("town changes: the households of " + pair + " fall below 0 " + counted(homes));
    for (const DistrictDef& district : data.districts) {
        for (const auto& [segment, households] : district.households) {
            if (!(households >= 0.0)) {
                problems.push_back("district " + quoted(district.id) + ": households of " + quoted(segment) + " must be 0 or more "
                                   + counted(households));
            }
        }
    }
    for (const EffectDef& effect : data.effects) {
        const std::string place = "effect " + quoted(effect.id);
        if (!oneOf(kTargets, effect.target)) problems.push_back(place + ": unknown target " + quoted(effect.target));
        if (!oneOf(kForms, effect.form)) problems.push_back(place + ": unknown form " + quoted(effect.form));
        if (!(effect.priorSd >= 0.0)) problems.push_back(place + ": priorSd must be 0 or more " + counted(effect.priorSd));
        if (!effect.segmentScale.empty() && effect.segmentScale != "priceSens") {
            problems.push_back(place + ": unknown segmentScale " + quoted(effect.segmentScale));
        }
        if (effect.form == "saturate" && !(effect.scale > 0.0)) {
            problems.push_back(place + ": the form saturate needs scale above 0 " + counted(effect.scale));
        }
    }
    checkIds("effects", data.effects, problems);
    for (const std::string& problem : competitorProblems(data.competitors, data.categories)) problems.push_back(problem);
    for (const std::string& problem : competitorShareProblems(data)) problems.push_back(problem);
    std::vector<std::string> seasonCategories;   // tasks/m3-season
    for (const CategoryDef& category : data.categories) seasonCategories.push_back(category.id);
    for (const std::string& problem : seasonProblems(data.seasons, seasonCategories)) problems.push_back("seasons.json: " + problem);
    std::vector<std::string> supplierList;   // tasks/m3-supply
    for (const SupplierDef& supplier : data.suppliers) supplierList.push_back(supplier.id);
    for (const std::string& problem : supplyProblems(data.supply, supplierList)) problems.push_back("supply.json: " + problem);
    return problems;
}

}  // namespace

std::vector<std::string> validateGameData(const GameData& data) { return collectProblems(data); }

double bandHours(int openMinute, int closeMinute, int band) {
    switch (band) {
        case 0: return std::max(0, 12 * 60 - openMinute) / 60.0;
        case 1: return 5.0;   // the afternoon is fixed
        case 2: return std::max(0, closeMinute - 17 * 60) / 60.0;
        default: return 0.0;
    }
}

int minStaffNeeded(const std::array<int, 3>& registers, const std::array<double, 3>& hours, int maxHoursPerDay) {
    std::array<int, 3> n{};
    for (int b = 0; b < 3; ++b) {
        n[b] = hours[b] > 0.0 ? std::max(0, registers[b]) : 0;
        if (n[b] > 0 && hours[b] > maxHoursPerDay) return INT_MAX;
    }
    // Whether one person can work these bands in a day. A person works one band, two or all three.
    const auto fits = [&](bool b0, bool b1, bool b2) {
        return (b0 ? hours[0] : 0.0) + (b1 ? hours[1] : 0.0) + (b2 ? hours[2] : 0.0) <= maxHoursPerDay;
    };
    const int all = fits(true, true, true) ? std::min({n[0], n[1], n[2]}) : 0;
    int best = INT_MAX;
    for (int x012 = 0; x012 <= all; ++x012) {
        const int max01 = fits(true, true, false) ? std::min(n[0], n[1]) - x012 : 0;
        for (int x01 = 0; x01 <= max01; ++x01) {
            const int max02 = fits(true, false, true) ? std::min(n[0] - x012 - x01, n[2] - x012) : 0;
            for (int x02 = 0; x02 <= max02; ++x02) {
                const int max12 = fits(false, true, true) ? std::min(n[1] - x012 - x01, n[2] - x012 - x02) : 0;
                for (int x12 = 0; x12 <= max12; ++x12) {
                    const int r0 = n[0] - x012 - x01 - x02, r1 = n[1] - x012 - x01 - x12, r2 = n[2] - x012 - x02 - x12;
                    if (r0 < 0 || r1 < 0 || r2 < 0) continue;
                    best = std::min(best, x012 + x01 + x02 + x12 + r0 + r1 + r2);
                }
            }
        }
    }
    return best;
}


DataResult loadGameData(const std::string& dir) {
    DataResult result;
    std::vector<std::string>& problems = result.problems;

    // The text of each file with LF line ends. A file that cannot be read is a problem; the others are still read and checked.
    const std::string base = dir.empty() || dir.back() == '/' || dir.back() == '\\' ? dir : dir + "/";
    std::map<std::string, std::string> texts;
    for (const char* name : kFiles) {
        std::string bytes;
        if (!readText(base + name, bytes)) {
            problems.push_back(base + name + ": cannot be read");   // the path as tried, so that a wrong folder is visible
            continue;
        }
        texts.emplace(name, toLf(bytes));
    }
    if (texts.size() == sizeof(kFiles) / sizeof(kFiles[0])) {
        std::uint64_t hash = 1469598103934665603ull;   // the texts follow in name order (the map's order)
        for (const auto& file : texts) hash = fnv1a64(file.second, hash);
        // events.json (the hidden events of the causal mode, tasks/m2) changes the true world too: in the fingerprint when present.
        std::string events;
        if (readText(base + "events.json", events)) hash = fnv1a64(toLf(events), hash);
        result.data.rulesFingerprint = hex16(hash);
    }
    result.data.assetsDir = dir;

    // A file with broken JSON or a member of the wrong type gives one problem (its first error); its tables stay empty.
    const auto load = [&texts, &problems, &result](const char* name, void (*read)(const json&, GameData&)) {
        const auto text = texts.find(name);
        if (text == texts.end()) return;
        try {
            read(json::parse(text->second), result.data);
        } catch (const std::exception& e) {
            problems.push_back(std::string(name) + ": " + e.what());
        }
    };
    load("products.json", readCatalog);
    load("store.json", readStore);
    load("town.json", readTown);
    load("effects.json", readEffects);
    load("calendar.json", readCalendar);
    load("scenarios.json", readScenarios);
    load("competitors.json", readCompetitors);
    load("seasons.json", readSeasons);
    load("supply.json", readSupply);

    for (const std::string& problem : collectProblems(result.data)) problems.push_back(problem);
    return result;
}

}  // namespace sm
