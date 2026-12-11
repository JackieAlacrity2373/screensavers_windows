#include "common.h"
#include "three_body.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <vector>

const char* g_vizName = "Three Body";

namespace {
struct TrailVertex { float x, y, age; };
constexpr size_t trailLength = 400;
constexpr int sampleSteps = 20;
constexpr float colors[3][3] = {
    {0.49f, 0.69f, 1.0f}, {1.0f, 0.78f, 0.50f}, {1.0f, 0.39f, 0.25f}
};
}

struct ThreeBodyViz : Viz {
    threeBody::System bodies = threeBody::initialSystem();
    std::deque<std::array<threeBody::Vec2, 3>> trail;
    GLuint background = 0, lines = 0, lights = 0, vao = 0, buffer = 0;
    double previousTime = -1.0, accumulator = 0.0, cameraRadius = 4.0;
    int sinceSample = 0;

    void remember() {
        trail.push_back({bodies[0].position, bodies[1].position, bodies[2].position});
        if (trail.size() > trailLength) trail.pop_front();
    }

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
    vec2 p = (uv - 0.5) * res / min(res.x, res.y);
    float cloud = 0.7 * noise(p * 2.4 + vec2(time * 0.001, 0.0))
                + 0.3 * noise(p * 6.0 + 8.0);
    vec3 color = vec3(0.014, 0.019, 0.040) + cloud * vec3(0.031, 0.025, 0.060);
    vec2 grid = p * 150.0;
    vec2 cell = floor(grid);
    vec2 d = fract(grid) - vec2(hash21(cell), hash21(cell + 5.0));
    float star = step(0.994, hash21(cell + 23.0)) * exp(-dot(d, d) * 70.0);
    col = vec4(color + star * vec3(0.18, 0.20, 0.28), 1.0);
})";
        static const char* lineVertex = R"(#version 450 core
layout(location=0) in vec2 position;
layout(location=1) in float age;
uniform vec2 res; uniform float radius;
out float opacity;
void main() {
    vec2 p = position / radius * min(res.x, res.y) / res;
    gl_Position = vec4(p, 0.0, 1.0);
    opacity = age * age;
})";
        static const char* lineFragment = R"(#version 450 core
in float opacity; uniform vec3 tint; out vec4 col;
void main() { col = vec4(tint * opacity * 0.42, 1.0); }
)";
        static const char* lightVertex = R"(#version 450 core
uniform vec2 position, res;
uniform float radius, size;
void main() {
    vec2 p = position / radius * min(res.x, res.y) / res;
    gl_Position = vec4(p, 0.0, 1.0);
    gl_PointSize = size * clamp(min(res.x, res.y) / 720.0, 0.5, 2.0);
})";
        static const char* lightFragment = R"(#version 450 core
uniform vec3 tint; out vec4 col;
void main() {
    float r = length(gl_PointCoord * 2.0 - 1.0);
    if (r > 1.0) discard;
    float halo = 0.22 * exp(-r * r * 6.0);
    float core = 0.65 * exp(-r * r * 65.0);
    col = vec4(tint * halo + mix(tint, vec3(1.0), 0.55) * core, 1.0);
})";
        background = buildProgram(kFullscreenVS, sky);
        lines = buildProgram(lineVertex, lineFragment);
        lights = buildProgram(lightVertex, lightFragment);
        glGenVertexArrays(1, &vao);
        glBindVertexArray(vao);
        glGenBuffers(1, &buffer);
        glBindBuffer(GL_ARRAY_BUFFER, buffer);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(TrailVertex), (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 1, GL_FLOAT, GL_FALSE, sizeof(TrailVertex), (void*)(2 * sizeof(float)));
        remember();
    }

    void frame(double t, int w, int h) override {
        if (w <= 0 || h <= 0) return;
        if (previousTime < 0.0) previousTime = t;
        double dt = std::clamp(t - previousTime, 0.0, 0.1);
        previousTime = t;
        accumulator += dt * threeBody::speed;
        while (accumulator >= threeBody::stepSeconds) {
            threeBody::advance(bodies, threeBody::stepSeconds);
            accumulator -= threeBody::stepSeconds;
            if (++sinceSample == sampleSteps) {
                remember();
                sinceSample = 0;
            }
        }
        double desiredRadius = 3.0;
        for (const auto& body : bodies)
            desiredRadius = std::max(desiredRadius, std::hypot(body.position.x, body.position.y) * 1.35 + 0.35);
        cameraRadius += (desiredRadius - cameraRadius) * (1.0 - std::exp(-dt * 0.8));

        glViewport(0, 0, w, h);
        glBindVertexArray(vao);
        glUseProgram(background);
        glUniform2f(glGetUniformLocation(background, "res"), float(w), float(h));
        glUniform1f(glGetUniformLocation(background, "time"), float(t));
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        glUseProgram(lines);
        glUniform2f(glGetUniformLocation(lines, "res"), float(w), float(h));
        glUniform1f(glGetUniformLocation(lines, "radius"), float(cameraRadius));
        glBindBuffer(GL_ARRAY_BUFFER, buffer);
        std::vector<TrailVertex> vertices;
        vertices.reserve(trail.size() + 1);
        for (int i = 0; i < 3; ++i) {
            vertices.clear();
            for (size_t j = 0; j < trail.size(); ++j) {
                const auto& p = trail[j][i];
                vertices.push_back({float(p.x), float(p.y), 1.0f - float(trail.size() - 1 - j) / float(trailLength)});
            }
            const auto& p = bodies[i].position;
            vertices.push_back({float(p.x), float(p.y), 1.0f});
            glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(TrailVertex), vertices.data(), GL_STREAM_DRAW);
            glUniform3fv(glGetUniformLocation(lines, "tint"), 1, colors[i]);
            glDrawArrays(GL_LINE_STRIP, 0, static_cast<GLsizei>(vertices.size()));
        }
        glUseProgram(lights);
        glUniform2f(glGetUniformLocation(lights, "res"), float(w), float(h));
        glUniform1f(glGetUniformLocation(lights, "radius"), float(cameraRadius));
        glEnable(GL_PROGRAM_POINT_SIZE);
        for (int i = 0; i < 3; ++i) {
            glUniform2f(glGetUniformLocation(lights, "position"), float(bodies[i].position.x), float(bodies[i].position.y));
            glUniform1f(glGetUniformLocation(lights, "size"), 42.0f + 12.0f * std::sqrt(float(bodies[i].mass)));
            glUniform3fv(glGetUniformLocation(lights, "tint"), 1, colors[i]);
            glDrawArrays(GL_POINTS, 0, 1);
        }
        glDisable(GL_PROGRAM_POINT_SIZE);
        glDisable(GL_BLEND);
    }
};

Viz* createViz() { return new ThreeBodyViz; }
