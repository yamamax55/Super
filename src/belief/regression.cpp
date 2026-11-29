// Ordinary least squares for the experiments (docs/detail-observation-belief.md section 6.2). The normal equations of the kept
// columns are solved by a Cholesky factorization; a column whose pivot collapses is dropped and the rest is solved again.
// Only the caller's table comes here: no true coefficient and nothing of the world.
#include "belief/regression.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace sm {

namespace {

constexpr double kPivotRatio = 1e-10;   // a pivot at or below this share of the largest diagonal of X'X: a collinear column
constexpr int kMinResidualDf = 5;        // n - k below this: nothing is analysed

using Matrix = std::vector<double>;     // a square matrix of order m, row by row: the entry of row r and column c is at[r * m + c]

// X'X and X'y of the kept columns, in the order of kept. Every entry is a sum over the rows in row order; the entries on and
// above the diagonal of X'X are summed and mirrored below.
void normalEquations(const std::vector<std::vector<double>>& X, const std::vector<double>& y, const std::vector<int>& kept,
                     Matrix& a, std::vector<double>& b) {
    const int m = static_cast<int>(kept.size());
    const size_t n = X.size();
    a.assign(static_cast<size_t>(m) * static_cast<size_t>(m), 0.0);
    b.assign(static_cast<size_t>(m), 0.0);
    for (int i = 0; i < m; ++i) {
        for (int j = i; j < m; ++j) {
            double sum = 0.0;
            for (size_t r = 0; r < n; ++r) sum += X[r][kept[i]] * X[r][kept[j]];
            a[static_cast<size_t>(i * m + j)] = sum;
            a[static_cast<size_t>(j * m + i)] = sum;
        }
        double sum = 0.0;
        for (size_t r = 0; r < n; ++r) sum += X[r][kept[i]] * y[r];
        b[static_cast<size_t>(i)] = sum;
    }
}

// The Cholesky factorization a = L·L' of a symmetric matrix of order m: the lower triangle of a is overwritten by L. Returns -1
// when a is factored, else the index of the first column whose pivot (its diagonal left after the earlier columns) came out at
// or below tol.
int cholesky(Matrix& a, int m, double tol) {
    for (int j = 0; j < m; ++j) {
        double pivot = a[static_cast<size_t>(j * m + j)];
        for (int p = 0; p < j; ++p) pivot -= a[static_cast<size_t>(j * m + p)] * a[static_cast<size_t>(j * m + p)];
        if (pivot <= tol) return j;
        const double diagonal = std::sqrt(pivot);
        a[static_cast<size_t>(j * m + j)] = diagonal;
        for (int i = j + 1; i < m; ++i) {
            double sum = a[static_cast<size_t>(i * m + j)];
            for (int p = 0; p < j; ++p) sum -= a[static_cast<size_t>(i * m + p)] * a[static_cast<size_t>(j * m + p)];
            a[static_cast<size_t>(i * m + j)] = sum / diagonal;
        }
    }
    return -1;
}

// theta with L·L'·theta = b: forward with L, then back with L'.
std::vector<double> solveFactored(const Matrix& l, int m, const std::vector<double>& b) {
    std::vector<double> theta(static_cast<size_t>(m), 0.0);
    for (int i = 0; i < m; ++i) {
        double sum = b[static_cast<size_t>(i)];
        for (int p = 0; p < i; ++p) sum -= l[static_cast<size_t>(i * m + p)] * theta[static_cast<size_t>(p)];
        theta[static_cast<size_t>(i)] = sum / l[static_cast<size_t>(i * m + i)];
    }
    for (int i = m - 1; i >= 0; --i) {
        double sum = theta[static_cast<size_t>(i)];
        for (int p = i + 1; p < m; ++p) sum -= l[static_cast<size_t>(p * m + i)] * theta[static_cast<size_t>(p)];
        theta[static_cast<size_t>(i)] = sum / l[static_cast<size_t>(i * m + i)];
    }
    return theta;
}

// The diagonal of (L·L')^-1. With t = L^-1 (lower triangular) the inverse is t'·t, so its j-th diagonal entry is the sum of the
// squares of column j of t.
std::vector<double> inverseDiagonal(const Matrix& l, int m) {
    Matrix t(static_cast<size_t>(m) * static_cast<size_t>(m), 0.0);
    for (int j = 0; j < m; ++j) {
        t[static_cast<size_t>(j * m + j)] = 1.0 / l[static_cast<size_t>(j * m + j)];
        for (int i = j + 1; i < m; ++i) {
            double sum = 0.0;
            for (int p = j; p < i; ++p) sum += l[static_cast<size_t>(i * m + p)] * t[static_cast<size_t>(p * m + j)];
            t[static_cast<size_t>(i * m + j)] = -sum / l[static_cast<size_t>(i * m + i)];
        }
    }
    std::vector<double> diagonal(static_cast<size_t>(m), 0.0);
    for (int j = 0; j < m; ++j) {
        double sum = 0.0;
        for (int p = j; p < m; ++p) sum += t[static_cast<size_t>(p * m + j)] * t[static_cast<size_t>(p * m + j)];
        diagonal[static_cast<size_t>(j)] = sum;
    }
    return diagonal;
}

}  // namespace

