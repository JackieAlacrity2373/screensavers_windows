#include "common.h"

const char* g_vizName = "Aurora Curtains";

struct Aurora : FragViz {
    const char* fragmentSource() override { return R"(#version 450 core
in vec2 uv;
out vec4 col;
uniform vec2 res;
uniform float time;

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}
float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash21(i), hash21(i + vec2(1, 0)), f.x),
               mix(hash21(i + vec2(0, 1)), hash21(i + vec2(1, 1)), f.x), f.y);
}
float curtain(vec2 p, float layer) {
    float drift = time * (0.022 + layer * 0.003);
    float x = p.x + layer * 2.7 + 0.11 * sin(p.y * 5.0 + drift + layer);
    float fold = x * 5.2 + 1.6 * sin(x * 2.6 + drift)
                 + 0.8 * sin(x * 5.1 - drift * 1.3);
    float lower = 0.22 + 0.045 * layer + 0.045 * sin(x * 2.3 + drift);
    float vertical = smoothstep(lower - 0.04, lower + 0.08, p.y)
                   * (1.0 - smoothstep(0.69 + layer * 0.04, 0.96, p.y));
    float folds = 0.36 + 0.64 * (0.5 + 0.5 * cos(fold * 1.9));
    float rays = 0.76 + 0.24 * (0.5 + 0.5 * sin(fold * 6.0 + drift * 2.0));
    float billow = 0.5 + 0.5 * noise(vec2(x * 1.7 + drift, p.y * 3.0));
    return vertical * folds * rays * billow;
}
void main() {
    vec2 p = vec2((uv.x - 0.5) * res.x / res.y, uv.y);
    vec3 sky = mix(vec3(0.035, 0.052, 0.095), vec3(0.008, 0.016, 0.045), uv.y);
    sky += vec3(0.025, 0.024, 0.055) * noise(p * 4.0);
    vec2 starGrid = vec2(res.x / res.y, 1.0) * uv * 180.0;
    vec2 cell = floor(starGrid);
    vec2 offset = fract(starGrid) - vec2(hash21(cell), hash21(cell + 17.0));
    float star = step(0.995, hash21(cell + 41.0)) * exp(-dot(offset, offset) * 70.0);
    sky += star * vec3(0.55, 0.65, 0.8);

    vec3 lower = vec3(0.10, 0.76, 0.48);
    vec3 upper = vec3(0.40, 0.29, 0.74);
    vec3 high = vec3(0.66, 0.27, 0.40);
    vec3 tint = mix(lower, upper, smoothstep(0.40, 0.77, uv.y));
    tint = mix(tint, high, 0.42 * smoothstep(0.72, 0.96, uv.y));
    float light = 0.0;
    for (int i = 0; i < 3; ++i) light += curtain(p, float(i)) * (0.55 - float(i) * 0.10);
    col = vec4(sky + tint * light, 1.0);
})"; }

    void setUniforms(double t, int w, int h) override {
        glUniform2f(glGetUniformLocation(prog, "res"), float(w), float(h));
        glUniform1f(glGetUniformLocation(prog, "time"), float(t));
    }

    void frame(double t, int w, int h) override {
        if (w > 0 && h > 0) FragViz::frame(t, w, h);
    }
};

Viz* createViz() { return new Aurora; }
