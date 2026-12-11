#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <random>

struct BlackHoleFrame {
    double x, y, radius, flash;
};

class BlackHoleMotion {
    std::mt19937_64 random;
    double width = 0, height = 0, radius = 0;
    double x = 0, y = 0, vx = 0, vy = 0, lastTime = 0;
    double depth = 0, depthVelocity = 0;
    double lastCorner = -std::numeric_limits<double>::infinity();
    bool started = false;

    double unit() { return std::generate_canonical<double, 53>(random); }
    double speed() const { return 0.16 * std::min(width, height); }
    double maxX() const { return width - radius; }
    double maxY() const { return height - radius; }

    void chooseDirection(int xSign, int ySign) {
        double angle = 0.25 + unit() * 1.0707963267948966;
        vx = xSign * speed() * std::cos(angle);
        vy = ySign * speed() * std::sin(angle);
    }

    void resize(double w, double h) {
        double fx = started ? (x - radius) / (width - 2.0 * radius) : 0.2 + unit() * 0.6;
        double fy = started ? (y - radius) / (height - 2.0 * radius) : 0.2 + unit() * 0.6;
        width = w; height = h;
        radius = 0.105 * std::min(width, height);
        x = radius + std::clamp(fx, 0.0, 1.0) * (width - 2.0 * radius);
        y = radius + std::clamp(fy, 0.0, 1.0) * (height - 2.0 * radius);
        if (started) {
            double oldSpeed = std::hypot(vx, vy);
            vx *= speed() / oldSpeed;
            vy *= speed() / oldSpeed;
        } else {
            chooseDirection(unit() < 0.5 ? -1 : 1, unit() < 0.5 ? -1 : 1);
            depth = 0.6 + 0.4 * unit();
            depthVelocity = unit() < 0.5 ? -0.04 : 0.04;
        }
    }

public:
    explicit BlackHoleMotion(uint64_t seed) : random(seed) {}

    BlackHoleFrame advance(double time, int w, int h) {
        if (w <= 0 || h <= 0) return {0, 0, 0, 0};
        if (w != width || h != height) resize(w, h);
        if (!started) {
            started = true;
            lastTime = time;
        }

        double now = lastTime;
        double remaining = std::max(0.0, time - lastTime);
        while (remaining > 0.0) {
            double tx = ((vx > 0 ? maxX() : radius) - x) / vx;
            double ty = ((vy > 0 ? maxY() : radius) - y) / vy;
            double tz = ((depthVelocity > 0 ? 1.0 : 0.6) - depth) / depthVelocity;
            double travel = std::max(0.0, std::min({tx, ty, tz}));
            if (remaining < travel) {
                x += vx * remaining;
                y += vy * remaining;
                depth += depthVelocity * remaining;
                remaining = 0.0;
                break;
            }
            x += vx * travel; y += vy * travel; depth += depthVelocity * travel;
            remaining -= travel; now += travel;
            double tolerance = 1e-10 * std::max(1.0, travel);
            bool hitX = tx <= travel + tolerance, hitY = ty <= travel + tolerance;
            bool hitDepth = tz <= travel + tolerance;
            if (hitX) { x = vx > 0 ? maxX() : radius; vx = -vx; }
            if (hitY) { y = vy > 0 ? maxY() : radius; vy = -vy; }
            if (hitDepth) { depth = depthVelocity > 0 ? 1.0 : 0.6; depthVelocity = -depthVelocity; }
            if (hitX && hitY) lastCorner = now;
        }
        lastTime = time;
        double age = time - lastCorner;
        double flash = age >= 0.0 ? std::clamp((0.3 - age) / 0.24, 0.0, 1.0) : 0.0;
        double visibleRadius = radius * depth;
        // Map the motion into the current radius's bounds so edge and corner hits stay exact.
        double visibleX = visibleRadius + (x - radius) / (width - 2.0 * radius) * (width - 2.0 * visibleRadius);
        double visibleY = visibleRadius + (y - radius) / (height - 2.0 * radius) * (height - 2.0 * visibleRadius);
        return {visibleX, visibleY, visibleRadius, flash};
    }
};
