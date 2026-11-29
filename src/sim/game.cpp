// The game (docs/detail-build-test.md section 0 UD-24; docs/detail-world-model.md section 2): the only place that advances the
// true world and records what the player observes. ui/ sees it through sim/public.h only.
#include "sim/public.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <climits>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

#include "core/competitors.h"
#include "core/rng.h"
#include "observe/record.h"
#include "world/hidden.h"
#include "vendor/json.hpp"
#include "world/day.h"
#include "world/state.h"
#include "world/true_params.h"

namespace sm {

constexpr int kSaveVersion = 12;   // docs/versions.md (12: the supplier and unit cost of each order, tasks/m3-supply)

class Game {
public:
    GameData data;
    std::uint64_t seed = 0;
    TrueParams truth;
    WorldState world;
    ObsLog obs;
    Beliefs beliefs;
    std::vector<Notice> notices;
    DayResult today;   // the morning's part of the current day (receipts, discards, weather)
    // tasks/m2
    GameMode mode = GameMode::Basic;
    std::vector<HiddenEventDef> hidden;     // made again from data.assetsDir (never saved)
    int inquiredDay = -1;
    std::vector<ExperimentPlan> experiments;
    std::vector<Evidence> adopted;
    // tasks/m1-guide: the first morning's cards done, and whether the player closed them (saved: docs/detail-ui.md U-09)
    std::vector<bool> guideDone;
    bool guideClosed = false;
};

namespace {

using nlohmann::json;

void beginDay(Game& g) {
    g.today = DayResult{};
    startMorning(g.data, g.seed, g.world, g.today);
}

void initialStock(Game& g) {
    // The opening shelf: about three days of each product, bought at cost before day 0 (not charged), as lots received on day 0.
    for (const auto& p : g.data.products) {
        g.world.prices[p.id] = p.basePrice;
        if (!p.startShelved) {   // off the shelf at the start, with no stock (tasks/m1-assort)
            g.world.offShelf.insert(p.id);
            continue;
        }
        Lot lot;
        lot.productId = p.id;
        lot.qty = p.shelfLifeDays == 1 ? 10 : 30;
        lot.receivedDay = 0;
        lot.expiryDay = p.shelfLifeDays == 0 ? INT_MAX : p.shelfLifeDays;
        lot.unitCost = unitCost(p);
        g.world.lots.push_back(lot);
    }
}

void raiseNotices(Game& g, const DayResult& r) {
    int stockouts = 0;
    for (const auto& [id, s] : r.sales) if (s.stockout[0] || s.stockout[1] || s.stockout[2]) ++stockouts;
    const int customers = r.customers[0] + r.customers[1] + r.customers[2];
    char line[256];
    std::snprintf(line, sizeof line, "客数 %d 人、売上 %lld 円、欠品した商品 %d", customers,
                  static_cast<long long>(r.revenue), stockouts);
    g.notices.push_back(Notice{r.day, line, false});
    if (g.world.gameOver) g.notices.push_back(Notice{r.day, "資金が尽きました。経営は終わりです。", true});
    else if (g.world.cash < g.data.store.rentPerMonth / 2) g.notices.push_back(Notice{r.day, "資金が残りわずかです。", true});
    const Date d = dateOfDay(g.data.calendar, g.world.day);
    if (d.day == 1) g.notices.push_back(Notice{r.day, "月が替わりました。帳簿で先月の損益を見られます。", true});
}

// The morning's news of the competitors (tasks/m3-rivals): an opening 14 days ahead and on its day, and on a Monday each open
// store's sale and price move against the week before.
void rivalNotices(Game& g, const std::map<std::string, RivalState>& before) {
    const int day = g.world.day;
    for (const CompetitorDef& k : g.data.competitors) {   // id order
        if (k.openDay > 0 && day == k.openDay - 14) {
            g.notices.push_back(Notice{day, k.name + " が " + dateText(g.data.calendar, k.openDay) + " に開店します。", true});
        }
        if (k.openDay > 0 && day == k.openDay) g.notices.push_back(Notice{day, k.name + " が今日開店しました。", true});
        if (k.closeDay > 0 && day == k.closeDay - 14) {   // tasks/m3-close
            g.notices.push_back(Notice{day, k.name + " が " + dateText(g.data.calendar, k.closeDay) + " に閉店します。", true});
        }
        if (k.closeDay > 0 && day == k.closeDay) g.notices.push_back(Notice{day, k.name + " が閉店しました。", true});
        if (!rivalOpen(k, day) || weekdayOfDay(g.data.calendar, day) != 0) continue;
        const auto now = g.world.rivals.find(k.id);
        const auto was = before.find(k.id);
        if (now == g.world.rivals.end()) continue;
        if (!now->second.saleCategory.empty()) {
            const CategoryDef* c = g.data.category(now->second.saleCategory);
            g.notices.push_back(Notice{day, k.name + " が今週、" + (c ? c->label : now->second.saleCategory) + "の特売をしています。", false});
        }
        if (was != before.end() && now->second.indexPermille != was->second.indexPermille) {
            g.notices.push_back(Notice{day, k.name + (now->second.indexPermille < was->second.indexPermille ? " が値下げしました。" : " が値上げしました。"), false});
        }
    }
}

// The morning's news of the town (tasks/m3-town): a change of the day, with the segment and the households it moves.
void townNotices(Game& g) {
    for (const TownChange& change : g.data.townChanges) {   // id order
        if (change.day != g.world.day) continue;
        std::string segment = change.segment, district = change.district;
        for (const SegmentDef& s : g.data.segments) if (s.id == change.segment) segment = s.label;
        for (const DistrictDef& d : g.data.districts) if (d.id == change.district) district = d.label;
        const long long homes = std::llround(change.households);
        g.notices.push_back(Notice{g.world.day, change.label + "（" + district + "の" + segment + " " + (homes >= 0 ? "+" : "")
                                                    + std::to_string(homes) + " 世帯）。", true});
    }
}

// The morning's news of the suppliers (tasks/m3-supply): an event that starts today, and one that ended yesterday.
void supplyNotices(Game& g) {
    const int day = g.world.day;
    const auto label = [&g](const SupplyEvent& e) {
        const SupplierDef* s = g.data.supplier(e.supplierId);
        return s ? s->label : e.supplierId;
    };
    for (const SupplyEvent* e : supplyEventsStarting(g.data.supply, day)) {
        const Date to = dateOfDay(g.data.calendar, e->to);
        const std::string until = "（" + std::to_string(to.month) + "/" + std::to_string(to.day) + " まで）";
        if (e->kind == "price") {
            char rise[32];
            std::snprintf(rise, sizeof rise, "%d%%", static_cast<int>(std::lround((e->factor - 1.0) * 100.0)));
            g.notices.push_back(Notice{day, label(*e) + "の仕入れ先が " + rise + " 値上げしました" + until + "。", true});
        } else {
            g.notices.push_back(Notice{day, label(*e) + "の仕入れ先が欠品しています" + until + "。ほかの仕入れ先に切り替えられます。", true});
        }
    }
    for (const SupplyEvent* e : supplyEventsEnded(g.data.supply, day)) {
        g.notices.push_back(Notice{day, label(*e) + (e->kind == "price" ? "の仕入れ先の値上げが終わりました。" : "の仕入れ先が元に戻りました。"), false});
    }
}

// The morning's news of the yearly events (tasks/m3-season): an event that starts today, with its last day.
void seasonNotices(Game& g) {
    const Date today = dateOfDay(g.data.calendar, g.world.day);
    for (const SeasonEvent& event : g.data.seasons.events) {   // id order
        if (event.from.month != today.month || event.from.day != today.day) continue;
        g.notices.push_back(Notice{g.world.day, "今日から" + event.label + "の時期です（" + std::to_string(event.to.month) + "/"
                                                    + std::to_string(event.to.day) + " まで）。", false});
    }
}

// The month closed by the day just run (tasks/m1-goals): its goals, and at the scenario's deadline the end. A game whose cash ran
// out the same day ends by the cash.
void closeMonth(Game& g, const DayResult& r) {
    if (dateOfDay(g.data.calendar, g.world.day).day != 1) return;
    const std::vector<MonthResult> results = monthResults(g);
    if (results.empty()) return;
    const MonthResult& last = results.back();
    const auto mark = [](bool reached) { return reached ? "○" : "×"; };
    char line[256];
    std::snprintf(line, sizeof line, "%d月の目標：3つのうち %d つ達成（粗利 %s、客数 %s、廃棄 %s）", last.month, last.check.met(),
                  mark(last.check.grossMargin), mark(last.check.customers), mark(last.check.waste));
    g.notices.push_back(Notice{r.day, line, true});
    if (g.world.gameOver || static_cast<int>(results.size()) < g.data.scenario.months) return;
    g.world.gameOver = true;   // the deadline
    const bool won = g.world.cash >= g.data.scenario.targetCash;
    g.notices.push_back(Notice{r.day, won ? "期限です。資金の目標に届きました。経営は成功です。" : "期限です。資金の目標に届きませんでした。経営は終わりです。", true});
}

std::vector<std::string> revealedEffects(const Game& g) {
    std::vector<std::string> ids;
    for (const auto& h : g.obs.hints) ids.push_back(h.effectId);
    return ids;
}
void refreshBeliefs(Game& g) { g.beliefs = beliefsFrom(g.data, revealedEffects(g), g.adopted); }

// The products of the category on the shelf (tasks/m1-assort).
int shelvedIn(const GameData& data, const WorldState& w, const std::string& categoryId) {
    int count = 0;
    for (const ProductDef& p : data.products) count += p.category == categoryId && onShelf(w, p.id) ? 1 : 0;
    return count;
}

const ExperimentPlan* runningExperiment(const Game& g) {
    for (const auto& e : g.experiments)
        if (g.world.day < e.startDay + e.days) return &e;
    return nullptr;
}
// Before the business: the price tag of the running experiment's product (the treatment or the base price).
void applyExperimentPrice(Game& g) {
    const std::uint64_t bs = deriveSeed(g.seed, "belief");
    for (const auto& e : g.experiments)
        if (g.world.day >= e.startDay && g.world.day < e.startDay + e.days)
            g.world.prices[e.productId] = isTreatmentDay(e, bs, g.world.day) ? e.testPrice : e.basePrice;
}
// After the closing of an experiment's last day: the base price comes back before the next morning, so a price the player sets
// that morning is kept (independent review P1, tasks/m2 checks).
void restoreEndedExperiments(Game& g) {
    for (const auto& e : g.experiments)
        if (g.world.day == e.startDay + e.days) g.world.prices[e.productId] = e.basePrice;
}

// A flyer in the save: [startDay, [[productId, price]...], [districtId...], cost].
json flyerJson(const Flyer& f) {
    json items = json::array();
    for (const FlyerItem& item : f.items) items.push_back({item.productId, item.price});
    return json::array({f.startDay, items, f.districts, f.cost});
}
// The flyer of a save; false when it names an unknown product or district or holds a price or cost below 0.
bool flyerFrom(const GameData& data, const json& j, Flyer& f) {
    f.startDay = j.at(0);
    for (const auto& item : j.at(1)) f.items.push_back(FlyerItem{item.at(0), item.at(1)});
    f.districts = j.at(2).get<std::vector<std::string>>();
    f.cost = j.at(3);
    bool ok = f.cost >= 0;
    for (const FlyerItem& item : f.items) ok = ok && data.product(item.productId) && item.price >= 1;
    for (const std::string& d : f.districts) {
        bool known = false;
        for (const DistrictDef& def : data.districts) known = known || def.id == d;
        ok = ok && known;
    }
    return ok;
}

// The competitors' states in the save (tasks/m3-rivals): {id: [index per mille, sale category]}.
json rivalsJson(const std::map<std::string, RivalState>& rivals) {
    json j = json::object();
    for (const auto& [id, state] : rivals) j[id] = json::array({state.indexPermille, state.saleCategory});
    return j;
}
// The competitors' states of a save; false unless they are exactly the data's competitors, each index within its minIndex and
// its first index, and each sale on a category it sells.
bool rivalsFrom(const GameData& data, const json& j, std::map<std::string, RivalState>& rivals) {
    if (!j.is_object() || j.size() != data.competitors.size()) return false;
    for (const CompetitorDef& k : data.competitors) {
        const json& row = j.at(k.id);
        RivalState state{row.at(0).get<int>(), row.at(1).get<std::string>()};
        if (state.indexPermille < k.minIndex || state.indexPermille > startIndexPermille(k)) return false;
        if (!state.saleCategory.empty() && (!data.category(state.saleCategory) || !sellsCategory(k, state.saleCategory))) return false;
        rivals[k.id] = state;
    }
    return true;
}

json saveBody(const Game& g) {
    json j;
    j["format"] = "super-save";
    j["saveVersion"] = kSaveVersion;
    j["rulesFingerprint"] = g.data.rulesFingerprint;
    j["seed"] = std::to_string(g.seed);
    const auto& w = g.world;
    j["world"] = {{"day", w.day}, {"phase", w.phase}, {"cash", w.cash}, {"reputation", w.reputation}, {"reputationCarry", w.reputationCarry}, {"prices", w.prices},
                  {"nextOrderNo", w.nextOrderNo}, {"stockoutBandsPrev", w.stockoutBandsPrev}, {"gameOver", w.gameOver},
                  {"openMinute", w.openMinute}, {"closeMinute", w.closeMinute}, {"registers", w.registers},
                  {"stockers", w.stockers}, {"shelfGapPrev", w.shelfGapPrev},
                  {"markdown", w.markdown}, {"flyerNow", flyerJson(w.flyerNow)}, {"flyerNext", flyerJson(w.flyerNext)},
                  {"offShelf", w.offShelf}, {"rivals", rivalsJson(w.rivals)}};
    json lots = json::array();
    for (const auto& l : w.lots) lots.push_back({l.productId, l.qty, l.receivedDay, l.expiryDay, l.unitCost});
    j["lots"] = lots;
    json orders = json::array();
    for (const auto& o : w.orders) orders.push_back({o.orderNo, o.productId, o.qty, o.placedDay, o.arriveDay, o.supplierId, o.unitCost});
    j["orders"] = orders;
    json days = json::array();
    for (const auto& s : g.obs.days)
        days.push_back({s.day, s.rain, s.maxTemp, s.weekend, s.payday, s.customers, s.revenue, s.grossMargin, s.waste, s.costs, s.cashEnd,
                        s.waitMinutes, s.waitedTooLong, s.labor, s.utilities, s.rent, s.flyer});
    json products = json::array();
    for (const auto& p : g.obs.products)
        products.push_back({p.day, p.productId, p.sold, p.stockout, p.revenue, p.discarded, p.markdownSold});
    json causes = json::array();
    for (const auto& c : g.obs.causes) causes.push_back({c.day, c.causes});
    j["obs"] = {{"days", days}, {"products", products}, {"causes", causes}};
    json notes = json::array();
    for (const auto& n : g.notices) notes.push_back({n.day, n.text, n.stop});
    j["notices"] = notes;
    // The morning's part of the current day is made again from the state on load (startMorning is not run twice: the
    // weather is a pure draw and the receipts/discards of this morning are kept here).
    json disc = json::array();
    for (const auto& d : g.today.discards) disc.push_back({d.productId, d.qty, d.cost});
    j["today"] = {{"day", g.today.day}, {"discards", disc}, {"waste", g.today.waste}};
    j["mode"] = g.mode == GameMode::Causal ? "causal" : "basic";
    j["inquiredDay"] = g.inquiredDay;
    json hints = json::array();
    for (const auto& h : g.obs.hints) hints.push_back({h.day, h.effectId, h.text});
    j["hints"] = hints;
    json exps = json::array();
    for (const auto& e : g.experiments)
        exps.push_back({e.id, e.productId, e.basePrice, e.testPrice, e.startDay, e.days, e.assignment == Assignment::Lottery ? "lottery" : "alternate", e.covariates});
    j["experiments"] = exps;
    json adopted = json::array();
    for (const auto& a : g.adopted) adopted.push_back({a.id, a.effectId, a.b, a.se});
    j["adopted"] = adopted;
    j["guide"] = g.guideDone;
    j["guideClosed"] = g.guideClosed;
    return j;
}

std::uint64_t hashOf(const json& body) { return fnv1a64(body.dump()); }

std::string hex16(std::uint64_t v) {
    char b[17];
    std::snprintf(b, sizeof b, "%016llx", static_cast<unsigned long long>(v));
    return b;
}

CommandReceipt refuse(CommandError e) { return CommandReceipt{false, e}; }

// Marks the guidance cards done by a command of this kind that went through.
void markGuide(Game& g, const char* kind) {
    const std::vector<GuideStep>& steps = g.data.scenario.guidance;
    for (std::size_t i = 0; i < steps.size() && i < g.guideDone.size(); ++i)
        if (steps[i].doneWhen == kind) g.guideDone[i] = true;
}


// The business hours the commands accept (docs/detail-world-model.md section 5.2).
bool validHours(int openMinute, int closeMinute) {
    return openMinute >= 0 && openMinute <= 12 * 60 && closeMinute >= 17 * 60 && closeMinute <= 24 * 60
        && openMinute % 15 == 0 && closeMinute % 15 == 0;
}

// Whether the staff can work these registers and stocking in the world's business hours: one person has one role in a band, so
// the people of a band are both roles together.
bool staffable(const GameData& data, const WorldState& w, const std::array<int, 3>& registers, const std::array<int, 3>& stockers) {
    const std::array<double, 3> hours{worldBandHours(w, 0), worldBandHours(w, 1), worldBandHours(w, 2)};
    std::array<int, 3> people{};
    for (std::size_t b = 0; b < 3; ++b) {
        if (registers[b] + stockers[b] > data.store.staffCount) return false;   // before the search over the counts
        people[b] = registers[b] + stockers[b];
    }
    return minStaffNeeded(people, hours, data.store.maxHoursPerDay) <= data.store.staffCount;
}

// setRegisters and setStockers: the count of one role in a band.
CommandReceipt setRole(Game& g, bool registersRole, int band, int count) {
    if (g.world.gameOver) return refuse(CommandError::Locked);
    if (g.world.phase != 0) return refuse(CommandError::NotMorning);
    if (band < 0 || band > 2 || count < 0) return refuse(CommandError::BadValue);
    std::array<int, 3> registers = g.world.registers, stockers = g.world.stockers;
    (registersRole ? registers : stockers)[static_cast<std::size_t>(band)] = count;
    if (count > g.data.store.staffCount || !staffable(g.data, g.world, registers, stockers)) return refuse(CommandError::TooLarge);
    g.world.registers = registers;
    g.world.stockers = stockers;
    markGuide(g, "staffing");   // the first morning's guidance (tasks/m1-guide)
    return CommandReceipt{true, CommandError::None};
}

}  // namespace

void GameDeleter::operator()(Game* game) const { delete game; }

GamePtr newGame(const GameData& data, std::uint64_t seed, GameMode mode) {
    GamePtr g(new Game());
    g->data = data;
    g->seed = seed;
    g->truth = makeTrueParams(data, seed);
    g->world.cash = data.store.startCash;
    g->world.reputation = data.store.startReputation;
    g->world.openMinute = data.store.openMinute;
    g->world.closeMinute = data.store.closeMinute;
    for (int band = 0; band < 3; ++band) {
        g->world.registers[band] = data.store.startRegisters[band];
        g->world.stockers[band] = data.store.startStockers[band];
    }
    initialStock(*g);
    for (const CompetitorDef& k : data.competitors) g->world.rivals[k.id] = RivalState{startIndexPermille(k), ""};   // m3-rivals
    g->guideDone.assign(data.scenario.guidance.size(), false);
    g->mode = mode;
    if (mode == GameMode::Causal) {
        std::vector<std::string> problems;
        g->hidden = loadHiddenEvents(data.assetsDir, problems);
        zeroDecoys(g->truth, g->hidden);
    }
    refreshBeliefs(*g);
    beginDay(*g);
    return g;
}

GamePtr newSceneGame(const GameData& data, GameMode mode) { return newGame(data, 1, mode); }

GamePtr newGameFromClock(const GameData& data, GameMode mode) {
    const auto now = std::chrono::system_clock::now().time_since_epoch().count();
    return newGame(data, fnv1a64(std::to_string(now)), mode);
}

const GameData& gameData(const Game& g) { return g.data; }
const ObsLog& observations(const Game& g) { return g.obs; }
const Beliefs& beliefs(const Game& g) { return g.beliefs; }
const std::vector<Notice>& notices(const Game& g) { return g.notices; }
std::uint64_t beliefSeed(const Game& g) { return deriveSeed(g.seed, "belief"); }
std::uint64_t stateHash(const Game& g) { return hashOf(saveBody(g)); }

VisibleStore visibleStore(const Game& g) {
    VisibleStore v;
    v.day = g.world.day;
    v.dateText = dateText(g.data.calendar, g.world.day);
    v.cash = g.world.cash;
    v.reputationStars = std::clamp(1 + g.world.reputation / 200, 1, 5);
    v.prices = g.world.prices;
    for (const auto& p : g.data.products) v.stock[p.id] = stockOf(g.world, p.id);
    for (const auto& o : g.world.orders) v.orders.push_back(OrderView{o.orderNo, o.productId, o.qty, o.arriveDay, o.supplierId, o.unitCost});
    v.gameOver = g.world.gameOver;
    v.openMinute = g.world.openMinute;
    v.closeMinute = g.world.closeMinute;
    for (int band = 0; band < 3; ++band) {
        v.registers[band] = g.world.registers[band];
        v.stockers[band] = g.world.stockers[band];
    }
    v.shelfGaps = g.world.shelfGapPrev;
    v.markdown = g.world.markdown;
    v.flyerNow = g.world.flyerNow.on(g.world.day) ? g.world.flyerNow : Flyer{};
    v.flyerNext = g.world.flyerNext;
    v.offShelf = g.world.offShelf;
    for (const CompetitorDef& k : g.data.competitors) {
        const auto state = g.world.rivals.find(k.id);
        if (state == g.world.rivals.end()) continue;
        v.rivals[k.id] = RivalView{state->second.indexPermille, state->second.saleCategory, rivalOpen(k, g.world.day)};
    }
    v.staffCount = g.data.store.staffCount;
    v.maxHoursPerDay = g.data.store.maxHoursPerDay;
    return v;
}

CommandReceipt setPrice(Game& g, const std::string& productId, Yen price) {
    if (g.world.gameOver) return refuse(CommandError::Locked);
    if (g.world.phase != 0) return refuse(CommandError::NotMorning);
    const ProductDef* p = g.data.product(productId);
    if (!p) return refuse(CommandError::Unknown);
    if (const ExperimentPlan* e = runningExperiment(g); e && e->productId == productId) return refuse(CommandError::Locked);
    const double ratio = static_cast<double>(price) / static_cast<double>(p->basePrice);
    if (price < 1 || ratio < g.data.store.minPriceRatio || ratio > g.data.store.maxPriceRatio) return refuse(CommandError::BadValue);
    g.world.prices[productId] = price;
    markGuide(g, "price");   // the first morning's guidance (tasks/m1-guide)
    return CommandReceipt{true, CommandError::None};
}

CommandReceipt placeOrder(Game& g, const std::string& productId, int qty, const std::string& supplierId) {
    if (g.world.gameOver) return refuse(CommandError::Locked);
    if (g.world.phase != 0) return refuse(CommandError::NotMorning);
    const ProductDef* p = g.data.product(productId);
    if (!p) return refuse(CommandError::Unknown);
    const std::string chosen = supplierId.empty() ? p->supplier : supplierId;   // tasks/m3-supply
    if (chosen != p->supplier && chosen != p->altSupplier) return refuse(CommandError::BadValue);
    const SupplierDef* s = g.data.supplier(chosen);
    if (!s) return refuse(CommandError::Unknown);
    if (supplyStopped(g.data.supply, chosen, g.world.day)) return refuse(CommandError::NoSupply);
    if (qty <= 0) return refuse(CommandError::BadValue);
    if (qty < s->minQty) return refuse(CommandError::TooSmall);
    if (qty % s->minQty != 0) return refuse(CommandError::BadValue);
    const Yen each = orderUnitCost(p->basePrice, p->costRate, s->costFactor, supplyPriceFactor(g.data.supply, chosen, g.world.day));
    const Yen cost = each * qty;
    if (cost > g.world.cash) return refuse(CommandError::NoMoney);
    g.world.cash -= cost;   // paid on the day of the order (docs/detail-world-model.md section 6)
    Order o;
    o.orderNo = g.world.nextOrderNo++;
    o.productId = productId;
    o.qty = qty;
    o.placedDay = g.world.day;
    o.arriveDay = g.world.day + s->leadDays;
    o.supplierId = chosen;
    o.unitCost = each;
    g.world.orders.push_back(o);
    if (s->leadDays == 0) receiveOrders(g.data, g.world);   // made in the store: on the shelf for today's business
    markGuide(g, "order");   // the first morning's guidance (tasks/m1-guide)
    return CommandReceipt{true, CommandError::None};
}

CommandReceipt setBusinessHours(Game& g, int openMinute, int closeMinute) {
    if (g.world.gameOver) return refuse(CommandError::Locked);
    if (g.world.phase != 0) return refuse(CommandError::NotMorning);
    if (!validHours(openMinute, closeMinute)) return refuse(CommandError::BadValue);
    WorldState trial = g.world;
    trial.openMinute = openMinute;
    trial.closeMinute = closeMinute;
    if (!staffable(g.data, trial, g.world.registers, g.world.stockers)) return refuse(CommandError::TooLarge);
    g.world.openMinute = openMinute;
    g.world.closeMinute = closeMinute;
    markGuide(g, "staffing");   // the first morning's guidance (tasks/m1-guide)
    return CommandReceipt{true, CommandError::None};
}

CommandReceipt setRegisters(Game& g, int band, int count) { return setRole(g, true, band, count); }

Yen flyerCost(const GameData& data, const std::vector<std::string>& districts) {
    double households = 0.0;
    for (const std::string& id : districts)
        for (const DistrictDef& d : data.districts)
            if (d.id == id)
                for (const auto& [segment, count] : d.households) households += count;
    return static_cast<Yen>(std::llround(households)) * data.store.flyerCostPerHousehold;
}

GameEnd gameEnd(const Game& g) {
    if (!g.world.gameOver) return GameEnd::None;
    if (g.world.cash < 0) return GameEnd::CashOut;
    return g.world.cash >= g.data.scenario.targetCash ? GameEnd::Won : GameEnd::Lost;
}

MonthGoals monthGoals(const GameData& data) {
    return MonthGoals{data.scenario.goalGrossMargin, data.scenario.goalCustomersPerDay, data.scenario.goalWasteRatePct};
}

std::vector<MonthResult> monthResults(const Game& g) {
    std::vector<MonthResult> results;
    for (const MonthLedger& m : monthLedgers(g.data.calendar, g.obs))
        if (m.complete) results.push_back(MonthResult{m.year, m.month, checkGoals(monthGoals(g.data), m.totals)});
    return results;
}

MonthSoFar monthSoFar(const Game& g) {
    MonthSoFar now;
    const Date today = dateOfDay(g.data.calendar, g.world.day);
    now.year = today.year;
    now.month = today.month;
    for (const MonthLedger& m : monthLedgers(g.data.calendar, g.obs))
        if (m.year == today.year && m.month == today.month) now.totals = m.totals;
    now.check = checkGoals(monthGoals(g.data), now.totals);
    return now;
}

GuideView guide(const Game& g) {
    GuideView view;
    const std::vector<GuideStep>& steps = g.data.scenario.guidance;
    view.visible = g.world.day == 0 && !g.world.gameOver && !g.guideClosed && !steps.empty();
    for (std::size_t i = 0; i < steps.size(); ++i)
        view.cards.push_back(GuideCard{steps[i].title, steps[i].body, steps[i].open, steps[i].doneWhen, i < g.guideDone.size() && g.guideDone[i]});
    return view;
}

CommandReceipt acknowledgeGuide(Game& g, int step) {
    if (!guide(g).visible) return refuse(CommandError::Locked);
    if (step < 0 || step >= static_cast<int>(g.guideDone.size())) return refuse(CommandError::BadValue);
    g.guideDone[static_cast<std::size_t>(step)] = true;
    return CommandReceipt{true, CommandError::None};
}

CommandReceipt closeGuide(Game& g) {
    if (!guide(g).visible) return refuse(CommandError::Locked);
    g.guideClosed = true;
    return CommandReceipt{true, CommandError::None};
}

int nextFlyerStart(const Game& g) { return g.world.day + 7 - weekdayOfDay(g.data.calendar, g.world.day); }

CommandReceipt setFlyer(Game& g, const FlyerPlan& plan) {
    if (g.world.gameOver) return refuse(CommandError::Locked);
    if (g.world.phase != 0) return refuse(CommandError::NotMorning);
    if (plan.items.empty() && plan.districts.empty()) {   // none for next week
        g.world.flyerNext = Flyer{};
        return CommandReceipt{true, CommandError::None};
    }
    if (plan.items.empty() || plan.districts.empty()) return refuse(CommandError::BadValue);
    if (static_cast<int>(plan.items.size()) > g.data.store.flyerMaxItems) return refuse(CommandError::TooLarge);
    for (std::size_t i = 0; i < plan.items.size(); ++i) {
        const FlyerItem& item = plan.items[i];
        const ProductDef* p = g.data.product(item.productId);
        if (!p) return refuse(CommandError::Unknown);
        // The flyer's price would overwrite the price of a running experiment (tasks/m1-sweep B10).
        if (const ExperimentPlan* e = runningExperiment(g); e && e->productId == item.productId) return refuse(CommandError::Locked);
        if (!onShelf(g.world, item.productId)) return refuse(CommandError::Locked);   // it would not sell (m1-assort review)
        const double ratio = static_cast<double>(item.price) / static_cast<double>(p->basePrice);
        if (item.price < 1 || ratio < g.data.store.minPriceRatio || ratio > g.data.store.maxPriceRatio) return refuse(CommandError::BadValue);
        for (std::size_t k = 0; k < i; ++k)
            if (plan.items[k].productId == item.productId) return refuse(CommandError::BadValue);
    }
    for (std::size_t i = 0; i < plan.districts.size(); ++i) {
        bool known = false;
        for (const DistrictDef& d : g.data.districts) known = known || d.id == plan.districts[i];
        if (!known) return refuse(CommandError::Unknown);
        for (std::size_t k = 0; k < i; ++k)
            if (plan.districts[k] == plan.districts[i]) return refuse(CommandError::BadValue);
    }
    const Yen cost = flyerCost(g.data, plan.districts);
    if (cost > g.world.cash) return refuse(CommandError::NoMoney);
    g.world.flyerNext = Flyer{nextFlyerStart(g), plan.items, plan.districts, cost};
    return CommandReceipt{true, CommandError::None};
}

CommandReceipt setMarkdown(Game& g, const std::string& categoryId, int percent) {
    if (g.world.gameOver) return refuse(CommandError::Locked);
    if (g.world.phase != 0) return refuse(CommandError::NotMorning);
    if (!g.data.category(categoryId)) return refuse(CommandError::Unknown);
    if (percent < 0 || percent > kMaxMarkdown) return refuse(CommandError::BadValue);
    if (percent == 0) g.world.markdown.erase(categoryId);
    else g.world.markdown[categoryId] = percent;
    return CommandReceipt{true, CommandError::None};
}
CommandReceipt setStockers(Game& g, int band, int count) { return setRole(g, false, band, count); }

CommandReceipt setShelved(Game& g, const std::string& productId, bool on) {
    if (g.world.gameOver) return refuse(CommandError::Locked);
    if (g.world.phase != 0) return refuse(CommandError::NotMorning);
    const ProductDef* p = g.data.product(productId);
    if (!p) return refuse(CommandError::Unknown);
    if (onShelf(g.world, productId) == on) return CommandReceipt{true, CommandError::None};   // already so: nothing changes
    if (on) {
        const CategoryDef* category = g.data.category(p->category);
        if (!category || shelvedIn(g.data, g.world, p->category) >= category->slots) return refuse(CommandError::NoRoom);
        g.world.offShelf.erase(productId);
    } else {
        // Its sales are the experiment's data: off the shelf they would read as no demand.
        if (const ExperimentPlan* e = runningExperiment(g); e && e->productId == productId) return refuse(CommandError::Locked);
        // A product on this week's or next week's flyer stays: the flyer is paid for it (m1-assort reviews).
        const auto onFlyer = [&productId](const Flyer& flyer) {
            for (const FlyerItem& item : flyer.items)
                if (item.productId == productId) return true;
            return false;
        };
        if ((g.world.flyerNow.on(g.world.day) && onFlyer(g.world.flyerNow)) || onFlyer(g.world.flyerNext)) return refuse(CommandError::Locked);
        g.world.offShelf.insert(productId);
    }
    return CommandReceipt{true, CommandError::None};
}

int advance(Game& g, AdvanceMode mode) {
    int days = 0;
    while (!g.world.gameOver) {
        const size_t noticesBefore = g.notices.size();
        DayResult r = g.today;
        applyExperimentPrice(g);
        const Causes hidden = g.mode == GameMode::Causal ? hiddenCausesOf(g.hidden, g.seed, g.world.day) : Causes{};
        runBusinessAndClose(g.data, g.truth, g.seed, g.world, r, hidden);
        restoreEndedExperiments(g);
        for (const auto& e : g.experiments)
            if (e.startDay + e.days == g.world.day)
                g.notices.push_back(Notice{r.day, "実験 " + e.id + " が終わりました。実験の窓で結果を見られます。", true});
        recordDay(g.data, r, g.world, g.obs);
        raiseNotices(g, r);
        closeMonth(g, r);
        ++days;
        markGuide(g, "advance");
        if (g.world.gameOver) break;
        const std::map<std::string, RivalState> rivalsBefore = g.world.rivals;
        beginDay(g);
        rivalNotices(g, rivalsBefore);
        seasonNotices(g);
        supplyNotices(g);
        townNotices(g);
        if (mode == AdvanceMode::OneDay) break;
        if (mode == AdvanceMode::ToWeekEnd && weekdayOfDay(g.data.calendar, g.world.day) == 0) break;   // the Monday morning
        bool stop = false;
        for (size_t i = noticesBefore; i < g.notices.size(); ++i) stop = stop || g.notices[i].stop;
        if (mode == AdvanceMode::ToNextNotice && (stop || days >= 31)) break;
        if (mode == AdvanceMode::ToWeekEnd && (stop || days >= 7)) break;
    }
    return days;
}

bool saveGame(const Game& g, const std::string& file, std::string& error) {
    json body = saveBody(g);
    body["stateHash"] = hex16(hashOf(body));
    const std::filesystem::path path = std::filesystem::u8path(file);
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::filesystem::path tmp = path;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) { error = "保存のファイルを書けません"; return false; }
        out << body.dump();
        if (!out) { error = "保存のファイルを書き終えられません"; return false; }
    }
    std::filesystem::rename(tmp, path, ec);
    if (ec) { error = "保存のファイルを入れ替えられません: " + ec.message(); return false; }
    return true;
}

