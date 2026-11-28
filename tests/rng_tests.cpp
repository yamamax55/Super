// Tests of the keyed draws (src/core/rng.h).
#include "vendor/doctest/doctest.h"

#include "core/rng.h"

#include <cstdint>

TEST_CASE("testDrawIndependentOfOrder") {
    const std::uint64_t seed = 20261128ull;

    // D: the same arguments give the same value, whatever is drawn before and after.
    const std::uint32_t first = sm::draw(seed, "visit", "shop0/1/2", 17);
    const int firstPoisson = sm::poissonDraw(4.0, seed, "sale", "shop0/10/1", 17);
    for (int day = 0; day < 50; ++day) {
        for (std::uint64_t i = 0; i < 20; ++i) {
            sm::draw(seed + i, "hidden", "event", day);
            sm::poissonDraw(12.5, seed, "sale", "shop0/1/0", day);
        }
    }
    CHECK(sm::draw(seed, "visit", "shop0/1/2", 17) == first);
    CHECK(sm::poissonDraw(4.0, seed, "sale", "shop0/10/1", 17) == firstPoisson);

    // A key that differs in one character (or extends the other) gives a different value.
    const std::uint32_t base = sm::draw(seed, "sale", "s/1/2", 5);
    CHECK(sm::draw(seed, "sale", "s/1/3", 5) != base);
    CHECK(sm::draw(seed, "sale", "s/1/20", 5) != base);
    CHECK(sm::draw(seed, "sale2", "s/1/2", 5) != base);
    CHECK(sm::draw(seed, "sale", "s/1/2#2", 5) != base);
    CHECK(sm::draw(seed + 1, "sale", "s/1/2", 5) != base);
    CHECK(sm::draw(seed, "sale", "s/1/2", 6) != base);

    // uniform is inside (0, 1).
    int outside = 0;
    for (int day = 0; day < 10000; ++day) {
        const double u = sm::uniform(seed, "visit", "s/1/2", day);
        if (!(u > 0.0 && u < 1.0)) ++outside;
    }
    CHECK(outside == 0);

    // R: the mean of poissonDraw is lambda, with the day varying so that every draw is a new one.
    for (const double lambda : {3.0, 50.0}) {
        double sum = 0.0;
        for (int day = 0; day < 10000; ++day) sum += static_cast<double>(sm::poissonDraw(lambda, seed, "visit", "s/1/2", day));
        const double mean = sum / 10000.0;
        CHECK(mean > lambda * 0.95);
        CHECK(mean < lambda * 1.05);
    }

    // R: lambda <= 0 gives 0.
    CHECK(sm::poissonDraw(0.0, seed, "visit", "s/1/2", 5) == 0);
    CHECK(sm::poissonDraw(-2.0, seed, "visit", "s/1/2", 5) == 0);
}
