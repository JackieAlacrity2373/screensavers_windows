#include "penrose.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <map>
#include <utility>

using KeyPoint = std::pair<long long, long long>;
using Edge = std::pair<KeyPoint, KeyPoint>;
struct Diagonal { int count, kind; float x, y; };

KeyPoint key(penrose::Point p) {
    return {std::llround(p.x * 1e8), std::llround(p.y * 1e8)};
}

double distance(penrose::Point a, penrose::Point b) {
    return std::hypot(a.x - b.x, a.y - b.y);
}

double area(const penrose::Triangle& t) {
    auto b = t.b - t.a, c = t.c - t.a;
    return std::abs(b.x * c.y - b.y * c.x) * 0.5;
}

int main() {
    auto triangles = penrose::seed();
    double originalArea = 0;
    for (const auto& t : triangles) originalArea += area(t);
    assert(std::abs(originalArea - 5.0 * std::sin(penrose::pi / 5.0)) < 1e-12);
    for (int iteration = 0; iteration < penrose::subdivisions; ++iteration) {
        triangles = penrose::subdivide(triangles);
        double total = 0;
        for (const auto& t : triangles) total += area(t);
        assert(std::abs(total - originalArea) < 1e-9);
    }
    assert(triangles.size() == 2330);
    std::map<Edge, Diagonal> diagonals;
    for (const auto& t : triangles) {
        assert(t.kind == 0 || t.kind == 1);
        double side = distance(t.a, t.b);
        assert(side > 0 && std::abs(side - distance(t.a, t.c)) < 1e-10);
        double ratio = distance(t.b, t.c) / side;
        assert(std::abs(ratio - (t.kind == 0 ? 1.0 / penrose::phi : penrose::phi)) < 1e-9);
        auto b = key(t.b), c = key(t.c);
        if (c < b) std::swap(b, c);
        float centerX = float((t.b.x + t.c.x) * 0.5);
        float centerY = float((t.b.y + t.c.y) * 0.5);
        auto inserted = diagonals.emplace(Edge{b, c}, Diagonal{0, t.kind, centerX, centerY});
        auto& match = inserted.first->second;
        assert(match.kind == t.kind);
        assert(match.x == centerX && match.y == centerY);
        assert(++match.count <= 2);
    }
    for (const auto& item : diagonals) {
        if (item.second.count == 1) {
            double x = (item.first.first.first + item.first.second.first) * 0.5e-8;
            double y = (item.first.first.second + item.first.second.second) * 0.5e-8;
            assert(std::hypot(x, y) >= 0.94);
        }
    }
}
