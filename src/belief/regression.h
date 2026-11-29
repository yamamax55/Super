#pragma once
// Ordinary least squares for the experiments (docs/detail-observation-belief.md section 6.2; OSS-First agreed as BD3: the design
// of DoWhy's estimate step, written small). Normal equations solved by Cholesky; at most a few regressors.
#include <string>
#include <vector>

namespace sm {

struct OlsResult {
    bool ok = false;                     // false: n - k < 5, or nothing left to solve
    std::vector<double> coef;            // one per column of X as given (a dropped column has 0)
    std::vector<double> se;              // classical standard errors (dropped: 0)
    std::vector<bool> dropped;           // columns dropped as collinear (their Cholesky pivot <= 1e-10 * the diagonal's scale)
    int n = 0, k = 0;                    // rows, columns kept
    double sigma2 = 0.0;                 // RSS / (n - k)
};
// y ~ X (X has n rows of the same width; the caller includes the intercept column). Drops collinear columns one at a time
// (the last one of the dependent set in column order) and solves again. n - k < 5 gives ok = false.
OlsResult ols(const std::vector<std::vector<double>>& X, const std::vector<double>& y);
// Two-sided p-value of a normal z (the experiment's 「偶然でもこのくらいの差が出る見込み」).
double twoSidedP(double z);

}  // namespace sm
