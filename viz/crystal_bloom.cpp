#include "common.h"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <random>
#include <vector>

const char* g_vizName = "Crystal Bloom";

namespace {
constexpr float pi = 3.14159265358979323846f;
constexpr double generationInterval = 26.0;

struct Branch {
    float x0, y0, x1, y1;
    float birth, duration, flake, scale;
    float positionX, positionY, pad0, pad1;
};
static_assert(sizeof(Branch) == 12 * sizeof(float), "Branch must match the shader's three vec4s");

uint32_t placementSeed() {
    LARGE_INTEGER ticks;
    if (!QueryPerformanceCounter(&ticks)) {
        const char* message = "Could not initialize crystal positions.";
        OutputDebugStringA(message);
        if (!std::getenv("VIZ_NO_DIALOG")) MessageBoxA(nullptr, message, g_vizName, MB_OK | MB_ICONERROR);
        ExitProcess(1);
    }
    static uint64_t sequence = 0;
    uint64_t seed = uint64_t(ticks.QuadPart) ^ (++sequence * 0x9e3779b97f4a7c15ULL);
    return uint32_t(seed ^ (seed >> 32));
}

void growBranch(std::vector<Branch>& branches, std::mt19937& random,
                float x, float y, float angle, float length, float birth, int level) {
    float endX = x + length * std::cos(angle);
    float endY = y + length * std::sin(angle);
    float duration = length * 42.0f;
    branches.push_back({x, y, endX, endY, birth, duration, 0, 0, 0, 0, 0, 0});
    if (level == 2) return;
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    for (int i = 0; i < 3; ++i) {
        float fraction = 0.34f + 0.21f * i;
        float childLength = length * (0.32f + 0.08f * unit(random));
        float spread = 0.85f + 0.12f * unit(random);
        for (int sign : {-1, 1}) {
            growBranch(branches, random,
                       x + (endX - x) * fraction, y + (endY - y) * fraction,
                       angle + sign * spread, childLength, birth + duration * fraction, level + 1);
        }
    }
}

std::vector<Branch> makeBloom(uint32_t generation, uint32_t seed) {
    std::vector<Branch> result;
    std::mt19937 random(generation + 314159u);
    std::seed_seq positionSeed{seed, generation};
    std::mt19937 positionRandom(positionSeed);
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    struct Position { float x, y; };
    std::vector<Position> positions;
    bool snow = (generation / 2) % 2 == 1;
    int flakes = snow ? 3 : 1;
    const int symmetries[] = {4, 6, 8};
    for (int flake = 0; flake < flakes; ++flake) {
        Position position = {0.5f, 0.5f};
        if (snow) {
            for (int attempt = 0; attempt < 32; ++attempt) {
                position = {unit(positionRandom), unit(positionRandom)};
                bool separated = true;
                for (const Position& other : positions) {
                    float dx = position.x - other.x, dy = position.y - other.y;
                    if (dx * dx + dy * dy < 0.09f) { separated = false; break; }
                }
                if (separated) break;
            }
            positions.push_back(position);
        }
        std::vector<Branch> arm;
        growBranch(arm, random, 0, 0, 0, 0.34f, 0, 0);
        int symmetry = symmetries[(generation + 1 + flake) % 3];
        for (int i = 0; i < symmetry; ++i) {
            float angle = 2.0f * pi * i / symmetry;
            float c = std::cos(angle), s = std::sin(angle);
            for (const Branch& b : arm) {
                result.push_back({c * b.x0 - s * b.y0, s * b.x0 + c * b.y0,
                                  c * b.x1 - s * b.y1, s * b.x1 + c * b.y1,
                                  b.birth + (snow ? 1.5f * flake : 0), b.duration,
                                  snow ? float(flake) : -1.0f, snow ? 0.43f : 1.0f,
                                  position.x, position.y, 0, 0});
            }
        }
    }
    return result;
}
}

struct CrystalBloom : Viz {
    GLuint background = 0, branches = 0, vao = 0, buffers[2] = {};
    int counts[2] = {};
    int64_t generation = -1;
    uint32_t seed = placementSeed();

    void init() override {
        static const char* sky = R"(#version 450 core
in vec2 uv; out vec4 col;
uniform vec2 res; uniform float time;
float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}
void main() {
    vec2 p = (uv - 0.5) * vec2(res.x / res.y, 1.0);
    float haze = exp(-dot(p, p) * 5.0);
    vec3 bg = mix(vec3(0.015, 0.028, 0.063), vec3(0.045, 0.075, 0.13), haze);
    vec2 grid = uv * vec2(res.x / res.y, 1.0) * 100.0;
    vec2 cell = floor(grid);
    vec2 d = fract(grid) - vec2(hash21(cell), hash21(cell + 9.0));
    float fleck = step(0.992, hash21(cell + 31.0)) * exp(-dot(d, d) * 55.0);
    fleck *= 0.55 + 0.25 * sin(time * 0.6 + hash21(cell) * 6.28);
    col = vec4(bg + fleck * vec3(0.22, 0.38, 0.48), 1.0);
})";
        static const char* vertex = R"(#version 450 core
