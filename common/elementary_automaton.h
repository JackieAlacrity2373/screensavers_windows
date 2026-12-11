#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace elementaryAutomaton {
inline std::vector<uint8_t> next(const std::vector<uint8_t>& row, uint8_t rule) {
    std::vector<uint8_t> result(row.size());
    for (size_t i = 0; i < row.size(); ++i) {
        int left = i > 0 ? row[i - 1] : 0;
        int right = i + 1 < row.size() ? row[i + 1] : 0;
        int neighborhood = left * 4 + row[i] * 2 + right;
        result[i] = (rule >> neighborhood) & 1;
    }
    return result;
}

inline std::vector<uint8_t> pattern(std::vector<uint8_t> row, size_t height, uint8_t rule) {
    size_t width = row.size();
    std::vector<uint8_t> pixels(width * height);
    for (size_t y = 0; y < height; ++y) {
        std::copy(row.begin(), row.end(), pixels.begin() + y * width);
        row = next(row, rule);
    }
    return pixels;
}
}
