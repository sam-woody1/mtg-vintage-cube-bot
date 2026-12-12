// The engine's randomness gives the same results on every compiler: these values are pinned.
// std::mt19937's raw output is fixed by the standard, and engine_rng uses nothing else.
#include "rng.h"
#include "test_support.h"

void run_rng_tests() {
    std::cout << "Engine-owned randomness\n";
    std::mt19937 rng(42);
    std::vector<int> items{0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    engine_rng::shuffle(items, rng);
    CHECK((items == std::vector<int>{1, 3, 9, 7, 6, 0, 8, 4, 5, 2}));
    std::mt19937 dice(7);
    std::vector<std::uint32_t> rolls;
    for (int i = 0; i < 5; ++i) rolls.push_back(engine_rng::below(dice, 6));
    CHECK((rolls == std::vector<std::uint32_t>{3, 4, 1, 2, 1}));
    // Every value in range turns up, and none outside it.
    std::mt19937 spread(1);
    std::vector<int> seen(5, 0);
    bool in_range = true;
    for (int i = 0; i < 1000; ++i) {
        const auto value = engine_rng::below(spread, 5);
        in_range = in_range && value < 5;
        if (value < 5) ++seen[value];
    }
    CHECK(in_range);
    CHECK(std::all_of(seen.begin(), seen.end(), [](int count) { return count > 150; }));
    std::vector<int> one{7};
    engine_rng::shuffle(one, rng);
    CHECK(one == std::vector<int>{7});
}
