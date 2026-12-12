#include "filtered_fractal.h"
const char* g_vizName = "Multibrot Morph";
struct V : FilteredFractal<FractalViz> {
    V() { cx = -0.2; cy = 0; zoomOut = 3.2; zoomIn = 3.2; baseIter = 150; }
    void view(double, double& x, double& y, double& s) override { x = 0; y = 0; s = 3.0; }
    const char* body() override { return R"(
vec2 cpow(vec2 z, float p) {
    float r = length(z);
    if (r < 1e-12) return vec2(0);
    float th = atan(z.y, z.x);
    return pow(r, p) * vec2(cos(p * th), sin(p * th));
}
void main() {
    vec2 c = vec2(pos());
    float p = 3.5 + 1.5 * sin(time * 0.08);  // exponent glides between 2 and 5
    vec2 z = vec2(0);
    int i = 0;
    for (; i < 96; i++) {
        z = cpow(z, p) + c;
        if (dot(z, z) > 256.0) break;
    }
    if (i >= 96) { col = vec4(0.025, 0.04, 0.12, 1); return; }
    float mu = float(i) + 1.0 - log2(max(log2(dot(z, z)) * 0.5, 1e-4));
    float band = 1.0 - exp(-max(mu, 0.0) * 0.20);
    col = vec4(colorRamp(band, vec3(0.035, 0.035, 0.17), vec3(0.16, 0.14, 0.48),
                         vec3(0.20, 0.53, 0.69), vec3(0.38, 0.80, 0.65),
                         vec3(0.95, 0.86, 0.52)), 1.0);
})"; }
};
Viz* createViz() { return new V; }
