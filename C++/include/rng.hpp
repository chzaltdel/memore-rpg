#pragma once

#include <cstdint>
#include <utility>
#include <vector>

namespace proglang {

/**
 * Deterministic PCG32 random number generator.
 * Implemented identically to Python's rng.py so that the same seed
 * produces the same sequence in every port.
 */
class Rng {
public:
    static constexpr uint64_t MULT = 6364136223846793005ULL;

    explicit Rng(uint64_t seed, uint64_t seq = 0);

    uint32_t next_u32();
    int randint(int a, int b);

    template <typename T>
    void shuffle(std::vector<T>& seq) {
        for (int i = static_cast<int>(seq.size()) - 1; i > 0; --i) {
            int j = randint(0, i);
            std::swap(seq[static_cast<std::size_t>(i)], seq[static_cast<std::size_t>(j)]);
        }
    }

private:
    uint64_t state_ = 0;
    uint64_t inc_ = 0;

    uint32_t step();
};

}  // namespace proglang
