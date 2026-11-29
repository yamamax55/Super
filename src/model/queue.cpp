#include "model/queue.h"
#include <algorithm>
#include <cmath>

namespace sm {

double erlangC(int c, double a) {
    if (c <= 0 || a >= c) return 1.0;
    if (a <= 0) return 0.0;
    double b = 1.0;   // Erlang B: with no server, every arrival is lost
    for (int k = 1; k <= c; ++k) b = a * b / (k + a * b);
    const double rho = a / c;
    return b / (1.0 - rho * (1.0 - b));
}

BandWait bandWait(int arrivals, double minutes, int registers, double serviceMin, double maxWaitMin) {
    if (arrivals <= 0 || minutes <= 0) return BandWait{};
    BandWait line;   // overflow: the wait is the cap and everyone waits
    line.overflow = true;
    line.meanMinutes = maxWaitMin;
    line.waitProb = 1.0;
    if (registers <= 0) return line;
    const double lambda = arrivals / minutes;
    const double mu = 1.0 / serviceMin;
    const double a = lambda / mu;
    if (a >= registers) return line;
    BandWait wait;
    wait.waitProb = erlangC(registers, a);
    wait.decayPerMinute = registers * mu - lambda;
    wait.meanMinutes = std::min(wait.waitProb / wait.decayPerMinute, maxWaitMin);
    return wait;
}

double waitBeyond(const BandWait& wait, double t) {
    if (wait.overflow) return 1.0;
    if (wait.waitProb <= 0) return 0.0;
    return wait.waitProb * std::exp(-wait.decayPerMinute * std::max(t, 0.0));
}

}  // namespace sm
