#pragma once

#include <cstdint>
#include <random>
#include <utility>
#include <vector>

// Randomness the engine owns. std::mt19937's raw output is fixed by the C++ standard, but
// std::shuffle and std::uniform_int_distribution are not: each standard library implements them
// its own way. These use only raw output, so a seed gives the same game on every compiler.
namespace engine_rng {

// A uniform integer in [0, bound), by rejection sampling (no modulo bias). bound must be > 0.
inline std::uint32_t below(std::mt19937& rng, std::uint32_t bound) {
    const std::uint32_t limit = static_cast<std::uint32_t>(0x100000000ULL - (0x100000000ULL % bound));
    for (;;) {
        const std::uint32_t value = static_cast<std::uint32_t>(rng());
        if (limit == 0 || value < limit) return value % bound;
    }
}

// Fisher-Yates, from the back.
template <typename T>
void shuffle(std::vector<T>& items, std::mt19937& rng) {
    for (std::size_t i = items.size(); i > 1; --i) {
        const std::size_t j = below(rng, static_cast<std::uint32_t>(i));
        if (j != i - 1) std::swap(items[i - 1], items[j]);
    }
}

}  // namespace engine_rng
