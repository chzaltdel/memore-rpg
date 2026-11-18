#include "rng.hpp"

#include <stdexcept>

namespace proglang {

Rng::Rng(uint64_t seed, uint64_t seq) : state_(0), inc_((seq << 1ULL) | 1ULL) {
    step();
    state_ = state_ + seed;
    step();
}

uint32_t Rng::step() {
    uint64_t old = state_;
    state_ = old * MULT + inc_;
    uint32_t xorshifted = static_cast<uint32_t>(((old >> 18u) ^ old) >> 27u);
    uint32_t rot = static_cast<uint32_t>(old >> 59u);
    return (xorshifted >> rot) | (xorshifted << ((0u - rot) & 31u));
}

uint32_t Rng::next_u32() {
    return step();
}

int Rng::randint(int a, int b) {
    if (b < a) {
        throw std::invalid_argument("b must be >= a");
    }
    uint64_t span = static_cast<uint64_t>(static_cast<int64_t>(b) - static_cast<int64_t>(a) + 1);
    uint64_t limit = (0x100000000ULL / span) * span;
    while (true) {
        uint64_t r = next_u32();
        if (r < limit) {
            return static_cast<int>(static_cast<int64_t>(a) + static_cast<int64_t>(r % span));
        }
    }
}

}  // namespace proglang
