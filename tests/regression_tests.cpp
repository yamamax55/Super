#include "vendor/doctest/doctest.h"
#include <cmath>
#include <cstddef>
#include <vector>
#include "belief/regression.h"

namespace {

constexpr double kTol = 1e-9;    // "exactly": the coefficients of a table made without noise
constexpr double kNone = 1e-12;  // "close to 0": what is left of the errors of a table without noise

// Three columns over n rows: the intercept, x1 (in -2..2) and x2 (in -3..3). x2 takes several values for one value of x1, so no
// column is a combination of the others.
std::vector<std::vector<double>> table(int n) {
    std::vector<std::vector<double>> X;
    for (int i = 0; i < n; ++i) {
        X.push_back({1.0, static_cast<double>((3 * i) % 5) - 2.0, static_cast<double>((5 * i) % 7) - 3.0});
    }
    return X;
}

// The response of a row of the table under y = 1 + 2*x1 - 3*x2, without noise.
double response(const std::vector<double>& row) { return 1.0 + 2.0 * row[1] - 3.0 * row[2]; }

// The table with every row replaced by make(row): the rows keep their responses, so y of the first table goes with the new one.
template <typename Make>
std::vector<std::vector<double>> rebuilt(const std::vector<std::vector<double>>& X, Make make) {
    std::vector<std::vector<double>> out;
    for (const std::vector<double>& row : X) out.push_back(make(row));
    return out;
}

}  // namespace

