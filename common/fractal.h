#pragma once
#include "common.h"
#include <cmath>

// Shared GLSL for the 2D fractal visualizers. Provides pos() (double precision plane coordinate),
// colorRamp(), and uniforms. A visualizer appends `void main()`.
static const char* kFractalPrelude = R"(#version 450 core
in vec2 uv;
out vec4 col;
uniform vec2 res;
uniform float time;
uniform dvec2 center;
uniform double scale;
uniform int maxIter;
dvec2 pos() { return center + dvec2((uv.x - 0.5) * res.x / res.y, uv.y - 0.5) * scale; }
vec3 colorRamp(float t, vec3 a, vec3 b, vec3 c, vec3 d, vec3 e) {
    return mix(mix(mix(mix(a, b, smoothstep(0.0, 0.25, t)),
                       c, smoothstep(0.25, 0.5, t)),
                   d, smoothstep(0.5, 0.75, t)),
               e, smoothstep(0.75, 1.0, t));
}
)";

struct FractalViz : FragViz {
    std::string src;
    // Defaults: slow ping-pong zoom between zoomOut and zoomIn scales around (cx, cy).
    double cx = 0, cy = 0, zoomOut = 3.0, zoomIn = 1e-10, period = 150.0;
    int baseIter = 200;
    virtual const char* body() = 0;
    virtual void view(double t, double& x, double& y, double& s) {
        double k = 0.5 - 0.5 * std::cos(6.283185307 * t / period);
        x = cx; y = cy;
        s = std::exp(std::log(zoomOut) + (std::log(zoomIn) - std::log(zoomOut)) * k);
    }
    const char* fragmentSource() override {
        src = std::string(kFractalPrelude) + body();
        return src.c_str();
    }
    void setUniforms(double t, int w, int h) override {
        double x, y, s; view(t, x, y, s);
        glUniform2f(glGetUniformLocation(prog, "res"), (float)w, (float)h);
        glUniform1f(glGetUniformLocation(prog, "time"), (float)t);
        glUniform2d(glGetUniformLocation(prog, "center"), x, y);
        glUniform1d(glGetUniformLocation(prog, "scale"), s);
        int iters = baseIter + (int)(70.0 * std::max(0.0, std::log2(zoomOut / s)));
        glUniform1i(glGetUniformLocation(prog, "maxIter"), std::min(iters, 3000));
    }
};
