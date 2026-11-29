#pragma once
// The price experiment of tasks/m2 (docs/detail-observation-belief.md section 6, MVP form): one product, days 7..56, the
// treatment day by lottery or alternation, analysed from the observations only.
#include <cstdint>
#include <string>
#include <vector>
#include "belief/beliefs.h"
#include "observe/obs_log.h"

namespace sm {

enum class Assignment { Lottery, Alternate };
struct ExperimentPlan {
    std::string id;                        // "exp1", "exp2", ...
    std::string productId;
    long long basePrice = 0, testPrice = 0; // yen: the price tag at the start, and the price tried
    int startDay = 0, days = 7;
    Assignment assignment = Assignment::Lottery;
    std::vector<std::string> covariates;   // from kExperimentCovariates, at most 4
};
inline const char* const kExperimentCovariates[] = {"weather.rain", "weather.temp", "cal.weekend", "cal.payday"};

// Whether day d (startDay <= d < startDay + days) is a treatment day: Lottery uniform(beliefSeed, "exp", id + "/d", d) < 0.5,
// Alternate (d - startDay) % 2 == 0.
bool isTreatmentDay(const ExperimentPlan& plan, std::uint64_t beliefSeed, int day);
// The plan's problems against the store's limits (empty: valid): days outside 7..56, days < k + 5, testPrice equal to basePrice,
// an unknown covariate, more than 4 covariates. Price ratio limits are checked by the command (sim/).
std::vector<std::string> validatePlan(const ExperimentPlan& plan);

struct ExperimentResult {
    bool ok = false;               // false: not enough days observed yet, or the regression failed
    int nTreated = 0, nControl = 0;
    double tau = 0, se = 0;        // on ln(1 + units)
    double effectPercent = 0;      // (exp(tau) - 1) * 100
    double lowPercent = 0, highPercent = 0;   // 95% interval
    double pValue = 1;             // two-sided
    std::vector<std::string> warnings;        // UTF-8 sentences (docs/detail-observation-belief.md section 6.3)
    Evidence estimate;             // eff_price_util: b = tau / ln(testPrice / basePrice), se likewise (id = plan.id)
};
// Analyses the observed days in the plan's window (the days present in log). Regressors: intercept, the treatment mark, the
// covariates from DayCauses. Warnings: a covariate whose group means differ by more than 0.25 of its overall sd, fewer than 10
// days in a group, not a lottery.
ExperimentResult analyseExperiment(const ExperimentPlan& plan, const ObsLog& log, std::uint64_t beliefSeed);

}  // namespace sm
