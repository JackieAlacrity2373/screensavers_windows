#include "../viz/phoenix.cpp"
#include <cassert>
#include <cmath>

int main() {
    const double cycle = 2.0 * travelSeconds + pauseSeconds;
    assert(phoenixTime(0.0) == 0.0);
    assert(std::abs(phoenixTime(travelSeconds) - turnTime) < 1e-12);
    assert(phoenixTime(travelSeconds + pauseSeconds / 2.0) == turnTime);
    assert(phoenixTime(travelSeconds + pauseSeconds) == turnTime);
    assert(phoenixTime(cycle) == 0.0);
    for (double t = 0; t < travelSeconds; t += 0.1) {
        assert(phoenixTime(t + 0.1) >= phoenixTime(t));
        assert(std::abs(phoenixTime(t) - phoenixTime(cycle - t)) < 1e-12);
        assert(std::abs(phoenixTime(t) - phoenixTime(t + cycle)) < 1e-12);
    }
    assert(turnTime - phoenixTime(travelSeconds - 0.01) < 0.0001);
    assert(phoenixTime(0.01) < 0.0001);
}
