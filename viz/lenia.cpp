#include "cellular_grid.h"
#include <cmath>
#include <cstdint>
#include <random>
#include <windows.h>

const char* g_vizName = "Lenia";

namespace {
uint32_t seedValue() {
    static uint32_t sequence = 0;
    LARGE_INTEGER ticks = {};
    QueryPerformanceCounter(&ticks);
    return uint32_t(ticks.QuadPart) ^ uint32_t(GetTickCount64()) ^
           uint32_t(GetCurrentThreadId()) ^ (++sequence * 0x9e3779b9u);
}
}

struct Lenia : CellularGrid {
    static constexpr int radius = 10;
    std::vector<float> kernel;
    int gridWidth() const override { return 160; }
    int gridHeight() const override { return 96; }
    double stepsPerSecond() const override { return 15.0; }
    double resetSeconds() const override { return 150.0; }
    bool smoothDisplay() const override { return true; }
    std::vector<float> initialState() const override {
        std::seed_seq seed{seedValue(), seedValue()};
        std::mt19937 rng(seed);
        std::uniform_real_distribution<float> unit(0.0f, 1.0f);
        std::vector<float> result(gridWidth() * gridHeight(), 0.0f);
        std::uniform_int_distribution<int> organismCount(8, 14);
        for (int i = 0, count = organismCount(rng); i < count; ++i) {
            float cx = 10.0f + unit(rng) * (gridWidth() - 20);
            float cy = 10.0f + unit(rng) * (gridHeight() - 20);
            float amp = 0.42f + unit(rng) * 0.58f;
            float r = 2.8f + unit(rng) * 4.2f;
            for (int y = 0; y < gridHeight(); ++y)
                for (int x = 0; x < gridWidth(); ++x) {
                    float dx = x - cx, dy = y - cy;
                    result[y * gridWidth() + x] = std::min(1.0f,
                        result[y * gridWidth() + x] + amp * std::exp(-(dx*dx + dy*dy) / (2.0f*r*r)));
                }
        }
        return result;
    }
    void init() override {
        constexpr int side = 2 * radius + 1;
        kernel.resize(side * side);
        float total = 0.0f;
        for (int y = -radius; y <= radius; ++y)
            for (int x = -radius; x <= radius; ++x) {
                float r = std::sqrt(float(x*x + y*y)) / radius;
                float a = (r - 0.5f) / 0.15f;
                float weight = r < 1.0f ? std::exp(-0.5f * a*a) : 0.0f;
                kernel[(y + radius) * side + x + radius] = weight;
                total += weight;
            }
        for (float& weight : kernel) weight /= total;
        CellularGrid::init();
    }
    void setSimulationUniforms() override {
        glUniform1fv(glGetUniformLocation(simulation, "weights[0]"), GLsizei(kernel.size()), kernel.data());
    }
    const char* simulationSource() const override { return R"(#version 450 core
layout(local_size_x=16, local_size_y=16) in;
layout(r32f, binding=0) uniform readonly image2D src;
layout(r32f, binding=1) uniform writeonly image2D dst;
uniform ivec2 size; uniform float weights[441];
void main() {
    ivec2 p = ivec2(gl_GlobalInvocationID.xy);
    if (any(greaterThanEqual(p, size))) return;
    float neighborhood = 0.0;
    for (int y=-10; y<=10; ++y) for (int x=-10; x<=10; ++x) {
        float weight = weights[(y+10)*21+x+10];
        if (weight > 0.0)
            neighborhood += weight * imageLoad(src, (p+ivec2(x,y)+size)%size).r;
    }
    float a = (neighborhood - 0.15) / 0.02;
    float growth = 2.0 * exp(-0.5 * a*a) - 1.0;
    float value = clamp(imageLoad(src,p).r + 0.1 * growth, 0.0, 1.0);
    imageStore(dst,p,vec4(value));
})"; }
    const char* displaySource() const override { return R"(#version 450 core
in vec2 uv; out vec4 col;
uniform sampler2D cells; uniform vec2 res; uniform float time, fade;
void main() {
    vec2 grid = vec2(textureSize(cells,0));
    float scale = max(res.x/grid.x, res.y/grid.y);
    vec2 pos = (gl_FragCoord.xy-0.5*res)/(scale*grid)+0.5;
    float v = texture(cells,pos).r * fade;
    vec3 c = mix(vec3(0.018,0.026,0.055),vec3(0.12,0.22,0.42),smoothstep(0.02,0.30,v));
    c = mix(c,vec3(0.16,0.62,0.64),smoothstep(0.25,0.68,v));
    c = mix(c,vec3(0.80,0.88,0.70),smoothstep(0.62,1.0,v));
    col = vec4(c,1.0);
})"; }
};
Viz* createViz() { return new Lenia; }
