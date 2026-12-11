#include "common.h"
#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

const char* g_vizName = "Gravitational Dance";

namespace {
constexpr int starCount = 12000;
constexpr float pi = 3.14159265358979323846f;
constexpr float orbitRadius = 0.40f;
constexpr float orbitSpeed = 0.38f;
// Equal masses at the vertices of a rotating equilateral triangle.
constexpr float gravity = 1.73205080757f * orbitRadius * orbitRadius * orbitRadius * orbitSpeed * orbitSpeed;
constexpr float softening = 0.05f;

struct Star {
    float x, y, vx, vy;
    float age, life, color, size;
};
}

struct GravitationalDance : Viz {
    GLuint compute = 0, background = 0, stars = 0, vao = 0, buffer = 0;
    double previousTime = -1.0, simulationTime = 0.0;

    void init() override {
        static const char* step = R"(#version 450 core
layout(local_size_x = 256) in;
struct Star { vec4 state; vec4 meta; };
layout(std430, binding = 0) buffer Stars { Star star[]; };
uniform float dt, time;
uniform int count;
const float pi = 3.14159265359;
const float orbitRadius = 0.40, orbitSpeed = 0.38;
const float gravity = 1.73205080757 * orbitRadius * orbitRadius * orbitRadius * orbitSpeed * orbitSpeed;
const float softening = 0.05;
float hash(float n) { return fract(sin(n * 127.1 + 19.19) * 43758.5453); }
vec2 acceleration(vec2 delta) {
    float r2 = dot(delta, delta) + softening * softening;
    return gravity * delta / (r2 * sqrt(r2));
}
vec2 clusterCenter(int index, float t) {
    float angle = orbitSpeed * t + float(index) * (2.0 * pi / 3.0);
    return orbitRadius * vec2(cos(angle), sin(angle));
}
void main() {
    uint id = gl_GlobalInvocationID.x;
    if (id >= uint(count)) return;
    Star s = star[id];
    vec2 pos = s.state.xy, vel = s.state.zw;
    vec2 force = vec2(0.0);
    for (int i = 0; i < 3; ++i) force += acceleration(clusterCenter(i, time) - pos);
    vel += force * dt;
    pos += vel * dt;
    s.meta.x += dt;
    if (dot(pos, pos) > 4.0 || s.meta.x > s.meta.y) {
        float seed = float(id) + floor(time * 10.0) * 71.0;
        int group = int(id % 3u);
        vec2 center = clusterCenter(group, time);
        float spin = group == 1 ? -1.0 : (group == 2 ? 0.85 : 1.0);
        float angle = 2.0 * pi * hash(seed + 2.0);
        float r = 0.012 + 0.30 * sqrt(hash(seed + 3.0));
        vec2 radial = vec2(cos(angle), sin(angle));
        float speed = sqrt(gravity * r * r / pow(r * r + softening * softening, 1.5));
        pos = center + r * radial;
        vel = orbitSpeed * vec2(-center.y, center.x) + spin * speed * vec2(-radial.y, radial.x);
        s.meta.x = 0.0;
    }
    s.state = vec4(pos, vel);
    star[id] = s;
})";
        static const char* sky = R"(#version 450 core
in vec2 uv; out vec4 col;
uniform vec2 res; uniform float time;
float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}
float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash21(i), hash21(i + vec2(1, 0)), f.x),
               mix(hash21(i + vec2(0, 1)), hash21(i + vec2(1, 1)), f.x), f.y);
}
void main() {
    vec2 p = (uv - 0.5) * vec2(res.x / res.y, 1.0);
    float cloud = noise(p * 3.0) * 0.65 + noise(p * 7.0 + 5.0) * 0.35;
    vec3 color = vec3(0.022, 0.029, 0.064) + cloud * vec3(0.060, 0.043, 0.095);
    float glow = 0.0;
    for (int i = 0; i < 3; ++i) {
        float angle = 0.38 * time + float(i) * 2.09439510239;
        vec2 center = 0.24 * vec2(cos(angle), sin(angle));
        vec2 d = (p - center) * vec2(3.2, 4.5);
        glow += exp(-dot(d, d));
    }
    color += glow * (0.4 + cloud) * vec3(0.055, 0.028, 0.070);
    vec2 grid = uv * vec2(res.x / res.y, 1.0) * 160.0;
    vec2 cell = floor(grid);
    vec2 d = fract(grid) - vec2(hash21(cell), hash21(cell + 5.0));
    float star = step(0.994, hash21(cell + 23.0)) * exp(-dot(d, d) * 70.0);
    col = vec4(color + star * vec3(0.28, 0.32, 0.45), 1.0);
})";
        static const char* vertex = R"(#version 450 core
