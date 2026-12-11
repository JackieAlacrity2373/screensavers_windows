#include "blackhole_motion.h"
#include <cassert>
#include <cmath>

static void checkBounds(const BlackHoleFrame& frame, int w, int h) {
    const double epsilon = 1e-7;
    double maxRadius = 0.105 * std::min(w, h);
    assert(frame.radius >= 0.6 * maxRadius - epsilon && frame.radius <= maxRadius + epsilon);
    assert(frame.x >= frame.radius - epsilon && frame.x <= w - frame.radius + epsilon);
    assert(frame.y >= frame.radius - epsilon && frame.y <= h - frame.radius + epsilon);
    assert(frame.flash >= 0.0 && frame.flash <= 1.0);
}

static double motionCoordinate(double position, double visibleRadius, double extent, double maxRadius) {
    return maxRadius + (position - visibleRadius) / (extent - 2.0 * visibleRadius) * (extent - 2.0 * maxRadius);
}

int main() {
    constexpr int w = 1920, h = 1080;
    constexpr double dt = 0.025;
    constexpr double maxRadius = 0.105 * h;
    BlackHoleMotion motion(42);
    BlackHoleFrame previous = motion.advance(0, w, h);
    BlackHoleFrame beforePrevious = previous;
    int xBounces = 0, yBounces = 0, depthBounces = 0;
    for (int i = 1; i <= 24000; ++i) {
        BlackHoleFrame frame = motion.advance(i * dt, w, h);
        checkBounds(frame, w, h);
        if (i >= 2) {
            double x0 = motionCoordinate(beforePrevious.x, beforePrevious.radius, w, maxRadius);
            double x1 = motionCoordinate(previous.x, previous.radius, w, maxRadius);
            double x2 = motionCoordinate(frame.x, frame.radius, w, maxRadius);
            double y0 = motionCoordinate(beforePrevious.y, beforePrevious.radius, h, maxRadius);
            double y1 = motionCoordinate(previous.y, previous.radius, h, maxRadius);
            double y2 = motionCoordinate(frame.y, frame.radius, h, maxRadius);
            if ((x1 - x0) * (x2 - x1) < 0) {
                assert(std::min(x1 - maxRadius, w - maxRadius - x1) < 0.16 * h * dt);
                assert(std::abs((y2 - y1) - (y1 - y0)) < 1e-5 ||
                       std::min(y1 - maxRadius, h - maxRadius - y1) < 0.16 * h * dt);
                ++xBounces;
            }
            if ((y1 - y0) * (y2 - y1) < 0) {
                assert(std::min(y1 - maxRadius, h - maxRadius - y1) < 0.16 * h * dt);
                assert(std::abs((x2 - x1) - (x1 - x0)) < 1e-5 ||
                       std::min(x1 - maxRadius, w - maxRadius - x1) < 0.16 * h * dt);
                ++yBounces;
            }
            if ((previous.radius - beforePrevious.radius) * (frame.radius - previous.radius) < 0) {
                double nearestDepthWall = std::min(previous.radius - 0.6 * maxRadius, maxRadius - previous.radius);
                assert(nearestDepthWall < 0.04 * maxRadius * dt);
                ++depthBounces;
            }
        }
        assert(frame.flash == 0.0);
        beforePrevious = previous;
        previous = frame;
    }
    assert(xBounces > 10 && yBounces > 10 && depthBounces > 10);

    // Resize a known trajectory so its independently reflected axes meet at a corner.
    BlackHoleMotion corner(1), nearMiss(1);
    BlackHoleFrame initial = corner.advance(0, w, h);
    BlackHoleFrame next = corner.advance(0.01, w, h);
    nearMiss.advance(0, w, h);
    nearMiss.advance(0.01, w, h);
    double x = motionCoordinate(next.x, next.radius, w, maxRadius);
    double y = motionCoordinate(next.y, next.radius, h, maxRadius);
    double vx = (x - motionCoordinate(initial.x, initial.radius, w, maxRadius)) / 0.01;
    double vy = (y - motionCoordinate(initial.y, initial.radius, h, maxRadius)) / 0.01;
    double tx = ((vx > 0 ? w - maxRadius : maxRadius) - x) / vx;
    double ty = ((vy > 0 ? h - maxRadius : maxRadius) - y) / vy;
    double scale = (h - 2.0 * maxRadius) / (w - 2.0 * maxRadius);
    double resizeTime = 0.01 + (scale * tx - ty) / (scale - 1.0);
    corner.advance(resizeTime, w, h);
    corner.advance(resizeTime, h, h);
    BlackHoleFrame hit = corner.advance(0.01 + ty + 1e-8, h, h);
    assert(hit.flash > 0.99);
    assert(std::min(hit.x - hit.radius, h - hit.radius - hit.x) < 1e-4);
    assert(std::min(hit.y - hit.radius, h - hit.radius - hit.y) < 1e-4);
    BlackHoleFrame faded = corner.advance(0.01 + ty + 0.4, h, h);
    assert(faded.flash == 0.0);
    nearMiss.advance(resizeTime + 0.001, w, h);
    nearMiss.advance(resizeTime + 0.001, h, h);
    assert(nearMiss.advance(0.01 + ty + 0.1, h, h).flash == 0.0);

    BlackHoleMotion singleStep(99), manySteps(99), differentSeed(100);
    BlackHoleFrame start = singleStep.advance(0, w, h);
    manySteps.advance(0, w, h);
    BlackHoleFrame other = differentSeed.advance(0, w, h);
    assert(start.x != other.x || start.y != other.y);
    BlackHoleFrame once = singleStep.advance(120, w, h);
    BlackHoleFrame stepped = {};
    for (int i = 1; i <= 4800; ++i) stepped = manySteps.advance(i * dt, w, h);
    assert(std::abs(once.x - stepped.x) < 1e-5);
    assert(std::abs(once.y - stepped.y) < 1e-5);
    assert(std::abs(once.radius - stepped.radius) < 1e-5);
    assert(std::abs(once.flash - stepped.flash) < 1e-5);

    const int widths[] = {1920, 400, 1, 1080};
    const int heights[] = {1080, 900, 1, 1920};
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 200; ++j) {
            BlackHoleFrame frame = motion.advance(600.1 + i * 10 + j * 0.04, widths[i], heights[i]);
            checkBounds(frame, widths[i], heights[i]);
        }
    }
}