GamePtr loadGame(const GameData& data, const std::string& file, std::string& error) {
    std::ifstream in(std::filesystem::u8path(file), std::ios::binary);
    if (!in) { error = "保存のファイルがありません"; return nullptr; }
    std::stringstream ss;
    ss << in.rdbuf();
    json j = json::parse(ss.str(), nullptr, false);
    if (j.is_discarded() || !j.is_object()) { error = "保存のファイルが壊れています"; return nullptr; }
    try {
        if (j.value("format", "") != "super-save" || j.value("saveVersion", 0) != kSaveVersion) {
            error = "版の違う保存です（読めません）";
            return nullptr;
        }
        if (j.value("rulesFingerprint", "") != data.rulesFingerprint) { error = "データが変わったため、この保存は読めません"; return nullptr; }
        const std::string stored = j.value("stateHash", "");
        json body = j;
        body.erase("stateHash");
        if (stored != hex16(hashOf(body))) { error = "保存のファイルが壊れています（照合の値が違います）"; return nullptr; }
        GamePtr g(new Game());
        g->data = data;
        g->seed = std::stoull(j.at("seed").get<std::string>());
        g->truth = makeTrueParams(data, g->seed);
        const json& w = j.at("world");
        g->world.day = w.at("day");
        g->world.phase = w.at("phase");
        g->world.cash = w.at("cash");
        g->world.reputation = w.at("reputation");
        g->world.reputationCarry = w.at("reputationCarry");
        g->world.prices = w.at("prices").get<std::map<std::string, Yen>>();
        g->world.nextOrderNo = w.at("nextOrderNo");
        g->world.stockoutBandsPrev = w.at("stockoutBandsPrev").get<std::map<std::string, int>>();
        g->world.gameOver = w.at("gameOver");
        g->world.openMinute = w.at("openMinute");
        g->world.closeMinute = w.at("closeMinute");
        g->world.registers = w.at("registers").get<std::array<int, 3>>();
        g->world.stockers = w.at("stockers").get<std::array<int, 3>>();
        g->world.shelfGapPrev = w.at("shelfGapPrev").get<std::map<std::string, double>>();
        g->world.markdown = w.at("markdown").get<std::map<std::string, int>>();
        // The products off the shelf (tasks/m1-assort): known ones only, and no category holding more than its slots.
        g->world.offShelf = w.at("offShelf").get<std::set<std::string>>();
        bool shelvesFit = true;
        for (const std::string& id : g->world.offShelf) shelvesFit = shelvesFit && data.product(id);
        for (const CategoryDef& category : data.categories) shelvesFit = shelvesFit && shelvedIn(data, g->world, category.id) <= category.slots;
        if (!shelvesFit) {
            error = "保存の品揃えが正しくありません";
            return nullptr;
        }
        if (!rivalsFrom(data, w.at("rivals"), g->world.rivals)) {   // tasks/m3-rivals
            error = "保存の競合の店が正しくありません";
            return nullptr;
        }
        if (!flyerFrom(data, w.at("flyerNow"), g->world.flyerNow) || !flyerFrom(data, w.at("flyerNext"), g->world.flyerNext)) {
            error = "保存のチラシが正しくありません";
            return nullptr;
        }
        const auto& reg = g->world.registers;
        const auto& stk = g->world.stockers;
        bool counted = true;   // no negative count; staffable checks the sums against staffCount before its search (m1-staff R2)
        for (std::size_t b = 0; b < 3; ++b) counted = counted && reg[b] >= 0 && stk[b] >= 0;
        for (const auto& [category, gap] : g->world.shelfGapPrev) counted = counted && data.category(category) && gap > 0.0 && gap <= 1.0;
        for (const auto& [category, rate] : g->world.markdown) counted = counted && data.category(category) && rate >= 1 && rate <= kMaxMarkdown;
        if (!validHours(g->world.openMinute, g->world.closeMinute) || !counted || !staffable(data, g->world, reg, stk)) {
            error = "保存の人の配置が正しくありません";
            return nullptr;
        }
        for (const auto& l : j.at("lots")) {
            Lot lot{l.at(0), l.at(1), l.at(2), l.at(3), l.at(4)};
            if (lot.qty < 0 || !data.product(lot.productId)) { error = "保存の在庫が正しくありません"; return nullptr; }
            g->world.lots.push_back(lot);
        }
        for (const auto& o : j.at("orders")) {
            Order order{o.at(0), o.at(1), o.at(2), o.at(3), o.at(4), o.at(5), o.at(6)};
            const ProductDef* ordered = data.product(order.productId);
            // tasks/m3-supply: the supplier is the product's main or second one, and the cost is not negative.
            const bool supplierOk = ordered && (order.supplierId == ordered->supplier || order.supplierId == ordered->altSupplier)
                                    && !order.supplierId.empty() && order.unitCost >= 0;
            if (order.qty <= 0 || !ordered || order.arriveDay < g->world.day || !supplierOk) {
                error = "保存の発注が正しくありません";
                return nullptr;
            }
            g->world.orders.push_back(order);
        }
        // Rows are read with .at (m1-books save review P1): a short row of a rewritten save throws and is refused, not read past.
        for (const auto& s : j.at("obs").at("days")) {
            DaySummary d;
            d.day = s.at(0); d.rain = s.at(1); d.maxTemp = s.at(2); d.weekend = s.at(3); d.payday = s.at(4);
            d.customers = s.at(5).get<std::array<int, 3>>();
            d.revenue = s.at(6); d.grossMargin = s.at(7); d.waste = s.at(8); d.costs = s.at(9); d.cashEnd = s.at(10);
            d.waitMinutes = s.at(11).get<std::array<double, 3>>(); d.waitedTooLong = s.at(12);
            d.labor = s.at(13); d.utilities = s.at(14); d.rent = s.at(15); d.flyer = s.at(16);
            if (d.labor + d.utilities + d.rent + d.flyer != d.costs) { error = "保存の帳簿が正しくありません"; return nullptr; }
            g->obs.days.push_back(d);
        }
        for (const auto& p : j.at("obs").at("products"))
            g->obs.products.push_back(ProductDay{p.at(0), p.at(1), p.at(2).get<std::array<int, 3>>(), p.at(3).get<std::array<bool, 3>>(), p.at(4), p.at(5), p.at(6)});
        for (const auto& c : j.at("obs").at("causes")) g->obs.causes.push_back(DayCauses{c.at(0), c.at(1).get<Causes>()});
        for (const auto& n : j.at("notices")) g->notices.push_back(Notice{n.at(0), n.at(1), n.at(2)});
        g->mode = j.at("mode") == "causal" ? GameMode::Causal : GameMode::Basic;
        g->inquiredDay = j.at("inquiredDay");
        for (const auto& h : j.at("hints")) g->obs.hints.push_back(Hint{h.at(0), h.at(1), h.at(2)});
        for (const auto& e : j.at("experiments")) {
            ExperimentPlan plan;
            plan.id = e.at(0); plan.productId = e.at(1); plan.basePrice = e.at(2); plan.testPrice = e.at(3); plan.startDay = e.at(4); plan.days = e.at(5);
            plan.assignment = e.at(6) == "lottery" ? Assignment::Lottery : Assignment::Alternate;
            plan.covariates = e.at(7).get<std::vector<std::string>>();
            if (!data.product(plan.productId) || !validatePlan(plan).empty()) { error = "保存の実験が正しくありません"; return nullptr; }
            g->experiments.push_back(plan);
        }
        g->guideDone = j.at("guide").get<std::vector<bool>>();
        g->guideClosed = j.at("guideClosed");
        if (g->guideDone.size() != data.scenario.guidance.size()) { error = "保存の導きが正しくありません"; return nullptr; }
        for (const auto& a : j.at("adopted")) g->adopted.push_back(Evidence{a.at(0), a.at(1), a.at(2), a.at(3)});
        if (g->mode == GameMode::Causal) {
            std::vector<std::string> problems;
            g->hidden = loadHiddenEvents(data.assetsDir, problems);
            zeroDecoys(g->truth, g->hidden);
        }
        refreshBeliefs(*g);
        const json& t = j.at("today");
        g->today.day = t.at("day");
        if (g->today.day != g->world.day && !(g->world.gameOver && g->today.day == g->world.day - 1)) {
            error = "保存の日付が正しくありません";
            return nullptr;
        }
        g->today.weather = weatherOfDay(data, g->seed, g->today.day);
        for (const auto& d : t.at("discards")) g->today.discards.push_back(Discard{d.at(0), d.at(1), d.at(2)});
        g->today.waste = t.at("waste");
        // The end's mark must agree with the cash and the closed months (tasks/m1-sweep B15): the end's text is read from them.
        if (g->world.gameOver != (g->world.cash < 0 || monthResults(*g).size() >= static_cast<std::size_t>(data.scenario.months))) {
            error = "保存の終わりが正しくありません";
            return nullptr;
        }
        return g;
    } catch (const std::exception&) {
        error = "保存のファイルの中身が正しくありません";
        return nullptr;
    }
}

