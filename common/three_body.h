#pragma once
#include <array>
#include <cmath>

namespace threeBody {
constexpr double softening = 0.04;
constexpr double stepSeconds = 0.002;
constexpr double speed = 0.32;

struct Vec2 {
    double x, y;
};

inline Vec2 operator+(Vec2 a, Vec2 b) { return {a.x + b.x, a.y + b.y}; }
inline Vec2 operator-(Vec2 a, Vec2 b) { return {a.x - b.x, a.y - b.y}; }
inline Vec2 operator*(Vec2 a, double s) { return {a.x * s, a.y * s}; }

struct Body {
    double mass;
    Vec2 position, velocity;
};

using System = std::array<Body, 3>;

inline System initialSystem() {
    constexpr double separation = 0.75;
    constexpr double outerRadius = 3.4;
    double innerSpeed = std::sqrt(6.0 * separation * separation /
        std::pow(separation * separation + softening * softening, 1.5));
    double outerSpeed = std::sqrt(7.0 * outerRadius * outerRadius /
        std::pow(outerRadius * outerRadius + softening * softening, 1.5));
    System bodies = {{
        {4.0, {-separation / 3.0, 0.0}, {0.0, -innerSpeed / 3.0}},
        {2.0, {2.0 * separation / 3.0, 0.0}, {0.0, 2.0 * innerSpeed / 3.0}},
        {1.0, {0.0, outerRadius}, {-outerSpeed, 0.0}}
    }};
    Vec2 center = {0.0, 0.0}, drift = {0.0, 0.0};
    for (const Body& body : bodies) {
        center = center + body.position * body.mass;
        drift = drift + body.velocity * body.mass;
    }
    center = center * (1.0 / 7.0);
    drift = drift * (1.0 / 7.0);
    for (Body& body : bodies) {
        body.position = body.position - center;
        body.velocity = body.velocity - drift;
    }
    return bodies;
}

inline std::array<Vec2, 3> acceleration(const System& bodies) {
    std::array<Vec2, 3> result = {};
    for (int i = 0; i < 3; ++i) {
        for (int j = i + 1; j < 3; ++j) {
            Vec2 delta = bodies[j].position - bodies[i].position;
            double r2 = delta.x * delta.x + delta.y * delta.y + softening * softening;
            double factor = 1.0 / (r2 * std::sqrt(r2));
            result[i] = result[i] + delta * (bodies[j].mass * factor);
            result[j] = result[j] - delta * (bodies[i].mass * factor);
        }
    }
    return result;
}

inline void advance(System& bodies, double dt) {
    auto before = acceleration(bodies);
    for (int i = 0; i < 3; ++i) {
        bodies[i].position = bodies[i].position + bodies[i].velocity * dt + before[i] * (0.5 * dt * dt);
    }
    auto after = acceleration(bodies);
    for (int i = 0; i < 3; ++i) {
        bodies[i].velocity = bodies[i].velocity + (before[i] + after[i]) * (0.5 * dt);
    }
}
}