struct Star { vec4 state; vec4 meta; };
layout(std430, binding = 0) readonly buffer Stars { Star star[]; };
uniform vec2 res;
out float tint;
out float brightness;
void main() {
    Star s = star[gl_VertexID];
    vec2 p = s.state.xy * 1.20;
    p.x /= res.x / res.y;
    gl_Position = vec4(p, 0.0, 1.0);
    gl_PointSize = (2.1 + 2.5 * s.meta.w) * clamp(res.y / 720.0, 0.6, 1.8);
    tint = s.meta.z;
    brightness = 0.40 + 0.30 * s.meta.w;
})";
        static const char* fragment = R"(#version 450 core
in float tint; in float brightness; out vec4 col;
void main() {
    float r = length(gl_PointCoord * 2.0 - 1.0);
    if (r > 1.0) discard;
    vec3 red = vec3(1.0, 0.35, 0.18);
    vec3 cream = vec3(1.0, 0.83, 0.62);
    vec3 blue = vec3(0.54, 0.70, 1.0);
    vec3 color = mix(mix(red, cream, smoothstep(0.0, 0.5, tint)),
                     blue, smoothstep(0.5, 1.0, tint));
    float glow = exp(-r * r * 5.0) + 0.7 * exp(-r * r * 28.0);
    col = vec4(color * brightness * glow, 1.0);
})";
        compute = buildCompute(step);
        background = buildProgram(kFullscreenVS, sky);
        stars = buildProgram(vertex, fragment);
        std::mt19937 random(9471);
        std::uniform_real_distribution<float> unit(0.0f, 1.0f);
        std::vector<Star> data(starCount);
        for (int i = 0; i < starCount; ++i) {
            int group = i % 3;
            float centerAngle = 2.0f * pi * group / 3.0f;
            float centerX = orbitRadius * std::cos(centerAngle);
            float centerY = orbitRadius * std::sin(centerAngle);
            float spin = group == 1 ? -1.0f : (group == 2 ? 0.85f : 1.0f);
            float angle = 2.0f * pi * unit(random);
            float r = 0.012f + 0.30f * std::sqrt(unit(random));
            float c = std::cos(angle), s = std::sin(angle);
            float v = std::sqrt(gravity * r * r / std::pow(r * r + softening * softening, 1.5f));
            float life = 35.0f + 45.0f * unit(random);
            float color = unit(random);
            data[i] = {centerX + r * c, centerY + r * s,
                       -orbitSpeed * centerY - spin * v * s, orbitSpeed * centerX + spin * v * c,
                       unit(random) * life, life, color, 0.4f + 0.6f * color};
        }
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &buffer);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, buffer);
        glBufferData(GL_SHADER_STORAGE_BUFFER, data.size() * sizeof(Star), data.data(), GL_DYNAMIC_COPY);
    }

    void frame(double t, int w, int h) override {
        if (w <= 0 || h <= 0) return;
        if (previousTime < 0.0) previousTime = t;
        double dt = std::clamp(t - previousTime, 0.0, 0.1) * 0.45;
        previousTime = t;
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, buffer);
        if (dt > 0.0) {
            int steps = std::max(1, int(std::ceil(dt / 0.01)));
            float step = float(dt / steps);
            glUseProgram(compute);
            glUniform1i(glGetUniformLocation(compute, "count"), starCount);
            glUniform1f(glGetUniformLocation(compute, "dt"), step);
            for (int i = 0; i < steps; ++i) {
                simulationTime += step;
                glUniform1f(glGetUniformLocation(compute, "time"), float(simulationTime));
                glDispatchCompute((starCount + 255) / 256, 1, 1);
                glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            }
        }
        glViewport(0, 0, w, h);
        glBindVertexArray(vao);
        glUseProgram(background);
        glUniform2f(glGetUniformLocation(background, "res"), float(w), float(h));
        glUniform1f(glGetUniformLocation(background, "time"), float(simulationTime));
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glUseProgram(stars);
        glUniform2f(glGetUniformLocation(stars, "res"), float(w), float(h));
        glEnable(GL_PROGRAM_POINT_SIZE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        glDrawArrays(GL_POINTS, 0, starCount);
        glDisable(GL_BLEND);
        glDisable(GL_PROGRAM_POINT_SIZE);
    }
};

Viz* createViz() { return new GravitationalDance; }
