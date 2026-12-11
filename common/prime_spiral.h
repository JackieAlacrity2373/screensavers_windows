#pragma once
#include <cmath>
#include <cstdint>
#include <vector>

namespace primeSpiral {
constexpr int limit = 2000000;
constexpr double nearRadius = 12000.0;
constexpr double farRadius = 1000000.0;
constexpr double cycleSeconds = 240.0;
constexpr double pi = 3.14159265358979323846;

struct Point {
    float x, y, residue;
};

inline std::vector<Point> makePoints(int maximum) {
    if (maximum < 2) return {};
    std::vector<uint8_t> composite(static_cast<size_t>(maximum) + 1, 0);
    for (int p = 2; p <= maximum / p; ++p) {
        if (!composite[p]) {
            for (int multiple = p * p; multiple <= maximum; multiple += p)
                composite[multiple] = 1;
        }
    }
    std::vector<Point> points;
    for (int p = 2; p <= maximum; ++p) {
        if (!composite[p]) {
            double value = static_cast<double>(p);
            points.push_back({float(value * std::cos(value)),
                              float(value * std::sin(value)),
                              float(p % 44) / 44.0f});
        }
    }
    return points;
}

inline double radius(double seconds) {
    double phase = std::fmod(seconds, cycleSeconds) / cycleSeconds;
    double amount = 0.5 - 0.5 * std::cos(2.0 * pi * phase);
    return nearRadius * std::exp(std::log(farRadius / nearRadius) * amount);
}
}
