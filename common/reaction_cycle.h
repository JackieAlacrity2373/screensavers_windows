#pragma once
#include <cmath>
#include <cstddef>
#include <vector>

class ReactionCycle {
    std::vector<float> previous;
    double qualifiedSince = -1.0;
    double previousTime = -1.0;

public:
    bool observe(double time, const float* state, size_t count) {
        size_t empty = 0;
        double change = 0.0;
        for (size_t i = 0; i < count; ++i) {
            float b = state[i * 2 + 1];
            if (b < 0.01f) ++empty;
            if (!previous.empty()) change += std::abs(b - previous[i]);
        }
        bool qualified = !previous.empty() &&
                         time > previousTime && time - previousTime <= 2.0 &&
                         empty * 10 < count &&
                         change / count < 0.008;
        previous.resize(count);
        for (size_t i = 0; i < count; ++i) previous[i] = state[i * 2 + 1];
        previousTime = time;
        if (!qualified) {
            qualifiedSince = -1.0;
            return false;
        }
        if (qualifiedSince < 0.0) qualifiedSince = time;
        return time - qualifiedSince >= 10.0;
    }

    void reset() {
        previous.clear();
        qualifiedSince = -1.0;
        previousTime = -1.0;
    }
};
