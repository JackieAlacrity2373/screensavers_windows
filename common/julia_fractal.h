#pragma once
#include "fractal.h"

struct JuliaFractal : FractalViz {
    JuliaFractal() { zoomOut = 3.2; zoomIn = 1.6; period = 120; baseIter = 300; cx = 0; cy = 0; }
    virtual double parameterTime(double t) const { return t; }
    virtual bool detailedColors() const { return false; }
    void setUniforms(double t, int w, int h) override {
        FractalViz::setUniforms(t, w, h);
        glUniform1f(glGetUniformLocation(prog, "juliaTime"), float(parameterTime(t)));
        glUniform1i(glGetUniformLocation(prog, "detailedColors"), detailedColors());
    }
    const char* body() override { return R"(
uniform float juliaTime;
uniform bool detailedColors;
vec3 soften(vec3 color) {
    float gray = dot(color, vec3(0.2126, 0.7152, 0.0722));
    return mix(color, vec3(gray), 0.5) * (0.9 / (1.0 + 0.75 * gray));
}
void main() {
    dvec2 z = pos();
    // c wanders along a loop just outside the Mandelbrot set boundary region
    float a = juliaTime * 0.055;
    dvec2 c = dvec2(0.7885 * cos(a), 0.7885 * sin(a));
    float orbit = 10.0;
    int i = 0;
    for (; i < maxIter; i++) {
        z = dvec2(z.x * z.x - z.y * z.y, 2.0 * z.x * z.y) + c;
        orbit = min(orbit, float(length(z)));
        if (dot(z, z) > 256.0) break;
    }
    if (i >= maxIter) {
        col = vec4(soften(mix(vec3(0.035, 0.015, 0.10), vec3(0.20, 0.04, 0.22), exp(-3.0 * orbit))), 1.0);
        return;
    }
    float mu = float(i) + 1.0 - log2(log2(float(dot(z, z))) * 0.5);
    float band = detailedColors
        ? 0.5 - 0.5 * cos(2.4 * log(1.0 + max(mu, 0.0)))
        : 1.0 - exp(-max(mu, 0.0) * 0.16);
    col = vec4(soften(colorRamp(band, vec3(0.06, 0.025, 0.16), vec3(0.29, 0.08, 0.44),
                         vec3(0.74, 0.18, 0.46), vec3(1.0, 0.53, 0.34),
                         vec3(1.0, 0.88, 0.62))), 1.0);
})"; }
};
