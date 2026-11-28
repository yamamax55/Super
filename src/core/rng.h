#pragma once
// Keyed random draws (docs/detail-world-model.md section 3.5). Every draw is a pure function of (seed, purpose, key, day), so the
// order of the draws never matters and a save and resume gives the same values. No other random source is used by the rules.
#include <cstdint>
#include <string_view>

namespace sm {

// FNV-1a 64 of the bytes.
std::uint64_t fnv1a64(std::string_view bytes, std::uint64_t h = 1469598103934665603ull);
// The upper 32 bits of splitmix64(FNV-1a 64 of seed, purpose, key, day mixed in this order).
std::uint32_t draw(std::uint64_t seed, std::string_view purpose, std::string_view key, int day);
// A uniform value in (0, 1): (draw + 0.5) / 2^32.
double uniform(std::uint64_t seed, std::string_view purpose, std::string_view key, int day);
// A standard normal value from two uniforms (Box-Muller): purpose and purpose+"2" with the same key and day, clamped to [-3, 3].
double normal(std::uint64_t seed, std::string_view purpose, std::string_view key, int day);
// A Poisson-like integer with mean lambda >= 0: inverse CDF with one uniform below 30, otherwise round(lambda + sqrt(lambda) z)
// with the key extended by "#2" for the normal. lambda <= 0 gives 0.
int poissonDraw(double lambda, std::uint64_t seed, std::string_view purpose, std::string_view key, int day);
// A seed for belief/ and ui/ derived from the world's seed (two draws, purpose "belief"). The world's seed never leaves world/ and sim/.
std::uint64_t deriveSeed(std::uint64_t worldSeed, std::string_view purpose);

}  // namespace sm
