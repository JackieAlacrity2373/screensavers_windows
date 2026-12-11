#include "../viz/julia.cpp"
#include <cassert>
#include <cmath>

int main() {
    V viz;
    assert(!viz.detailedColors());
    assert(viz.parameterTime(30) == 30);
    double x, y, scale;
    viz.view(0, x, y, scale);
    assert(std::abs(scale - 3.2) < 1e-12);
    viz.view(30, x, y, scale);
    assert(std::abs(scale - std::sqrt(3.2 * 1.6)) < 1e-9);
    viz.view(60, x, y, scale);
    assert(std::abs(scale - 1.6) < 1e-12);
    viz.view(120, x, y, scale);
    assert(std::abs(scale - 3.2) < 1e-12);
}
