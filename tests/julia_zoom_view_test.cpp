#include "../viz/julia_zoom.cpp"
#include <cassert>
#include <cmath>
#include <complex>

int main() {
    V viz;
    assert(viz.detailedColors());
    double x, y, scale;
    viz.view(0, x, y, scale);
    double centerX = x, centerY = y;
    assert(std::abs(scale - 3.2) < 1e-12);
    for (int t = 0; t <= 240; ++t) {
        viz.view(t, x, y, scale);
        assert(x == centerX && y == centerY);
        assert(scale >= 0.01 - 1e-12 && scale <= 3.2 + 1e-12);
        assert(viz.parameterTime(t) == 60.0);
    }
    viz.view(120, x, y, scale);
    assert(std::abs(scale - 0.01) < 1e-12);
    viz.view(240, x, y, scale);
    assert(std::abs(scale - 3.2) < 1e-12);
    std::complex<double> point(centerX, centerY);
    std::complex<double> parameter = std::polar(0.7885, 60.0 * 0.055);
    assert(std::abs(point * point + parameter - point) < 1e-12);
}
