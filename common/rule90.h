#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

namespace rule90 {
constexpr int width = 511;
constexpr int height = 256;

inline std::vector<uint8_t> next(const std::vector<uint8_t>& row) {
    std::vector<uint8_t> result(row.size());
    for (size_t i = 0; i < row.size(); ++i) {
        uint8_t left = i > 0 ? row[i - 1] : 0;
        uint8_t right = i + 1 < row.size() ? row[i + 1] : 0;
        result[i] = left ^ right;
    }
    return result;
}

inline std::vector<uint8_t> pattern() {
    std::vector<uint8_t> pixels(width * height);
    std::vector<uint8_t> row(width);
    row[width / 2] = 1;
    for (int y = 0; y < height; ++y) {
        std::copy(row.begin(), row.end(), pixels.begin() + y * width);
        row = next(row);
    }
    return pixels;
}
}