GameMode gameMode(const Game& g) { return g.mode; }

std::vector<std::string> causalDataProblems(const GameData& data) {
    std::vector<std::string> problems;
    const std::vector<HiddenEventDef> events = loadHiddenEvents(data.assetsDir, problems);
    // Each event moves one hidden effect of the table with the same source, and an effect is all real or all decoy: else a
    // decoy mark would zero a real effect, or a marked decoy keep its coefficient (M2 re-review P2).
    for (const HiddenEventDef& event : events) {
        const std::string place = "event \"" + event.id + "\"";
        const EffectDef* effect = nullptr;
        for (const EffectDef& e : data.effects) if (e.id == event.effectId) effect = &e;
        if (!effect) { problems.push_back(place + ": no effect " + event.effectId); continue; }
        if (effect->observable) problems.push_back(place + ": the effect " + event.effectId + " is observable");
        if (effect->source != event.source) problems.push_back(place + ": the source differs from the effect's " + effect->source);
        for (const HiddenEventDef& other : events)
            if (other.effectId == event.effectId && other.decoy != event.decoy && other.id > event.id)
                problems.push_back(place + ": the effect " + event.effectId + " is both real and a decoy");
    }
    return problems;
}
const std::vector<ExperimentPlan>& experiments(const Game& g) { return g.experiments; }
const std::vector<Evidence>& adoptedEvidence(const Game& g) { return g.adopted; }

