#include "common.h"
#include "pendulum_pool.h"
#include <algorithm>
#include <array>

const char* g_vizName = "Reactor Pendulums";

struct PendulumPoolViz : Viz {
    pendulumPool::World world;
    GLuint program = 0, vao = 0, surface = 0;
    double previous = -1, accumulated = 0;

    void init() override {
        static const char* fragment = R"(#version 450 core
in vec2 uv;
out vec4 col;
uniform vec2 res;
uniform sampler2D surface;
uniform vec2 pivots[3], joints[3], bobs[3];
uniform float time;

float lineDistance(vec2 p, vec2 a, vec2 b) {
    vec2 d = b - a;
    float t = clamp(dot(p - a, d) / max(dot(d, d), 0.000001), 0.0, 1.0);
    return length(p - (a + t * d));
}
float boxDistance(vec2 p, vec2 center, vec2 halfSize) {
    vec2 d = abs(p - center) - halfSize;
    return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0);
}
float wave(float x) {
    float u = clamp(x / 4.0 + 0.5, 0.0, 1.0);
    return texture(surface, vec2((u * 383.0 + 0.5) / 384.0, 0.5)).r;
}
void main() {
    float aspect = res.x / res.y;
    float fit = min(0.59, aspect / 2.25);
    vec2 p = (uv - 0.5) * vec2(aspect, 1.0) / fit + vec2(0.0, 0.62);
    float pixel = 1.0 / (res.y * fit);
    float level = 0.30 + wave(p.x);
    float underwater = 1.0 - smoothstep(level - pixel, level + pixel, p.y);
    float haze = exp(-dot((p - vec2(0.0, 0.52)) * vec2(1.0, 1.6),
                          (p - vec2(0.0, 0.52)) * vec2(1.0, 1.6)) * 2.0);
    vec3 sky = vec3(0.014, 0.021, 0.043) + haze * vec3(0.035, 0.038, 0.055);
    float support = min(boxDistance(p, vec2(-0.74, 0.60), vec2(0.018, 0.30)),
                        boxDistance(p, vec2(0.74, 0.60), vec2(0.018, 0.30)));
    support = min(support, boxDistance(p, vec2(0.0, 0.91), vec2(0.76, 0.018)));
    sky = mix(sky, vec3(0.11, 0.15, 0.19), 1.0 - smoothstep(0.0, pixel, support));
    float depth = max(level - p.y, 0.0);
    float slope = (wave(p.x + 0.012) - wave(p.x - 0.012)) / 0.024;
    vec3 deep = vec3(0.020, 0.065, 0.12);
    vec3 shallow = vec3(0.065, 0.24, 0.28);
    vec3 water = mix(deep, shallow, exp(-depth * 5.0));
    water += vec3(0.10, 0.23, 0.23) * exp(-depth * 10.0) * clamp(slope * 1.4, -0.25, 0.25);
    float glow = exp(-p.x * p.x * 2.8 - (p.y - 0.02) * (p.y - 0.02) * 11.0);
    water += vec3(0.025, 0.14, 0.40) * glow * (0.95 + 0.05 * sin(time * 0.5));
    for (int i = -3; i <= 3; ++i) {
        float x = float(i) * 0.085;
        vec2 d = abs(p - vec2(x, 0.025)) - vec2(0.012, 0.075);
        float bar = length(max(d, 0.0)) + min(max(d.x, d.y), 0.0);
        float halo = exp(-abs(p.x - x) * 20.0) * exp(-abs(p.y - 0.04) * 6.0);
        water += vec3(0.015, 0.09, 0.20) * halo;
        float barMask = 1.0 - smoothstep(0.0, pixel, bar);
        water = mix(water, vec3(0.20, 0.58, 0.78), barMask * 0.82);
    }
    float bed = 1.0 - smoothstep(-0.066 - pixel, -0.066 + pixel, p.y);
    water = mix(water, vec3(0.025, 0.045, 0.075), bed);
    vec3 color = mix(sky, water, underwater);
    float rim = exp(-abs(p.y - level) / max(0.0025, pixel * 1.2));
    color += rim * vec3(0.18, 0.50, 0.49);
    float rail = lineDistance(p, vec2(-0.56, 0.86), vec2(0.56, 0.86));
    color = mix(color, vec3(0.29, 0.34, 0.36),
                0.7 * (1.0 - smoothstep(0.002, 0.002 + pixel, rail)));
    const vec3 tint[3] = vec3[3](vec3(0.68, 0.72, 0.72),
                                  vec3(0.55, 0.75, 0.84),
                                  vec3(0.70, 0.69, 0.63));
    for (int i = 0; i < 3; ++i) {
        float mount = boxDistance(p, pivots[i] + vec2(0.0, 0.023), vec2(0.032, 0.028));
        float mountMask = 1.0 - smoothstep(0.0, pixel, mount);
        color = mix(color, vec3(0.16, 0.21, 0.24), mountMask);
        float indicator = length(p - (pivots[i] + vec2(0.015, 0.035)));
        color = mix(color, vec3(0.24, 0.75, 0.83), 1.0 - smoothstep(0.003, 0.003 + pixel, indicator));
        float rod = min(lineDistance(p, pivots[i], joints[i]), lineDistance(p, joints[i], bobs[i]));
        float line = 1.0 - smoothstep(0.0032, 0.0032 + pixel, rod);
        color = mix(color, mix(tint[i] * 0.62, water, underwater * 0.35), line);
        float pivot = length(p - pivots[i]);
        float joint = length(p - joints[i]);
        float bob = length(p - bobs[i]);
        float pivotMask = 1.0 - smoothstep(0.007, 0.007 + pixel, pivot);
        float jointMask = 1.0 - smoothstep(0.014, 0.014 + pixel, joint);
        float bobMask = 1.0 - smoothstep(0.022, 0.022 + pixel, bob);
        float probe = lineDistance(p, bobs[i], bobs[i] + vec2(0.0, 0.065));
        float probeMask = 1.0 - smoothstep(0.010, 0.010 + pixel, probe);
        color = mix(color, tint[i] * 0.7, pivotMask);
        color = mix(color, tint[i] * (0.65 + 0.35 * exp(-joint * joint * 1800.0)), jointMask);
        color = mix(color, mix(vec3(0.43, 0.51, 0.56), vec3(0.20, 0.46, 0.55), underwater * 0.55), probeMask);
        vec2 lightOffset = (p - bobs[i]) - vec2(-0.006, 0.008);
        float highlight = exp(-dot(lightOffset, lightOffset) * 6500.0);
        vec3 bobColor = tint[i] * (0.48 + 0.24 * max(0.0, 1.0 - bob / 0.022))
                      + vec3(0.6) * highlight;
        bobColor = mix(bobColor, bobColor * 0.60 + water * 0.4, underwater * 0.55);
        color = mix(color, bobColor, bobMask);
    }
    col = vec4(color, 1.0);
})";
        program = buildProgram(kFullscreenVS, fragment);
        glGenVertexArrays(1, &vao);
        glGenTextures(1, &surface);
        glBindTexture(GL_TEXTURE_2D, surface);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, pendulumPool::waterSize, 1, 0, GL_RED, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }

    void frame(double t, int w, int h) override {
        if (w <= 0 || h <= 0) return;
        if (previous < 0) previous = t;
        accumulated += std::clamp(t - previous, 0.0, 0.1);
        previous = t;
        while (accumulated >= pendulumPool::stepSeconds) {
            world.advance();
            accumulated -= pendulumPool::stepSeconds;
        }
        std::array<float, pendulumPool::waterSize> heights;
        for (size_t i = 0; i < heights.size(); ++i) heights[i] = float(world.water.height[i]);
        float pivots[6], joints[6], bobs[6];
        for (size_t i = 0; i < world.pendulums.size(); ++i) {
            const auto& p = world.pendulums[i];
            auto first = pendulumPool::firstBob(p.pivotX, p.state);
            auto second = pendulumPool::secondBob(p.pivotX, p.state);
            pivots[2 * i] = float(p.pivotX); pivots[2 * i + 1] = float(pendulumPool::pivotY);
            joints[2 * i] = float(first.x); joints[2 * i + 1] = float(first.y);
            bobs[2 * i] = float(second.x); bobs[2 * i + 1] = float(second.y);
        }
        glViewport(0, 0, w, h);
        glBindVertexArray(vao);
        glUseProgram(program);
        glUniform2f(glGetUniformLocation(program, "res"), float(w), float(h));
        glUniform1f(glGetUniformLocation(program, "time"), float(t));
        glUniform2fv(glGetUniformLocation(program, "pivots"), 3, pivots);
        glUniform2fv(glGetUniformLocation(program, "joints"), 3, joints);
        glUniform2fv(glGetUniformLocation(program, "bobs"), 3, bobs);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, surface);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, pendulumPool::waterSize, 1, GL_RED, GL_FLOAT, heights.data());
        glUniform1i(glGetUniformLocation(program, "surface"), 0);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
};

Viz* createViz() { return new PendulumPoolViz; }
