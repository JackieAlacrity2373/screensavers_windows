#include "fractal.h"
const char* g_vizName = "Burning Ship Zoom";
struct V : FractalViz {
    // Image y is flipped (ship upright) by negating imaginary part in the shader.
    V() { cx = -0.37; cy = 0.54; zoomOut = 3.7; zoomIn = 2.4; period = 16; }
    const char* body() override { return R"(
void main() {
    dvec2 p = center + (pos() - center) * double(max(1.0, res.y / res.x));
    dvec2 c = dvec2(p.x, -p.y), z = dvec2(0.0);
    int i = 0;
    for (; i < maxIter; i++) {
        z = abs(z);
        z = dvec2(z.x * z.x - z.y * z.y, 2.0 * z.x * z.y) + c;
        if (dot(z, z) > 4096.0) break;
    }
    if (i >= maxIter) { col = vec4(0.055, 0.015, 0.045, 1); return; }
    float mu = float(i) + 1.0 - log2(log2(float(dot(z, z))) * 0.5);
    float band = 1.0 - exp(-max(mu, 0.0) * 0.12);
    vec3 flame = colorRamp(band, vec3(0.25, 0.02, 0.10), vec3(0.63, 0.06, 0.10),
                           vec3(0.96, 0.26, 0.08), vec3(1.0, 0.60, 0.12),
                           vec3(1.0, 0.92, 0.58));
    vec3 sky = mix(vec3(0.025, 0.10, 0.35), vec3(0.10, 0.38, 0.7), uv.y);
    col = vec4(mix(sky, flame, smoothstep(5.0, 11.0, mu)), 1.0);
})"; }
};
Viz* createViz() { return new V; }
