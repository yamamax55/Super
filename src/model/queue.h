#pragma once
// The wait at the registers (docs/detail-world-model.md section 5.3): an M/M/c queue per band (Erlang C).
namespace sm {

// Erlang C: the probability that an arrival has to wait in an M/M/c queue with c servers and offered load a = lambda/mu
// (erlangs). Computed from the Erlang B recursion B(0) = 1, B(k) = a B(k-1) / (k + a B(k-1)), then C = B / (1 - rho (1 - B))
// with rho = a / c. 1 when c <= 0 or a >= c; 0 when a <= 0.
double erlangC(int c, double a);

// One band's queue. overflow: no register, or a >= c (the line grows without end): the wait is maxWaitMin.
struct BandWait {
    double meanMinutes = 0.0;     // the mean wait in the line, at most maxWaitMin
    double waitProb = 0.0;        // Erlang C: the share of arrivals who wait at all
    double decayPerMinute = 0.0;  // c mu - lambda: P(Wq > t) = waitProb exp(-decay t)
    bool overflow = false;
};
// arrivals people pass the registers in minutes of business; registers servers, each serving one in serviceMin minutes.
// No arrivals or no minutes: no wait (all 0, not overflow).
BandWait bandWait(int arrivals, double minutes, int registers, double serviceMin, double maxWaitMin);
// The share of arrivals who wait longer than t minutes: 1 when overflow (t >= 0), 0 without arrivals, else
// waitProb exp(-decay t) (t < 0 is taken as 0).
double waitBeyond(const BandWait& wait, double t);

}  // namespace sm