CommandReceipt inquire(Game& g) {
    if (g.mode != GameMode::Causal || g.world.gameOver || g.inquiredDay == g.world.day) return refuse(CommandError::Locked);
    if (g.world.phase != 0) return refuse(CommandError::NotMorning);
    g.inquiredDay = g.world.day;
    const int day = g.world.day;
    const std::vector<std::string> active = activeHiddenEffects(g.hidden, g.seed, day);
    std::string effectId;
    // Real and decoy events are drawn the same way (M2 review P1): a hint only while some event is on, with probability 0.6, one
    // of the active events' effects at random. The hints cannot tell a decoy by when or how often they come.
    if (!active.empty() && uniform(g.seed, "hint", "", day) < 0.6) effectId = active[draw(g.seed, "hint", "pick", day) % active.size()];
    if (effectId.empty()) {
        g.notices.push_back(Notice{day, "聞き込み：手がかりはありませんでした。", false});   // day: this morning (shown as day + 1)
        return CommandReceipt{true, CommandError::None};
    }
    std::string label;
    for (const auto& e : g.data.effects) if (e.id == effectId) label = e.label;
    const std::string text = "聞き込み：「" + label + "」という話を聞きました。仮説の図に加えました。";
    g.obs.hints.push_back(Hint{day, effectId, text});
    g.notices.push_back(Notice{day, text, false});
    refreshBeliefs(g);
    return CommandReceipt{true, CommandError::None};
}

