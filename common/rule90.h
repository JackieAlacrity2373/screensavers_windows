#pragma once
#include "elementary_automaton.h"

namespace rule90 {
constexpr int width = 511;
constexpr int height = 256;

inline std::vector<uint8_t> next(const std::vector<uint8_t>& row) {
    return elementaryAutomaton::next(row, 90);
}

inline std::vector<uint8_t> pattern() {
    std::vector<uint8_t> row(width);
    row[width / 2] = 1;
    return elementaryAutomaton::pattern(row, height, 90);
}
}
