#include "common.h"
#include "prime_spiral.h"
#include <algorithm>
#include <cstddef>
#include <vector>

const char* g_vizName = "Prime Spirals";

struct PrimeSpirals : Viz {
    GLuint background = 0, stars = 0, vao = 0, buffer = 0;
    GLsizei count = 0;

    void init() override {
        static const char* sky = R"(#version 450 core
in vec2 uv; out vec4 col;
uniform vec2 res; uniform float time;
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
void main() {
    vec2 p = (uv - 0.5) * res / max(res.x, res.y);
    float cloud = noise(p * 4.0 + vec2(time * 0.001, 0.0)) * 0.7
                + noise(p * 9.0 + 8.0) * 0.3;
    float center = exp(-dot(p, p) * 8.0);
    vec3 color = vec3(0.012, 0.018, 0.038)
               + cloud * vec3(0.022, 0.025, 0.050)
               + center * vec3(0.024, 0.018, 0.038);
    col = vec4(color, 1.0);
})";
        static const char* vertex = R"(#version 450 core
layout(location=0) in vec2 position;
layout(location=1) in float residue;
uniform vec2 res;
uniform float radius, time;
out float tint;
out float brightness;
void main() {
    float angle = time * 0.006;
    float c = cos(angle), s = sin(angle);
    vec2 p = vec2(c * position.x - s * position.y,
                  s * position.x + c * position.y);
    p *= 0.9 / radius * max(res.x, res.y) / res;
    gl_Position = vec4(p, 0.0, 1.0);
    float distant = smoothstep(10.0, 13.8, log(radius));
    gl_PointSize = clamp(res.y / 720.0, 0.7, 1.7) * mix(5.5, 3.2, distant);
    tint = residue;
    brightness = mix(1.0, mix(0.12, 1.0, smoothstep(0.0, 0.20, length(position) / radius)), distant);
})";
        static const char* fragment = R"(#version 450 core
in float tint; in float brightness; out vec4 col;
void main() {
    float r = length(gl_PointCoord * 2.0 - 1.0);
    if (r > 1.0) discard;
    vec3 palette = 0.57 + 0.32 * cos(6.2831853 * (tint + vec3(0.02, 0.35, 0.67)));
    float glow = 0.42 * exp(-r * r * 4.5) + 0.33 * exp(-r * r * 24.0);
    col = vec4(palette * glow * brightness, 1.0);
})";
        background = buildProgram(kFullscreenVS, sky);
        stars = buildProgram(vertex, fragment);
        std::vector<primeSpiral::Point> points = primeSpiral::makePoints(primeSpiral::limit);
        count = static_cast<GLsizei>(points.size());
        glGenVertexArrays(1, &vao);
        glBindVertexArray(vao);
        glGenBuffers(1, &buffer);
        glBindBuffer(GL_ARRAY_BUFFER, buffer);
        glBufferData(GL_ARRAY_BUFFER, points.size() * sizeof(points[0]), points.data(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(points[0]),
                              (void*)offsetof(primeSpiral::Point, x));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 1, GL_FLOAT, GL_FALSE, sizeof(points[0]),
                              (void*)offsetof(primeSpiral::Point, residue));
    }

    void frame(double t, int w, int h) override {
        if (w <= 0 || h <= 0) return;
        glViewport(0, 0, w, h);
        glBindVertexArray(vao);
        glUseProgram(background);
        glUniform2f(glGetUniformLocation(background, "res"), float(w), float(h));
        glUniform1f(glGetUniformLocation(background, "time"), float(t));
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glUseProgram(stars);
        glUniform2f(glGetUniformLocation(stars, "res"), float(w), float(h));
        glUniform1f(glGetUniformLocation(stars, "time"), float(t));
        glUniform1f(glGetUniformLocation(stars, "radius"), float(primeSpiral::radius(t)));
        glEnable(GL_PROGRAM_POINT_SIZE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        glDrawArrays(GL_POINTS, 0, count);
        glDisable(GL_BLEND);
        glDisable(GL_PROGRAM_POINT_SIZE);
    }
};

Viz* createViz() { return new PrimeSpirals; }
