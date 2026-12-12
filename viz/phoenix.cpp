#include "filtered_fractal.h"
const char* g_vizName = "Phoenix Fractal";

namespace {
constexpr double turnTime = 13.0;
constexpr double travelSeconds = 16.0;
constexpr double pauseSeconds = 1.5;
constexpr double pi = 3.14159265358979323846;

double phoenixTime(double t) {
    double phase = std::fmod(t, 2.0 * travelSeconds + pauseSeconds);
    if (phase <= travelSeconds)
        return turnTime * 0.5 * (1.0 - std::cos(pi * phase / travelSeconds));
    if (phase <= travelSeconds + pauseSeconds) return turnTime;
    double returning = phase - travelSeconds - pauseSeconds;
    return turnTime * 0.5 * (1.0 + std::cos(pi * returning / travelSeconds));
}
}

struct V : FilteredFractal<FractalViz> {
    V() { baseIter = 200; }
    void view(double t, double& x, double& y, double& s) override { x = 0; y = 0; s = 2.8 + 0.6 * std::sin(t * 0.05); }
    void setUniforms(double t, int w, int h) override {
        FractalViz::setUniforms(phoenixTime(t), w, h);
    }
    const char* body() override { return R"(
void main() {
    vec2 z = vec2(pos());
    z = vec2(z.y, z.x) * 1.0;  // rotate into the usual orientation
    vec2 zp = vec2(0);
    // Phoenix map: z' = z^2 + c.x + c.y * zprev
    vec2 c = vec2(0.5667 + 0.04 * sin(time * 0.2), -0.5 + 0.05 * cos(time * 0.15));
    int i = 0;
    for (; i < 160; i++) {
        vec2 z2 = vec2(z.x * z.x - z.y * z.y, 2.0 * z.x * z.y);
        vec2 n = z2 + vec2(c.x, 0) + c.y * zp;
        zp = z; z = n;
        if (dot(z, z) > 64.0) break;
    }
    if (i >= 160) { col = vec4(0.06, 0.015, 0.09, 1); return; }
    float mu = float(i) + 1.0 - log2(max(log2(dot(z, z)) * 0.5, 1e-4));
    float band = 1.0 - exp(-max(mu, 0.0) * 0.12);
    col = vec4(colorRamp(band, vec3(0.10, 0.025, 0.18), vec3(0.38, 0.05, 0.28),
                         vec3(0.78, 0.16, 0.24), vec3(1.0, 0.48, 0.20),
                         vec3(1.0, 0.85, 0.50)), 1.0);
})"; }
};
Viz* createViz() { return new V; }
