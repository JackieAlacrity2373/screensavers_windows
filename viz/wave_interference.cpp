#include "common.h"

const char* g_vizName = "Wave Interference";

struct WaveInterference : FragViz {
    const char* fragmentSource() override { return R"(#version 450 core
in vec2 uv;
out vec4 col;
uniform vec2 res;
uniform float time;

float ripple(vec2 p, vec2 source, float phase) {
    float r = length(p - source);
    float amplitude = exp(-0.65 * r) / sqrt(1.0 + 2.0 * r);
    return amplitude * sin(6.2831853 * (r / 0.20 - time * 0.12) + phase);
}

void main() {
    vec2 p = (uv - 0.5) * res / min(res.x, res.y);
    vec2 a = vec2(-0.30 + 0.035 * sin(time * 0.030),
                  0.06 + 0.035 * cos(time * 0.024));
    vec2 b = vec2(0.30 + 0.035 * cos(time * 0.025),
                  0.06 + 0.035 * sin(time * 0.029));
    vec2 c = vec2(0.035 * sin(time * 0.022),
                  -0.27 + 0.025 * cos(time * 0.026));
    float height = (ripple(p, a, 0.0) + ripple(p, b, 0.7)
                  + ripple(p, c, 1.4)) / 3.0;
    float value = clamp(0.5 + 0.75 * height, 0.0, 1.0);
    vec3 deep = vec3(0.018, 0.045, 0.11);
    vec3 teal = vec3(0.055, 0.34, 0.38);
    vec3 light = vec3(0.62, 0.84, 0.78);
    vec3 color = mix(deep, teal, smoothstep(0.13, 0.68, value));
    color = mix(color, light, 0.72 * smoothstep(0.62, 0.95, value));
    col = vec4(color, 1.0);
})"; }

    void setUniforms(double t, int w, int h) override {
        glUniform2f(glGetUniformLocation(prog, "res"), float(w), float(h));
        glUniform1f(glGetUniformLocation(prog, "time"), float(t));
    }

    void frame(double t, int w, int h) override {
        if (w > 0 && h > 0) FragViz::frame(t, w, h);
    }
};

Viz* createViz() { return new WaveInterference; }