// R (docs/detail-observation-belief.md section 7): a table made from known coefficients without noise gives them back exactly;
// a collinear column is dropped (the last of its set in column order) and the rest gives the same answer; n - k < 5 is not
// analysed; the two-sided chance has its known values. The tables are built by hand.
TEST_CASE("testRegressionKnownAnswer") {
    const std::vector<std::vector<double>> X = table(20);
    std::vector<double> y;
    for (const std::vector<double>& row : X) y.push_back(response(row));

    // (a) No noise: the three coefficients come back exactly, and nothing is left of the residuals.
    const sm::OlsResult exact = sm::ols(X, y);
    REQUIRE(exact.ok);
    CHECK(exact.n == 20);
    CHECK(exact.k == 3);
    REQUIRE(exact.coef.size() == 3u);
    CHECK(exact.coef[0] == doctest::Approx(1.0).epsilon(kTol));
    CHECK(exact.coef[1] == doctest::Approx(2.0).epsilon(kTol));
    CHECK(exact.coef[2] == doctest::Approx(-3.0).epsilon(kTol));
    REQUIRE(exact.se.size() == 3u);
    for (std::size_t j = 0; j < exact.se.size(); ++j) {
        CHECK_FALSE(exact.dropped[j]);
        CHECK(exact.se[j] < kNone);
    }

    // (b) A fourth column at twice x1 is dropped: it is the last of the pair in column order. The other three columns give the
    // answer of (a) again.
    const auto withCopy = rebuilt(X, [](const std::vector<double>& r) {
        return std::vector<double>{r[0], r[1], r[2], 2.0 * r[1]};
    });
    const sm::OlsResult copy = sm::ols(withCopy, y);
    REQUIRE(copy.ok);
    CHECK(copy.n == 20);
    CHECK(copy.k == 3);
    REQUIRE(copy.coef.size() == 4u);
    CHECK(copy.dropped == std::vector<bool>{false, false, false, true});
    for (std::size_t j = 0; j < 3u; ++j) {
        CHECK(copy.coef[j] == doctest::Approx(exact.coef[j]).epsilon(kTol));
        CHECK(copy.se[j] < kNone);
    }
    CHECK(copy.coef[3] == 0.0);
    CHECK(copy.se[3] == 0.0);

    // With the double ahead of x1, x1 is the last of the pair and goes instead: the double then carries the coefficient of
    // 2*x1, half of x1's.
    const auto doubleFirst = rebuilt(X, [](const std::vector<double>& r) {
        return std::vector<double>{r[0], 2.0 * r[1], r[2], r[1]};
    });
    const sm::OlsResult swapped = sm::ols(doubleFirst, y);
    REQUIRE(swapped.ok);
    CHECK(swapped.k == 3);
    CHECK(swapped.dropped == std::vector<bool>{false, false, false, true});
    CHECK(swapped.coef[0] == doctest::Approx(1.0).epsilon(kTol));
    CHECK(swapped.coef[1] == doctest::Approx(1.0).epsilon(kTol));
    CHECK(swapped.coef[2] == doctest::Approx(-3.0).epsilon(kTol));
    CHECK(swapped.coef[3] == 0.0);

    // Two dependent columns go one at a time (2*x1, then x1 + x2), each followed by a new solve: the rest is the same.
    const auto twoCopies = rebuilt(X, [](const std::vector<double>& r) {
        return std::vector<double>{r[0], r[1], r[2], 2.0 * r[1], r[1] + r[2]};
    });
    const sm::OlsResult twice = sm::ols(twoCopies, y);
    REQUIRE(twice.ok);
    CHECK(twice.k == 3);
    CHECK(twice.dropped == std::vector<bool>{false, false, false, true, true});
    for (std::size_t j = 0; j < 3u; ++j) {
        CHECK(twice.coef[j] == doctest::Approx(exact.coef[j]).epsilon(kTol));
    }

    // A column that never moves (a cause at 0 on every row) is dropped the same way.
    const auto flat = rebuilt(X, [](const std::vector<double>& r) {
        return std::vector<double>{r[0], 0.0, r[1], r[2]};
    });
    const sm::OlsResult still = sm::ols(flat, y);
    REQUIRE(still.ok);
    CHECK(still.k == 3);
    CHECK(still.dropped == std::vector<bool>{false, true, false, false});
    CHECK(still.coef[1] == 0.0);
    CHECK(still.coef[2] == doctest::Approx(2.0).epsilon(kTol));
    CHECK(still.coef[3] == doctest::Approx(-3.0).epsilon(kTol));

    // When every column is dropped there is nothing left to solve. A table that is not one width with a response per row is
    // not solved either.
    const std::vector<std::vector<double>> zeros(10, std::vector<double>{0.0});
    const sm::OlsResult nothing = sm::ols(zeros, std::vector<double>(10, 1.0));
    CHECK_FALSE(nothing.ok);
    CHECK(nothing.k == 0);
    CHECK(nothing.dropped == std::vector<bool>{true});
    std::vector<std::vector<double>> ragged = X;
    ragged[5].pop_back();
    CHECK_FALSE(sm::ols(ragged, y).ok);
    CHECK_FALSE(sm::ols(X, std::vector<double>(19, 1.0)).ok);

    // (c) A line through seven points (x = 0..6, y = 4 - 0.5*x + e): n - k = 5 is analysed.
    const double e[7] = {0.5, -0.5, 0.0, 0.0, 0.0, -0.5, 0.5};
    std::vector<std::vector<double>> line;
    std::vector<double> points;
    for (int i = 0; i < 7; ++i) {
        const double x = static_cast<double>(i);
        line.push_back({1.0, x});
        points.push_back(4.0 - 0.5 * x + e[i]);
    }
    const sm::OlsResult seven = sm::ols(line, points);
    REQUIRE(seven.ok);
    CHECK(seven.n == 7);
    CHECK(seven.k == 2);
    REQUIRE(seven.coef.size() == 2u);
    CHECK(seven.coef[0] == doctest::Approx(4.0).epsilon(kTol));
    CHECK(seven.coef[1] == doctest::Approx(-0.5).epsilon(kTol));
    // The errors of a line by hand. e adds up to 0 with x and without, so the four residuals of 0.5 are the fit's own: RSS = 1
    // and sigma^2 = 1/5. The x spread over 28 around their mean 3: the slope's error is sqrt(sigma^2 / 28) and the intercept's
    // sqrt(sigma^2 * (1/7 + 3^2 / 28)).
    CHECK(seven.sigma2 == doctest::Approx(0.2).epsilon(kTol));
    CHECK(seven.se[0] == doctest::Approx(std::sqrt(0.2 * 13.0 / 28.0)).epsilon(kTol));
    CHECK(seven.se[1] == doctest::Approx(std::sqrt(0.2 / 28.0)).epsilon(kTol));

    // One row less: n - k = 4, not analysed.
    line.pop_back();
    points.pop_back();
    const sm::OlsResult six = sm::ols(line, points);
    CHECK_FALSE(six.ok);

    // (d) The two-sided chance: 1 at 0, and 5% at the familiar 1.959964, on either side of 0.
    CHECK(sm::twoSidedP(0.0) == doctest::Approx(1.0));
    CHECK(sm::twoSidedP(1.959964) == doctest::Approx(0.05));
    CHECK(sm::twoSidedP(-1.959964) == doctest::Approx(0.05));
}