CommandReceipt startExperiment(Game& g, ExperimentPlan plan) {
    if (g.mode != GameMode::Causal || g.world.gameOver || runningExperiment(g)) return refuse(CommandError::Locked);
    if (g.world.phase != 0) return refuse(CommandError::NotMorning);
    const ProductDef* p = g.data.product(plan.productId);
    if (!p) return refuse(CommandError::Unknown);
    // The flyer's price would overwrite the experiment's: a product on this week's or next week's flyer gets none (m1-sweep B10).
    const auto onFlyer = [&p](const Flyer& flyer) {
        for (const FlyerItem& item : flyer.items)
            if (item.productId == p->id) return true;
        return false;
    };
    if (onFlyer(g.world.flyerNow) || onFlyer(g.world.flyerNext)) return refuse(CommandError::Locked);
    if (!onShelf(g.world, p->id)) return refuse(CommandError::Locked);   // nothing to sell in it (tasks/m1-assort)
    plan.id = "exp" + std::to_string(g.experiments.size() + 1);
    plan.basePrice = g.world.prices.count(p->id) ? g.world.prices.at(p->id) : p->basePrice;
    plan.startDay = g.world.day;
    const double ratio = static_cast<double>(plan.testPrice) / static_cast<double>(p->basePrice);
    if (plan.testPrice < 1 || ratio < g.data.store.minPriceRatio || ratio > g.data.store.maxPriceRatio) return refuse(CommandError::BadValue);
    if (!validatePlan(plan).empty()) return refuse(CommandError::BadValue);
    g.experiments.push_back(plan);
    return CommandReceipt{true, CommandError::None};
}

bool experimentFinished(const Game& g, const std::string& id) {
    for (const auto& e : g.experiments) if (e.id == id) return g.world.day >= e.startDay + e.days;
    return false;
}

ExperimentResult experimentResult(const Game& g, const std::string& id) {
    for (const auto& e : g.experiments) if (e.id == id) return analyseExperiment(e, g.obs, deriveSeed(g.seed, "belief"));
    return ExperimentResult{};
}

CommandReceipt adoptEstimate(Game& g, const std::string& id) {
    if (g.mode != GameMode::Causal || !experimentFinished(g, id)) return refuse(CommandError::Locked);
    for (const auto& a : g.adopted) if (a.id == id) return refuse(CommandError::Locked);
    const ExperimentResult r = experimentResult(g, id);
    if (!r.ok) return refuse(CommandError::Locked);
    g.adopted.push_back(r.estimate);
    refreshBeliefs(g);
    return CommandReceipt{true, CommandError::None};
}

}  // namespace sm