struct Branch { vec4 line; vec4 growth; vec4 position; };
layout(std430, binding = 0) readonly buffer Branches { Branch branch[]; };
uniform vec2 res;
uniform float elapsed;
out float across;
out float age;
void main() {
    const vec2 corner[6] = vec2[6](vec2(0,-1), vec2(1,-1), vec2(0,1),
                                   vec2(0,1), vec2(1,-1), vec2(1,1));
    Branch b = branch[gl_InstanceID];
    float progress = clamp((elapsed - b.growth.x) / b.growth.y, 0.0, 1.0);
    if (progress <= 0.0) { gl_Position = vec4(2, 2, 0, 1); return; }
    vec2 direction = normalize(b.line.zw - b.line.xy);
    vec2 normal = vec2(-direction.y, direction.x);
    vec2 v = corner[gl_VertexID];
    float aspect = res.x / res.y;
    float fit = min(1.0, aspect);
    vec2 p = mix(b.line.xy, b.line.zw, v.x * progress) * (b.growth.w * fit);
    p += normal * v.y * (mix(4.0, 6.0, b.growth.w) / res.y);
    if (b.growth.z >= 0.0) {
        float margin = 0.23 * fit + 6.0 / res.y;
        float drift = min(0.093, max(0.0, 1.0 - 2.0 * margin));
        float xRange = max(0.0, 0.5 * aspect - margin);
        float yRange = max(0.0, 0.5 - margin - 0.5 * drift);
        p += (b.position.xy * 2.0 - 1.0) * vec2(xRange, yRange);
        p.y += drift * 0.5 - min(0.003 * elapsed, drift);
    }
    gl_Position = vec4(p * vec2(2.0 * res.y / res.x, 2.0), 0.0, 1.0);
    across = v.y;
    age = max(0.0, elapsed - b.growth.x);
})";
        static const char* fragment = R"(#version 450 core
in float across; in float age; out vec4 col;
uniform float opacity;
void main() {
    float glow = exp(-across * across * 4.0) * 0.20 + exp(-across * across * 42.0) * 0.65;
    vec3 young = vec3(0.72, 0.98, 0.94);
    vec3 old = vec3(0.27, 0.46, 0.85);
    vec3 tint = mix(young, old, smoothstep(0.0, 14.0, age));
    col = vec4(tint, glow * opacity);
})";
        background = buildProgram(kFullscreenVS, sky);
        branches = buildProgram(vertex, fragment);
        glGenVertexArrays(1, &vao);
        glGenBuffers(2, buffers);
    }

    void upload(int slot, uint32_t index) {
        std::vector<Branch> data = makeBloom(index, seed);
        counts[slot] = int(data.size());
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, buffers[slot]);
        glBufferData(GL_SHADER_STORAGE_BUFFER, data.size() * sizeof(Branch), data.data(), GL_STATIC_DRAW);
    }

    void frame(double t, int w, int h) override {
        if (w <= 0 || h <= 0) return;
        int64_t current = int64_t(std::floor(t / generationInterval));
        if (current != generation) {
            generation = current;
            upload(0, uint32_t(current));
            if (current > 0) upload(1, uint32_t(current - 1));
        }
        glViewport(0, 0, w, h);
        glBindVertexArray(vao);
        glUseProgram(background);
        glUniform2f(glGetUniformLocation(background, "res"), float(w), float(h));
        glUniform1f(glGetUniformLocation(background, "time"), float(t));
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glUseProgram(branches);
        glUniform2f(glGetUniformLocation(branches, "res"), float(w), float(h));
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        for (int slot = 1; slot >= 0; --slot) {
            if (slot == 1 && current == 0) continue;
            float elapsed = float(t - double(current - slot) * generationInterval);
            float fadeIn = std::min(1.0f, elapsed / 2.0f);
            float fadeOut = std::min(1.0f, std::max(0.0f, (31.0f - elapsed) / 6.0f));
            glUniform1f(glGetUniformLocation(branches, "elapsed"), elapsed);
            glUniform1f(glGetUniformLocation(branches, "opacity"), fadeIn * fadeOut);
            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, buffers[slot]);
            glDrawArraysInstanced(GL_TRIANGLES, 0, 6, counts[slot]);
        }
        glDisable(GL_BLEND);
    }
};

Viz* createViz() { return new CrystalBloom; }
