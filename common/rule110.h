#pragma once
#include "elementary_automaton.h"
#include <random>

namespace rule110 {
constexpr int width = 511, height = 256;

inline std::vector<uint8_t> next(const std::vector<uint8_t>& row) {
    return elementaryAutomaton::next(row, 110);
}

inline std::vector<uint8_t> pattern() {
    std::mt19937 rng(110);
    std::vector<uint8_t> row(width);
    for (auto& cell : row) cell = uint8_t(rng() & 1);
    return elementaryAutomaton::pattern(row, height, 110);
}
}
