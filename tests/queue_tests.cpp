#include "vendor/doctest/doctest.h"
#include <cmath>
#include "model/queue.h"

namespace {

constexpr double kTol = 1e-12;   // absolute tolerance of the hand-computed values
constexpr double kMaxWait = 30.0;

bool closeTo(double actual, double expected) {
    return std::fabs(actual - expected) <= kTol;
}

}  // namespace

TEST_CASE("testErlangCBoundaries") {
    // Erlang C against hand-computed values, and its 0 and 1 ends.
    struct ErlangRow {
        int c;
        double a;
        double expected;
    };
    const ErlangRow erlang[] = {
        {2, 1.0, 1.0 / 3.0},   // B(1) = 1/2, B(2) = 1/5, rho = 1/2: C = (1/5) / (1 - (1/2) (4/5)) = 1/3
        {1, 0.5, 0.5},         // M/M/1: C = rho
        {0, 1.0, 1.0},         // no server
        {3, 3.0, 1.0},         // a = c: the line grows without end
        {2, 0.0, 0.0},         // no load
    };
    for (const ErlangRow& row : erlang) CHECK(closeTo(sm::erlangC(row.c, row.a), row.expected));
    // A large c stays inside (0, 1): the recursion does not overflow.
    CHECK(sm::erlangC(20, 15.0) > 0.0);
    CHECK(sm::erlangC(20, 15.0) < 1.0);

    // 60 people in 60 minutes at two 1-minute registers: lambda = 1, mu = 1, a = 1.
    const sm::BandWait wait = sm::bandWait(60, 60.0, 2, 1.0, kMaxWait);
    CHECK_FALSE(wait.overflow);
    CHECK(closeTo(wait.waitProb, 1.0 / 3.0));
    CHECK(closeTo(wait.decayPerMinute, 1.0));
    CHECK(closeTo(wait.meanMinutes, 1.0 / 3.0));
    CHECK(closeTo(sm::waitBeyond(wait, 1.0), std::exp(-1.0) / 3.0));
    CHECK(closeTo(sm::waitBeyond(wait, -5.0), 1.0 / 3.0));   // a negative t is taken as 0

    // The ends. Overflow: the wait is the cap and everyone waits, whatever t. No arrivals or no minutes: all 0.
    struct WaitRow {
        int arrivals;
        double minutes;
        int registers;
        double serviceMin;
        bool overflow;
    };
    const WaitRow waits[] = {
        {120, 60.0, 2, 1.0, true},   // a = 2 = c
        {10, 60.0, 0, 1.2, true},    // no register
        {0, 60.0, 0, 1.2, false},    // no arrivals
        {50, 0.0, 2, 1.2, false},    // no minutes
    };
    for (const WaitRow& row : waits) {
        const sm::BandWait w = sm::bandWait(row.arrivals, row.minutes, row.registers, row.serviceMin, kMaxWait);
        const double share = row.overflow ? 1.0 : 0.0;   // the share of arrivals who wait
        CHECK(w.overflow == row.overflow);
        CHECK(closeTo(w.meanMinutes, row.overflow ? kMaxWait : 0.0));
        CHECK(closeTo(w.waitProb, share));
        CHECK(closeTo(sm::waitBeyond(w, 0.0), share));
        CHECK(closeTo(sm::waitBeyond(w, 100.0), share));
    }

    // The mean is cut at the cap: a = 0.99 at one register gives a mean wait of 99 minutes.
    const sm::BandWait capped = sm::bandWait(99, 100.0, 1, 1.0, kMaxWait);
    CHECK_FALSE(capped.overflow);
    CHECK(closeTo(capped.meanMinutes, kMaxWait));
}
