#include "../common/three_body.h"
#include <algorithm>
#include <cassert>
#include <cmath>

double energy(const threeBody::System& bodies) {
    double result = 0.0;
    for (int i = 0; i < 3; ++i) {
        const auto& b = bodies[i];
        result += 0.5 * b.mass * (b.velocity.x * b.velocity.x + b.velocity.y * b.velocity.y);
        for (int j = i + 1; j < 3; ++j) {
            auto d = bodies[j].position - b.position;
            result -= b.mass * bodies[j].mass /
                std::sqrt(d.x * d.x + d.y * d.y + threeBody::softening * threeBody::softening);
        }
    }
    return result;
}

int main() {
    threeBody::System probe = {{
        {4, {0, 0}, {0, 0}}, {2, {1, 0}, {0, 0}}, {1, {0, 2}, {0, 0}}
    }};
    auto forces = threeBody::acceleration(probe);
    double e2 = threeBody::softening * threeBody::softening;
    assert(std::abs(forces[0].x - 2.0 / std::pow(1.0 + e2, 1.5)) < 1e-12);
    assert(std::abs(forces[0].y - 2.0 / std::pow(4.0 + e2, 1.5)) < 1e-12);

    auto bodies = threeBody::initialSystem();
    assert(bodies[0].mass == 4 && bodies[1].mass == 2 && bodies[2].mass == 1);
    threeBody::Vec2 center{0, 0}, momentum{0, 0};
    for (const auto& b : bodies) {
        center = center + b.position * b.mass;
        momentum = momentum + b.velocity * b.mass;
    }
    assert(std::hypot(center.x, center.y) < 1e-12);
    assert(std::hypot(momentum.x, momentum.y) < 1e-12);
    auto accel = threeBody::acceleration(bodies);
    threeBody::Vec2 net{0, 0};
    for (int i = 0; i < 3; ++i) net = net + accel[i] * bodies[i].mass;
    assert(std::hypot(net.x, net.y) < 1e-12);

    auto start = bodies;
    double e0 = energy(bodies);
    double maxError = 0.0, maxRadius = 0.0;
    for (int step = 0; step < 500000; ++step) {
        threeBody::advance(bodies, threeBody::stepSeconds);
        if (step % 100 == 0) {
            maxError = std::max(maxError, std::abs((energy(bodies) - e0) / e0));
            for (const auto& b : bodies) {
                assert(std::isfinite(b.position.x) && std::isfinite(b.position.y));
                maxRadius = std::max(maxRadius, std::hypot(b.position.x, b.position.y));
            }
        }
    }
    assert(maxError < 0.001);
    assert(maxRadius < 10.0);
    for (int i = 0; i < 3; ++i)
        assert(std::hypot(bodies[i].position.x - start[i].position.x,
                          bodies[i].position.y - start[i].position.y) > 0.01);
    momentum = {0, 0};
    for (const auto& b : bodies) momentum = momentum + b.velocity * b.mass;
    assert(std::hypot(momentum.x, momentum.y) < 1e-9);
}
