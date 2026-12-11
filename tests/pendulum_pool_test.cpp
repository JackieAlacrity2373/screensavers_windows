#include "pendulum_pool.h"
#include <cassert>
#include <cmath>

int main() {
    using namespace pendulumPool;
    State s = {0.2, -0.2, 1.0, -1.0};
    Vec2 joint = firstBob(0, s), bob = secondBob(0, s);
    assert(std::abs(std::hypot(joint.x, joint.y - pivotY) - length1) < 1e-12);
    assert(std::abs(std::hypot(bob.x - joint.x, bob.y - joint.y) - length2) < 1e-12);
    Vec2 speed = secondVelocity(s);
    State shifted = add(s, {s.velocity1, s.velocity2, 0, 0}, 1e-6);
    Vec2 next = secondBob(0, shifted);
    assert(std::abs((next.x - bob.x) / 1e-6 - speed.x) < 1e-6);
    assert(std::abs((next.y - bob.y) / 1e-6 - speed.y) < 1e-6);

    Water submerged, dry;
    dry.height.fill(-0.2);
    State wetAcceleration = derivative(s, 0, 0, 0, submerged);
    State dryAcceleration = derivative(s, 0, 0, 0, dry);
    assert(std::abs(wetAcceleration.velocity1 - dryAcceleration.velocity1) > 1e-4);
    assert(std::abs(wetAcceleration.velocity2 - dryAcceleration.velocity2) > 1e-4);

    Water water;
    water.impact(0, 0);
    for (double v : water.velocity) assert(v == 0);
    water.impact(0, 0.3);
    for (int i = 0; i < 240; ++i) water.advance();
    assert(std::abs(water.sample(0.25)) > 1e-5);
    assert(std::abs(water.sample(-0.25) - water.sample(0.25)) < 1e-8);

    World world;
    unsigned halfway = 0;
    double largestWave = 0;
    for (int step = 0; step < 120 * 240; ++step) {
        world.advance();
        if (step == 80 * 240) halfway = world.impacts;
        if (step % 240 == 0) {
            for (double h : world.water.height) {
                assert(std::isfinite(h));
                largestWave = std::max(largestWave, std::abs(h));
            }
            for (const auto& pendulum : world.pendulums) {
                assert(std::isfinite(pendulum.state.angle1));
                assert(std::isfinite(pendulum.state.angle2));
                assert(std::isfinite(pendulum.state.velocity1));
                assert(std::isfinite(pendulum.state.velocity2));
            }
        }
    }
    assert(world.impacts > halfway + 5);
    assert(largestWave > 0.002 && largestWave < 0.1);
    for (const auto& pendulum : world.pendulums) assert(pendulum.lastImpact > 100.0);
}
