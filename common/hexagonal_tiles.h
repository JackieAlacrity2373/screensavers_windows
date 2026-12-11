#pragma once
#include <cmath>
#include <vector>

namespace hexagonalTiles {
constexpr double radius = 0.055;
constexpr double root3 = 1.7320508075688772935;
constexpr double pi = 3.14159265358979323846;

struct Cell { int q, r; double x, y; };

inline std::vector<Cell> makePatch() {
    std::vector<Cell> cells;
    for (int q = -18; q <= 18; ++q) {
        for (int r = -26; r <= 26; ++r) {
            double x = radius * 1.5 * q;
            double y = radius * root3 * (r + 0.5 * q);
            if (std::abs(x) <= 1.35 && std::abs(y) <= 1.35)
                cells.push_back({q, r, x, y});
        }
    }
    return cells;
}
}
