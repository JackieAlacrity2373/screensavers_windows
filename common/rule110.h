#pragma once
#include <algorithm>
#include <cstdint>
#include <random>
#include <vector>

namespace rule110 {
constexpr int width = 511, height = 256;

inline std::vector<uint8_t> next(const std::vector<uint8_t>& row) {
    std::vector<uint8_t> result(row.size());
    for (size_t i = 0; i < row.size(); ++i) {
        int left = i ? row[i - 1] : 0;
        int right = i + 1 < row.size() ? row[i + 1] : 0;
        int neighborhood = left * 4 + row[i] * 2 + right;
        result[i] = (110 >> neighborhood) & 1;
    }
    return result;
}

inline std::vector<uint8_t> pattern() {
    std::mt19937 rng(110);
    std::vector<uint8_t> pixels(width * height), row(width);
    for (auto& cell : row) cell = uint8_t(rng() & 1);
    for (int y = 0; y < height; ++y) {
        std::copy(row.begin(), row.end(), pixels.begin() + y * width);
        row = next(row);
    }
    return pixels;
}
}
