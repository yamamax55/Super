// Keyed random draws (rng.h, docs/detail-world-model.md section 3.5).
// Every function is a pure function of its arguments: there is no state, so the order of the draws never matters.
#include "core/rng.h"

#include <cmath>
#include <string>

namespace sm {

namespace {

constexpr std::uint64_t kFnvOffsetBasis = 1469598103934665603ull;  // the default start of fnv1a64
constexpr std::uint64_t kFnvPrime = 1099511628211ull;
constexpr double kTwoPi = 6.283185307179586;

// One step of FNV-1a 64: xor the byte into the low 8 bits, then multiply.
inline std::uint64_t mixByte(std::uint64_t h, unsigned char b) {
    return (h ^ static_cast<std::uint64_t>(b)) * kFnvPrime;
}

// The 4 bytes of v, least significant byte first.
inline std::uint64_t mixU32(std::uint64_t h, std::uint32_t v) {
    h = mixByte(h, static_cast<unsigned char>(v & 0xffu));
    h = mixByte(h, static_cast<unsigned char>((v >> 8) & 0xffu));
    h = mixByte(h, static_cast<unsigned char>((v >> 16) & 0xffu));
    h = mixByte(h, static_cast<unsigned char>((v >> 24) & 0xffu));
    return h;
}

// The 8 bytes of v, least significant byte first.
inline std::uint64_t mixU64(std::uint64_t h, std::uint64_t v) {
    h = mixU32(h, static_cast<std::uint32_t>(v & 0xffffffffull));
    return mixU32(h, static_cast<std::uint32_t>(v >> 32));
}

// splitmix64 (Steele, Lea and Flood, 2014): the final mix, applied to x plus the golden ratio increment.
inline std::uint64_t splitmix64(std::uint64_t x) {
    std::uint64_t z = x + 0x9e3779b97f4a7c15ull;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
    return z ^ (z >> 31);
}

}  // namespace

std::uint64_t fnv1a64(std::string_view bytes, std::uint64_t h) {
    for (char c : bytes) h = mixByte(h, static_cast<unsigned char>(c));
    return h;
}

std::uint32_t draw(std::uint64_t seed, std::string_view purpose, std::string_view key, int day) {
    // seed, purpose, a 0 byte, key, a 0 byte, day. The 0 bytes keep neighbouring fields from running into each other.
    std::uint64_t h = mixU64(kFnvOffsetBasis, seed);
    h = fnv1a64(purpose, h);
    h = mixByte(h, 0);
    h = fnv1a64(key, h);
    h = mixByte(h, 0);
    h = mixU32(h, static_cast<std::uint32_t>(day));
    return static_cast<std::uint32_t>(splitmix64(h) >> 32);
}

double uniform(std::uint64_t seed, std::string_view purpose, std::string_view key, int day) {
    return (static_cast<double>(draw(seed, purpose, key, day)) + 0.5) / 4294967296.0;
}

double normal(std::uint64_t seed, std::string_view purpose, std::string_view key, int day) {
    const double u1 = uniform(seed, purpose, key, day);
    const std::string purpose2 = std::string(purpose) + "2";
    const double u2 = uniform(seed, purpose2, key, day);
    const double z = std::sqrt(-2.0 * std::log(u1)) * std::cos(kTwoPi * u2);
    if (z < -3.0) return -3.0;
    if (z > 3.0) return 3.0;
    return z;
}

int poissonDraw(double lambda, std::uint64_t seed, std::string_view purpose, std::string_view key, int day) {
    if (lambda <= 0.0) return 0;
    if (lambda < 30.0) {
        // Inverse CDF: the first k whose cumulative probability P(X <= k) reaches u.
        const double u = uniform(seed, purpose, key, day);
        double p = std::exp(-lambda);  // P(X = k)
        double cumulative = p;         // P(X <= k)
        int k = 0;
        while (cumulative < u && k < 200) {
            ++k;
            p *= lambda / static_cast<double>(k);
            cumulative += p;
        }
        return k;
    }
    // Normal approximation: lambda + sqrt(lambda) z, rounded and never below 0.
    const double z = normal(seed, purpose, std::string(key) + "#2", day);
    const double value = lambda + std::sqrt(lambda) * z;
    if (value <= 0.0) return 0;
    return static_cast<int>(std::llround(value));
}

std::uint64_t deriveSeed(std::uint64_t worldSeed, std::string_view purpose) {
    const std::uint64_t high = draw(worldSeed, purpose, "", 0);
    const std::uint64_t low = draw(worldSeed, purpose, "lo", 0);
    return (high << 32) | low;
}

}  // namespace sm
