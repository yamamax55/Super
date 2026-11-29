#include "vendor/doctest/doctest.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include "belief/experiment.h"
#include "sim/autoplay.h"
#include "sim/public.h"
#include "test_paths.h"
#include "world/true_params.h"

using namespace sm;

namespace {

const GameData& experimentData() {
    static DataResult loaded = loadGameData(test::assetsDir());
    REQUIRE_MESSAGE(loaded.ok(), (loaded.problems.empty() ? std::string() : loaded.problems.front()));
    return loaded.data;
}

bool lists(const std::vector<std::string>& sentences, const char* sentence) {
    return std::find(sentences.begin(), sentences.end(), sentence) != sentences.end();
}

// A price experiment of the product "p" from 100 to 150 yen for the given days, by lottery, without covariates.
ExperimentPlan pricePlan(int days) {
    ExperimentPlan plan;
    plan.id = "exp1";
    plan.productId = "p";
    plan.basePrice = 100;
    plan.testPrice = 150;
    plan.days = days;
    return plan;
}

// A log with one day on record per entry of rain (days 0, 1, 2, ...): the product "p" sells 5 + (day % 3) + 2 x rain units,
// rain (weather.rain = 1) on the marked days. No other cause is on record.
ObsLog rainLog(const std::vector<int>& rain) {
    ObsLog log;
    for (std::size_t d = 0; d < rain.size(); ++d) {
        const int day = static_cast<int>(d);
        DaySummary summary;
        summary.day = day;
        log.days.push_back(summary);
        DayCauses causes;
        causes.day = day;
        causes.causes["weather.rain"] = rain[d];
        log.causes.push_back(causes);
        ProductDay product;
        product.day = day;
        product.productId = "p";
        product.sold[0] = 5 + day % 3 + 2 * rain[d];
        log.products.push_back(product);
    }
    return log;
}

// Keeps one product from running out while its price alternates. The automatic morning orders three days of the recent
// average, which mixes the days at both prices: the shelf would be empty on some days at the lower one, and sales stopped by
// an empty shelf make the effect look smaller. Tops the shelf and the orders on their way up to 120 units: three days at the
// base price, and above its largest day.
void keepStocked(Game& g, const ProductDef& product) {
    const VisibleStore store = visibleStore(g);
    int onOrder = 0;
    for (const OrderView& order : store.orders)
        if (order.productId == product.id) onOrder += order.qty;
    const int need = 120 - store.stock.at(product.id) - onOrder;
    if (need <= 0) return;
    const int lot = gameData(g).supplier(product.supplier)->minQty;
    REQUIRE(placeOrder(g, product.id, (need + lot - 1) / lot * lot).accepted);
}

const char* const kRainSkewed = "処置の日に雨の日が偏っています";
const char* const kFewDays = "日数が少なく、幅が広くなっています";
const char* const kLotteryAdvice = "くじで分けると、見えない原因の偏りを防げます";

}  // namespace

