// The price experiment of the causal mode (docs/detail-observation-belief.md section 6, MVP form). The days' assignment is a
// keyed draw and the analysis reads the observations' log only: no true coefficient and nothing of the world comes here.
#include "belief/experiment.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <iterator>
#include <utility>

#include "belief/regression.h"
#include "core/rng.h"

namespace sm {

namespace {

constexpr double kTreatmentShare = 0.5;   // a uniform draw below this share makes the day a treatment day
constexpr int kMinDays = 7, kMaxDays = 56;
constexpr int kMinResidualDf = 5;         // days >= k + 5 (k = 2 + the covariates) leaves ols its rows for the errors
constexpr std::size_t kMaxCovariates = 4;
constexpr std::size_t kTreatmentColumn = 1;   // of X: the intercept, the treatment mark, then the covariates
constexpr double kImbalance = 0.25;       // a covariate whose groups' means differ by more than this share of its overall sd
constexpr int kFewDays = 10;              // a group with fewer days than this: the interval is wide
constexpr double kInterval = 1.96;        // the normal quantile of the 95% interval
constexpr char kPriceEffect[] = "eff_price_util";

// The covariates' names in the warnings, in the order of kExperimentCovariates.
constexpr const char* const kCovariateNames[] = {"雨の日", "気温", "週末", "給料日"};
static_assert(std::size(kExperimentCovariates) == std::size(kCovariateNames));

// exp(ratio) - 1 in percent: the share by which the treatment changes the sales.
double percent(double logRatio) { return (std::exp(logRatio) - 1.0) * 100.0; }

// Whether the covariate's column of X (the analysis rows in day order; the treatment mark in kTreatmentColumn) is spread
// unevenly over the groups: the difference of the groups' means over the overall sd (every row, divided by their count) is
// above kImbalance. A covariate that never moves, or a group without rows, is not looked at.
bool imbalanced(const std::vector<std::vector<double>>& X, std::size_t column) {
    double sum = 0.0, sumTreated = 0.0, sumControl = 0.0;
    int nTreated = 0, nControl = 0;
    for (const std::vector<double>& row : X) {
        sum += row[column];
        if (row[kTreatmentColumn] != 0.0) {
            sumTreated += row[column];
            ++nTreated;
        } else {
            sumControl += row[column];
            ++nControl;
        }
    }
    if (nTreated == 0 || nControl == 0) return false;
    const double n = static_cast<double>(X.size());
    const double mean = sum / n;
    double squares = 0.0;
    for (const std::vector<double>& row : X) {
        const double deviation = row[column] - mean;
        squares += deviation * deviation;
    }
    const double sd = std::sqrt(squares / n);
    if (sd == 0.0) return false;
    const double difference = sumTreated / static_cast<double>(nTreated) - sumControl / static_cast<double>(nControl);
    return std::abs(difference) / sd > kImbalance;
}

}  // namespace

bool isTreatmentDay(const ExperimentPlan& plan, std::uint64_t beliefSeed, int day) {
    if (plan.assignment == Assignment::Alternate) return (day - plan.startDay) % 2 == 0;
    return uniform(beliefSeed, "exp", plan.id + "/d", day) < kTreatmentShare;
}

std::vector<std::string> validatePlan(const ExperimentPlan& plan) {
    std::vector<std::string> problems;
    if (plan.days < kMinDays || plan.days > kMaxDays) problems.push_back("days must be between 7 and 56");
    const int k = 2 + static_cast<int>(plan.covariates.size());
    if (plan.days < k + kMinResidualDf)
        problems.push_back("days must be at least k + 5, with k = 2 + the number of covariates");
    if (plan.testPrice == plan.basePrice) problems.push_back("testPrice must differ from basePrice");
    if (plan.covariates.size() > kMaxCovariates) problems.push_back("at most 4 covariates");
    for (const std::string& covariate : plan.covariates) {
        if (std::find(std::begin(kExperimentCovariates), std::end(kExperimentCovariates), covariate) == std::end(kExperimentCovariates))
            problems.push_back("unknown covariate: " + covariate);
    }
    return problems;
}

ExperimentResult analyseExperiment(const ExperimentPlan& plan, const ObsLog& log, std::uint64_t beliefSeed) {
    ExperimentResult out;
    // One row per day of the window on record, in day order: the intercept, the treatment mark, the covariates (a cause that
    // is not on record: 0). The response is ln(1 + the product's units sold); a day without a row for the product sold 0.
    std::vector<std::vector<double>> X;
    std::vector<double> y;
    std::vector<int> soldDays;   // the units sold on each day of the window on record
    for (int day = plan.startDay; day < plan.startDay + plan.days; ++day) {
        const DayCauses* causes = log.causesOf(day);
        if (!log.summary(day) || !causes) continue;
        int sold = 0;
        for (const ProductDay& product : log.products)
            if (product.day == day && product.productId == plan.productId)
                for (int units : product.sold) sold += units;
        const bool treated = isTreatmentDay(plan, beliefSeed, day);
        (treated ? out.nTreated : out.nControl) += 1;
        std::vector<double> row;
        row.reserve(2 + plan.covariates.size());
        row.push_back(1.0);
        row.push_back(treated ? 1.0 : 0.0);
        for (const std::string& covariate : plan.covariates) {
            const auto value = causes->causes.find(covariate);
            row.push_back(value != causes->causes.end() ? value->second : 0.0);
        }
        X.push_back(std::move(row));
        y.push_back(std::log(1.0 + static_cast<double>(sold)));
        soldDays.push_back(sold);
    }
    const OlsResult fit = ols(X, y);
    // Too few days on record for the errors, or a treatment mark without both values (dropped as a copy of the intercept).
    out.ok = fit.ok && !fit.dropped[kTreatmentColumn];
    if (!out.ok) return out;

    out.tau = fit.coef[kTreatmentColumn];
    out.se = fit.se[kTreatmentColumn];
    // No spread at all: the same units sold on every day of the window (none, or a shelf sold out at the same count). The
    // integers are compared exactly: the rounding of the solve leaves a tiny se instead of 0 when the count is not 0, and an
    // estimate that sure would pin the belief for the rest of the game (independent review P2, M2 re-review P1).
    const bool sameEveryDay = std::adjacent_find(soldDays.begin(), soldDays.end(), std::not_equal_to<int>()) == soldDays.end();
    if (sameEveryDay || !(out.se > 0.0)) { out.ok = false; return out; }
    out.effectPercent = percent(out.tau);
    out.lowPercent = percent(out.tau - kInterval * out.se);
    out.highPercent = percent(out.tau + kInterval * out.se);
    out.pValue = twoSidedP(out.tau / out.se);

    const auto first = std::begin(kExperimentCovariates), last = std::end(kExperimentCovariates);
    for (std::size_t j = 0; j < plan.covariates.size(); ++j) {
        const auto name = std::find(first, last, plan.covariates[j]);
        if (name != last && imbalanced(X, 2 + j))
            out.warnings.push_back("処置の日に" + std::string(kCovariateNames[static_cast<std::size_t>(name - first)]) + "が偏っています");
    }
    if (out.nTreated < kFewDays || out.nControl < kFewDays) out.warnings.push_back("日数が少なく、幅が広くなっています");
    if (plan.assignment != Assignment::Lottery) out.warnings.push_back("くじで分けると、見えない原因の偏りを防げます");

    // The treatment moves the price ratio by dx: the coefficient of eff_price_util is tau / dx. (validatePlan keeps dx from 0;
    // a plan without two positive prices gives no estimate rather than one that cannot be used.)
    out.estimate.id = plan.id;
    out.estimate.effectId = kPriceEffect;
    if (plan.testPrice > 0 && plan.basePrice > 0) {
        const double dx = std::log(static_cast<double>(plan.testPrice) / static_cast<double>(plan.basePrice));
        if (dx != 0.0) {
            out.estimate.b = out.tau / dx;
            out.estimate.se = out.se / std::abs(dx);
        }
    }
    return out;
}

}  // namespace sm
