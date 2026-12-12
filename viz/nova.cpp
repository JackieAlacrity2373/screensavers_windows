#include "filtered_fractal.h"
const char* g_vizName = "Nova Newton Fractal";
struct V : FilteredFractal<FractalViz> {
    V() { baseIter = 60; }
    void view(double t, double& x, double& y, double& s) override { x = 0; y = 0; s = 3.2 + 1.4 * std::sin(t * 0.07); }
    const char* body() override { return R"(
vec2 cmul(vec2 a, vec2 b) { return vec2(a.x * b.x - a.y * b.y, a.x * b.y + a.y * b.x); }
vec2 cdiv(vec2 a, vec2 b) { return cmul(a, vec2(b.x, -b.y)) / max(dot(b, b), 1e-12); }
void main() {
    vec2 z = vec2(pos());
    // Nova: z <- z - a * (z^3 - 1) / (3 z^2) + c, with a relaxation factor that orbits
    vec2 a = vec2(1.0 + 0.35 * cos(time * 0.13), 0.35 * sin(time * 0.17));
    int i = 0; vec2 prev;
    for (; i < 70; i++) {
        vec2 z2 = cmul(z, z), z3 = cmul(z2, z);
        prev = z;
        z = z - cmul(a, cdiv(z3 - vec2(1, 0), 3.0 * z2));
        if (dot(z - prev, z - prev) < 1e-10) break;
    }
    float ang = atan(z.y, z.x);                       // which root we converged to
    float hue = ang / 6.28318 + 0.5;
    float shade = exp(-float(i) * 0.055);
    int root = min(int(floor(hue * 3.0)), 2);
    vec3 tint;
    if (root == 0) {
        tint = colorRamp(shade, vec3(0.08, 0.02, 0.16), vec3(0.30, 0.05, 0.35),
                         vec3(0.68, 0.12, 0.43), vec3(0.95, 0.37, 0.38), vec3(1.0, 0.70, 0.53));
    } else if (root == 1) {
        tint = colorRamp(shade, vec3(0.02, 0.05, 0.18), vec3(0.05, 0.20, 0.44),
                         vec3(0.07, 0.48, 0.62), vec3(0.25, 0.76, 0.73), vec3(0.70, 0.95, 0.82));
    } else {
        tint = colorRamp(shade, vec3(0.14, 0.03, 0.12), vec3(0.43, 0.10, 0.20),
                         vec3(0.78, 0.28, 0.20), vec3(0.95, 0.59, 0.25), vec3(1.0, 0.88, 0.55));
    }
    col = vec4(tint, 1.0);
})"; }
};
Viz* createViz() { return new V; }
