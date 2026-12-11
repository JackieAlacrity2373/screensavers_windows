#include "filtered_fractal.h"
const char* g_vizName = "Mandelbrot Zoom";

namespace {
struct ZoomPoint { double x, y, scale; };
constexpr ZoomPoint destinations[] = {
    {-0.743643887037151, 0.13182590420533, 1e-5},
    {-1.25066, 0.02012, 1e-4},
    {-1.768778833, 0.001738996, 1e-4},
    {-0.7453, 0.1127, 1e-3},
    {-0.101096363845, 0.956286510809, 1e-3}
};
constexpr int destinationCount = sizeof(destinations) / sizeof(destinations[0]);
}

struct V : FilteredFractal<FractalViz> {
    V() { zoomOut = 3.0; zoomIn = 1e-5; period = 240; }
    void view(double t, double& x, double& y, double& scale) override {
        double cycle = std::floor(t / period);
        double local = t - cycle * period;
        int index = int(std::fmod(cycle, double(destinationCount)));
        if (index < 0) index += destinationCount;
        const ZoomPoint& current = destinations[index];
        const ZoomPoint& next = destinations[(index + 1) % destinationCount];
        auto ease = [](double u) { return u * u * u * (u * (u * 6.0 - 15.0) + 10.0); };
        double p = 2.0 * std::min(local, period - local) / period;
        double k = ease(p);
        double move = ease(std::clamp((local - (period - 12.0)) / 12.0, 0.0, 1.0));
        x = current.x + (next.x - current.x) * move;
        y = current.y + (next.y - current.y) * move;
        scale = std::exp(std::log(zoomOut) + (std::log(current.scale) - std::log(zoomOut)) * k);
    }
    const char* body() override { return R"(
void main() {
    dvec2 c = pos(), z = dvec2(0.0);
    double x = c.x - 0.25, y2 = c.y * c.y, q = x * x + y2;
    bool knownInside = q * (q + x) <= 0.25 * y2 || (c.x + 1.0) * (c.x + 1.0) + y2 <= 0.0625;
    float orbit2 = 100.0;
    int i = 0;
    for (; i < maxIter; i++) {
        z = dvec2(z.x * z.x - z.y * z.y, 2.0 * z.x * z.y) + c;
        double r2 = dot(z, z);
        orbit2 = min(orbit2, float(r2));
        if (r2 > 4096.0 || (knownInside && i >= 63)) break;
    }
    if (knownInside || i >= maxIter) {
        col = vec4(mix(vec3(0.025, 0.015, 0.09), vec3(0.15, 0.035, 0.22), exp(-3.0 * sqrt(orbit2))), 1.0);
        return;
    }
    float mu = float(i) + 1.0 - log2(log2(float(dot(z, z))) * 0.5);
    float band = 0.5 - 0.5 * cos(2.4 * log(1.0 + max(mu, 0.0)));
    col = vec4(colorRamp(band, vec3(0.025, 0.04, 0.18), vec3(0.08, 0.28, 0.62),
                         vec3(0.08, 0.72, 0.73), vec3(0.88, 0.66, 0.34),
                         vec3(0.88, 0.22, 0.30)), 1.0);
})"; }
};
Viz* createViz() { return new V; }
