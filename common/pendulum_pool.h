#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace pendulumPool {
constexpr double stepSeconds = 1.0 / 240.0;
constexpr double gravity = 0.65;
constexpr double length1 = 0.28, length2 = 0.30;
constexpr double mass1 = 1.0, mass2 = 0.8;
constexpr double pivotY = 0.86, waterY = 0.30, bobRadius = 0.022;
constexpr int waterSize = 384;
constexpr double waterHalfWidth = 2.0;

struct Vec2 { double x, y; };
struct State { double angle1, angle2, velocity1, velocity2; };

inline Vec2 firstBob(double pivotX, const State& s) {
    return {pivotX + length1 * std::sin(s.angle1), pivotY - length1 * std::cos(s.angle1)};
}
inline Vec2 secondBob(double pivotX, const State& s) {
    Vec2 first = firstBob(pivotX, s);
    return {first.x + length2 * std::sin(s.angle2), first.y - length2 * std::cos(s.angle2)};
}
inline Vec2 secondVelocity(const State& s) {
    return {length1 * std::cos(s.angle1) * s.velocity1 + length2 * std::cos(s.angle2) * s.velocity2,
            length1 * std::sin(s.angle1) * s.velocity1 + length2 * std::sin(s.angle2) * s.velocity2};
}

class Water {
public:
    std::array<double, waterSize> height = {};
    std::array<double, waterSize> velocity = {};

    double sample(double x) const {
        double index = std::clamp((x + waterHalfWidth) / (2.0 * waterHalfWidth) * (waterSize - 1),
                                  0.0, double(waterSize - 1));
        int i = std::min(int(index), waterSize - 2);
        double fraction = index - i;
        return height[i] * (1.0 - fraction) + height[i + 1] * fraction;
    }

    void impact(double x, double downwardSpeed) {
        double strength = std::min(0.09, std::max(0.0, downwardSpeed) * 0.30);
        constexpr double width = 0.038;
        for (int i = 1; i < waterSize - 1; ++i) {
            double position = -waterHalfWidth + 2.0 * waterHalfWidth * i / (waterSize - 1);
            double d = (position - x) / width;
            velocity[i] -= strength * std::exp(-d * d);
        }
    }

    void advance() {
        constexpr double dx = 2.0 * waterHalfWidth / (waterSize - 1);
        constexpr double speed = 0.35;
        constexpr double damping = 0.8;
        for (int i = 1; i < waterSize - 1; ++i) {
            double laplacian = (height[i - 1] - 2.0 * height[i] + height[i + 1]) / (dx * dx);
            velocity[i] += (speed * speed * laplacian - damping * velocity[i]) * stepSeconds;
        }
        for (int i = 1; i < waterSize - 1; ++i) height[i] += velocity[i] * stepSeconds;
    }
};

inline State derivative(const State& s, double pivotX, double time, double phase, const Water& water) {
    double delta = s.angle1 - s.angle2;
    double den = 2.0 * mass1 + mass2 - mass2 * std::cos(2.0 * delta);
    double a1 = (-gravity * (2.0 * mass1 + mass2) * std::sin(s.angle1)
                 - mass2 * gravity * std::sin(s.angle1 - 2.0 * s.angle2)
                 - 2.0 * std::sin(delta) * mass2 *
                   (s.velocity2 * s.velocity2 * length2 +
                    s.velocity1 * s.velocity1 * length1 * std::cos(delta))) / (length1 * den);
    double a2 = (2.0 * std::sin(delta) *
                 (s.velocity1 * s.velocity1 * length1 * (mass1 + mass2) +
                  gravity * (mass1 + mass2) * std::cos(s.angle1) +
                  s.velocity2 * s.velocity2 * length2 * mass2 * std::cos(delta))) / (length2 * den);
    Vec2 bob = secondBob(pivotX, s);
    Vec2 speed = secondVelocity(s);
    double submerged = std::clamp((waterY + water.sample(bob.x) - (bob.y - bobRadius)) /
                                  (2.0 * bobRadius), 0.0, 1.0);
    double fx = -0.15 * speed.x * submerged;
    double fy = (0.18 - 0.22 * speed.y) * submerged;
    double q1 = length1 * (std::cos(s.angle1) * fx + std::sin(s.angle1) * fy);
    double q2 = length2 * (std::cos(s.angle2) * fx + std::sin(s.angle2) * fy);
    double m11 = (mass1 + mass2) * length1 * length1;
    double m22 = mass2 * length2 * length2;
    double m12 = mass2 * length1 * length2 * std::cos(delta);
    double determinant = m11 * m22 - m12 * m12;
    a1 += (m22 * q1 - m12 * q2) / determinant;
    a2 += (m11 * q2 - m12 * q1) / determinant;
    a1 += 0.45 * std::sin(0.9 * time + phase) - 0.035 * s.velocity1;
    a2 -= 0.035 * s.velocity2;
    return {s.velocity1, s.velocity2, a1, a2};
}

inline State add(State a, State b, double scale) {
    return {a.angle1 + b.angle1 * scale, a.angle2 + b.angle2 * scale,
            a.velocity1 + b.velocity1 * scale, a.velocity2 + b.velocity2 * scale};
}

struct Pendulum {
    double pivotX, phase;
    State state;
    double lastImpact = -1.0;
};

struct World {
    Water water;
    std::array<Pendulum, 3> pendulums = {{
        {-0.48, 0.0, {1.15, 1.32, 0, 0}},
        {0.0, 2.1, {-1.35, -1.05, 0, 0}},
        {0.48, 4.2, {0.98, 1.24, 0, 0}}
    }};
    double time = 0;
    unsigned impacts = 0;

    void advance() {
        for (Pendulum& p : pendulums) {
            Vec2 before = secondBob(p.pivotX, p.state);
            double beforeLevel = waterY + water.sample(before.x);
            State k1 = derivative(p.state, p.pivotX, time, p.phase, water);
            State k2 = derivative(add(p.state, k1, stepSeconds / 2), p.pivotX, time + stepSeconds / 2, p.phase, water);
            State k3 = derivative(add(p.state, k2, stepSeconds / 2), p.pivotX, time + stepSeconds / 2, p.phase, water);
            State k4 = derivative(add(p.state, k3, stepSeconds), p.pivotX, time + stepSeconds, p.phase, water);
            p.state = add(p.state, k1, stepSeconds / 6);
            p.state = add(p.state, k2, stepSeconds / 3);
            p.state = add(p.state, k3, stepSeconds / 3);
            p.state = add(p.state, k4, stepSeconds / 6);
            Vec2 after = secondBob(p.pivotX, p.state);
            double afterLevel = waterY + water.sample(after.x);
            double downwardSpeed = (before.y - after.y) / stepSeconds;
            if (before.y - bobRadius > beforeLevel && after.y - bobRadius <= afterLevel &&
                downwardSpeed > 0 && time - p.lastImpact >= 0.6) {
                water.impact(after.x, downwardSpeed);
                p.lastImpact = time;
                ++impacts;
            }
        }
        water.advance();
        time += stepSeconds;
    }
};
}
