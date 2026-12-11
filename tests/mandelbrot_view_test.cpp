#include "../viz/mandelbrot.cpp"
#include <cassert>
#include <cmath>

int main() {
    V viz;
    double x, y, scale, previous = 4.0;
    for (int t = 0; t <= 120; ++t) {
        viz.view(t, x, y, scale);
        assert(scale <= 3.0000000001 && scale >= 0.00000999999999);
        assert(scale < previous);
        previous = scale;
    }
    assert(std::abs(scale - 1e-5) < 1e-15);
    previous = 0.0;
    for (int t = 120; t <= 240; ++t) {
        viz.view(t, x, y, scale);
        assert(scale > previous);
        previous = scale;
    }

    double left, right, center;
    viz.view(119.9, x, y, left);
    viz.view(120.0, x, y, center);
    viz.view(120.1, x, y, right);
    assert(std::abs(std::log(left / center)) < 0.0001);
    assert(std::abs(std::log(right / center)) < 0.0001);
    assert(left == right);
    viz.view(120.0 - 1.0 / 60.0, x, y, left);
    assert(std::abs(std::log(left / center)) < 1e-8);
    viz.view(240, x, y, scale);
    assert(std::abs(scale - 3.0) < 1e-12);

    assert(destinationCount >= 3);
    for (int i = 0; i < destinationCount; ++i) {
        double start = i * 240.0;
        const ZoomPoint& expected = destinations[i];
        assert(expected.scale >= 1e-5 && expected.scale < 3.0);
        for (int j = 0; j < i; ++j)
            assert(std::hypot(expected.x - destinations[j].x, expected.y - destinations[j].y) > 0.001);
        viz.view(start + 120.0, x, y, scale);
        assert(x == expected.x && y == expected.y);
        assert(std::abs(std::log(scale / expected.scale)) < 1e-12);
        double prior = 4.0;
        for (int s = 0; s <= 120; ++s) {
            viz.view(start + s, x, y, scale);
            assert(scale < prior);
            prior = scale;
        }
        prior = 0.0;
        for (int s = 120; s <= 240; ++s) {
            viz.view(start + s, x, y, scale);
            assert(scale > prior);
            prior = scale;
        }
        double x0, y0, s0, x1, y1, s1;
        viz.view(start + 240.0 - 0.001, x0, y0, s0);
        viz.view(start + 240.0, x1, y1, s1);
        assert(std::hypot(x1 - x0, y1 - y0) < 1e-8);
        assert(std::abs(std::log(s1 / s0)) < 1e-8);
    }
}
