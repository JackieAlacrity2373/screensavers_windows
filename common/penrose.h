#pragma once
#include <cmath>
#include <utility>
#include <vector>

namespace penrose {
constexpr double pi = 3.14159265358979323846;
constexpr double phi = 1.6180339887498948482;
constexpr int subdivisions = 6;

struct Point { double x, y; };
inline Point operator+(Point a, Point b) { return {a.x + b.x, a.y + b.y}; }
inline Point operator-(Point a, Point b) { return {a.x - b.x, a.y - b.y}; }
inline Point operator*(Point a, double s) { return {a.x * s, a.y * s}; }

// Each triangle is half a rhombus; its matching half shares the B-C diagonal.
struct Triangle {
    int kind;
    Point a, b, c;
};

inline std::vector<Triangle> seed() {
    std::vector<Triangle> result;
    for (int i = 0; i < 10; ++i) {
        double first = (2 * i - 1) * pi / 10.0;
        double second = (2 * i + 1) * pi / 10.0;
        Point b = {std::cos(first), std::sin(first)};
        Point c = {std::cos(second), std::sin(second)};
        if (i % 2 == 0) std::swap(b, c);
        result.push_back({0, {0, 0}, b, c});
    }
    return result;
}

inline std::vector<Triangle> subdivide(const std::vector<Triangle>& triangles) {
    std::vector<Triangle> result;
    result.reserve(triangles.size() * 3);
    for (const Triangle& triangle : triangles) {
        Point a = triangle.a, b = triangle.b, c = triangle.c;
        if (triangle.kind == 0) {
            Point p = a + (b - a) * (1.0 / phi);
            result.push_back({0, c, p, b});
            result.push_back({1, p, c, a});
        } else {
            Point q = b + (a - b) * (1.0 / phi);
            Point r = b + (c - b) * (1.0 / phi);
            result.push_back({1, r, c, a});
            result.push_back({1, q, r, b});
            result.push_back({0, r, q, a});
        }
    }
    return result;
}

inline std::vector<Triangle> makePatch() {
    std::vector<Triangle> result = seed();
    for (int i = 0; i < subdivisions; ++i) result = subdivide(result);
    return result;
}
}