// R (tasks/m2): a plan's limits at their bounds; the assignment; the imbalance warning at exactly a quarter of the overall sd
// and above it, on a log built by hand; and the real game, where a 28-day lottery experiment at 1.5 x the price finds lower
// sales with a 95% interval that holds the true effect, and the warnings follow the assignment and the groups' days.
TEST_CASE("testExperimentFindsPriceEffect") {
    // (a) validatePlan: 7 and 56 days pass; 6 is refused twice (outside 7..56, and below k + 5) and 57 once; days = k + 5
    // passes with 4 covariates (k = 6) and one day less is refused; the same price, an unknown covariate and a fifth
    // covariate are each a problem; days 6, the same price and an unknown covariate at once: four.
    ExperimentPlan plan = pricePlan(7);
    CHECK(validatePlan(plan).empty());
    plan.days = 56;
    CHECK(validatePlan(plan).empty());
    plan.days = 6;
    REQUIRE(validatePlan(plan).size() == 2u);
    plan.days = 57;
    REQUIRE(validatePlan(plan).size() == 1u);
    plan.days = 10;
    plan.covariates = {"weather.rain", "weather.temp", "cal.weekend", "cal.payday"};
    REQUIRE(validatePlan(plan).size() == 1u);
    plan.days = 11;
    CHECK(validatePlan(plan).empty());
    plan.covariates.push_back("cal.weekend");
    plan.days = 12;                        // enough for five (k + 5 = 12): only their number is a problem
    REQUIRE(validatePlan(plan).size() == 1u);
    plan.covariates = {"cal.payday", "weather.snow"};
    REQUIRE(validatePlan(plan).size() == 1u);
    plan.covariates.clear();
    plan.testPrice = plan.basePrice;
    REQUIRE(validatePlan(plan).size() == 1u);
    plan.days = 6;
    plan.covariates = {"weather.snow"};
    REQUIRE(validatePlan(plan).size() == 4u);

    // (b) The assignment: alternate by the day's offset from the start; the lottery a keyed draw with both groups over 28 days.
    ExperimentPlan alternate = pricePlan(28);
    alternate.startDay = 3;
    alternate.assignment = Assignment::Alternate;
    CHECK(isTreatmentDay(alternate, 0, 3));
    CHECK_FALSE(isTreatmentDay(alternate, 0, 4));
    CHECK(isTreatmentDay(alternate, 0, 29));
    CHECK_FALSE(isTreatmentDay(alternate, 0, 30));
    plan = pricePlan(28);
    int treated = 0;
    for (int day = 0; day < 28; ++day)
        if (isTreatmentDay(plan, 5, day)) ++treated;
    CHECK(treated > 0);
    CHECK(treated < 28);

    // (c) The imbalance warning's bound: 32 days in alternate groups of 16, rain on 16 days of which 9 are treatment days.
    // The groups' means differ by 2/16, exactly a quarter of the overall sd 1/2: nothing is said about the rain. One more
    // rainy treatment day puts the difference at 3/16, above the bound. payday is never on record: its column is dropped by
    // the regression, the analysis stands and the cause is not looked at.
    std::vector<int> rain(32, 0);
    for (int day = 0; day <= 16; day += 2) rain[static_cast<std::size_t>(day)] = 1;
    for (int day = 1; day <= 13; day += 2) rain[static_cast<std::size_t>(day)] = 1;
    ExperimentPlan skewed = pricePlan(32);
    skewed.assignment = Assignment::Alternate;
    skewed.covariates = {"weather.rain", "cal.payday"};
    const ExperimentResult even = analyseExperiment(skewed, rainLog(rain), 0);
    REQUIRE(even.ok);
    CHECK(even.nTreated == 16);
    CHECK(even.nControl == 16);
    CHECK(even.warnings.size() == 1u);   // only the advice to draw: the plan is not a lottery
    CHECK_FALSE(lists(even.warnings, kRainSkewed));
    CHECK(lists(even.warnings, kLotteryAdvice));
    rain[18] = 1;
    const ExperimentResult uneven = analyseExperiment(skewed, rainLog(rain), 0);
    REQUIRE(uneven.ok);
    CHECK(uneven.warnings.size() == 2u);
    CHECK(lists(uneven.warnings, kRainSkewed));
    // Not one day on record: nothing is analysed.
    CHECK_FALSE(analyseExperiment(skewed, ObsLog{}, 0).ok);
    // G (M2 reviews: 2 x 4 = 8 and 2 x 6 = 12): the same units sold on every day, none or 3, has no spread and gives no
    // estimate to adopt; one day different gives one again.
    for (const int units : {0, 3}) {
        ObsLog flat = rainLog(rain);
        for (ProductDay& product : flat.products) product.sold[0] = units;
        CHECK_FALSE(analyseExperiment(skewed, flat, 0).ok);
        flat.products[5].sold[0] = units + 1;
        CHECK(analyseExperiment(skewed, flat, 0).ok);
    }

    // (d) The real game. The experiment starts on day 0 at 1.5 x the price for 28 days, rain and the weekend as covariates:
    // by lottery in one game and by turns in another, both started with the game's command. A basic game (no hidden event
    // moves the sales) runs the same lottery with the price tag set by hand each morning and is analysed directly.
    const GameData& data = experimentData();
    const ProductDef* eggs = data.product("u_049");
    REQUIRE(eggs != nullptr);
    ExperimentPlan lottery = pricePlan(28);
    lottery.productId = eggs->id;
    lottery.basePrice = eggs->basePrice;
    lottery.testPrice = static_cast<long long>(eggs->basePrice * 1.5);
    lottery.covariates = {"weather.rain", "cal.weekend"};
    ExperimentPlan turns = lottery;
    turns.assignment = Assignment::Alternate;
    auto lotteryGame = newGame(data, 3, GameMode::Causal);
    auto turnGame = newGame(data, 3, GameMode::Causal);
    auto plainGame = newGame(data, 3, GameMode::Basic);
    const std::uint64_t plainSeed = beliefSeed(*plainGame);
    REQUIRE(startExperiment(*lotteryGame, lottery).accepted);
    REQUIRE(startExperiment(*turnGame, turns).accepted);
    ExperimentPlan week = lottery;   // the shortest plan: a week passes without covariates only (k + 5 = 9 with two)
    week.days = 7;
    for (int i = 0; i < 37; ++i) {
        const bool treated = i < lottery.days && isTreatmentDay(lottery, plainSeed, i);
        REQUIRE(setPrice(*plainGame, eggs->id, treated ? lottery.testPrice : lottery.basePrice).accepted);
        if (i == 5) CHECK_FALSE(experimentResult(*lotteryGame, "exp1").ok);   // five days on record: too few for the errors
        if (i == 29) {   // the first experiment of this game ended on day 28: its price tag is back and none is running
            REQUIRE(startExperiment(*turnGame, week).error == CommandError::BadValue);
            week.covariates.clear();
            REQUIRE(startExperiment(*turnGame, week).accepted);
        }
        for (Game* g : {lotteryGame.get(), turnGame.get(), plainGame.get()}) {
            autoMorning(*g, false, 3);
            keepStocked(*g, *eggs);
            advance(*g, AdvanceMode::OneDay);
        }
    }
    REQUIRE(experimentFinished(*lotteryGame, "exp1"));
    REQUIRE(experimentFinished(*turnGame, "exp2"));

    // The lottery through the game: 28 days in the two groups, sales lower at the higher price (the whole interval is below
    // 0), no advice to draw, and the estimate of eff_price_util with the experiment's id, negative, with an error.
    const ExperimentResult result = experimentResult(*lotteryGame, "exp1");
    REQUIRE(result.ok);
    CHECK(result.nTreated + result.nControl == 28);
    CHECK(result.tau < 0.0);
    CHECK(result.effectPercent < 0.0);
    CHECK(result.lowPercent < result.effectPercent);
    CHECK(result.effectPercent < result.highPercent);
    CHECK(result.highPercent < 0.0);
    CHECK(result.pValue < 0.05);
    CHECK_FALSE(lists(result.warnings, kLotteryAdvice));
    CHECK(result.estimate.id == "exp1");
    CHECK(result.estimate.effectId == "eff_price_util");
    CHECK(result.estimate.b < 0.0);
    CHECK(result.estimate.se > 0.0);

    // The same lottery where nothing hidden moves the sales: the interval holds this game's true effect of 1.5 x the price,
    // the hidden coefficient times ln(1.5) on ln(1 + units). (For seed 3 that coefficient is far from the prior's mean, so
    // the prior's mean is not what the interval has to hold.)
    const ExperimentResult plain = analyseExperiment(lottery, observations(*plainGame), plainSeed);
    REQUIRE(plain.ok);
    CHECK(plain.nTreated + plain.nControl == 28);
    CHECK(plain.tau < 0.0);
    const double truePercent = (std::exp(makeTrueParams(data, 3).coefs.at("eff_price_util") * std::log(1.5)) - 1.0) * 100.0;
    CHECK(plain.lowPercent < truePercent);
    CHECK(truePercent < plain.highPercent);

    // By turns: the advice to draw is given, and 14 days in each group is not few. The week by lottery: one group has fewer
    // than 10 days, and no advice.
    const ExperimentResult byTurns = experimentResult(*turnGame, "exp1");
    REQUIRE(byTurns.ok);
    CHECK(byTurns.nTreated == 14);
    CHECK(byTurns.nControl == 14);
    CHECK(lists(byTurns.warnings, kLotteryAdvice));
    CHECK_FALSE(lists(byTurns.warnings, kFewDays));
    const ExperimentResult shortWeek = experimentResult(*turnGame, "exp2");
    REQUIRE(shortWeek.ok);
    CHECK(shortWeek.nTreated + shortWeek.nControl == 7);
    CHECK(lists(shortWeek.warnings, kFewDays));
    CHECK_FALSE(lists(shortWeek.warnings, kLotteryAdvice));
}