OlsResult ols(const std::vector<std::vector<double>>& X, const std::vector<double>& y) {
    OlsResult out;
    const size_t n = X.size();
    if (n == 0 || X[0].empty() || y.size() != n) return out;   // no table of one width with one response per row
    for (size_t r = 0; r < n; ++r) {
        if (X[r].size() != X[0].size()) return out;
    }
    const int rows = static_cast<int>(n);
    const size_t columns = X[0].size();
    out.n = rows;
    out.coef.assign(columns, 0.0);
    out.se.assign(columns, 0.0);
    out.dropped.assign(columns, false);
    std::vector<int> kept(columns);
    for (size_t j = 0; j < columns; ++j) kept[j] = static_cast<int>(j);   // the columns as given, in their order

    // Solve; when a pivot collapses, that column is the last of its dependent set in column order: drop it and start again.
    Matrix a;
    std::vector<double> b;
    int m = 0;
    for (;;) {
        m = static_cast<int>(kept.size());
        normalEquations(X, y, kept, a, b);
        double scale = 0.0;   // the largest diagonal of X'X
        for (int j = 0; j < m; ++j) scale = std::max(scale, a[static_cast<size_t>(j * m + j)]);
        const int collapsed = cholesky(a, m, kPivotRatio * scale);
        if (collapsed < 0) break;
        out.dropped[static_cast<size_t>(kept[static_cast<size_t>(collapsed)])] = true;
        kept.erase(kept.begin() + collapsed);
        if (kept.empty()) return out;   // nothing left to solve
    }
    out.k = m;
    if (rows - m < kMinResidualDf) return out;   // too few rows for the errors: not analysed

    const std::vector<double> theta = solveFactored(a, m, b);
    const std::vector<double> inverse = inverseDiagonal(a, m);
    double rss = 0.0;
    for (size_t r = 0; r < n; ++r) {   // the squared residual of each row, added in row order
        double e = y[r];
        for (int i = 0; i < m; ++i) e -= X[r][kept[static_cast<size_t>(i)]] * theta[static_cast<size_t>(i)];
        rss += e * e;
    }
    out.sigma2 = rss / static_cast<double>(rows - m);
    for (int i = 0; i < m; ++i) {
        const size_t column = static_cast<size_t>(kept[static_cast<size_t>(i)]);
        out.coef[column] = theta[static_cast<size_t>(i)];
        out.se[column] = std::sqrt(out.sigma2 * inverse[static_cast<size_t>(i)]);
    }
    out.ok = true;
    return out;
}

double twoSidedP(double z) {
    // 2 x (1 - Phi(|z|)) with Phi(t) = 0.5 x erfc(-t / sqrt 2) is erfc(|z| / sqrt 2). It is written on that side so that a
    // small chance keeps its digits instead of being cut off by the 1 -.
    return std::erfc(std::abs(z) / std::sqrt(2.0));
}

}  // namespace sm
