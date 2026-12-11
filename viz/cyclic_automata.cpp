#include "cellular_grid.h"
#include <random>

const char* g_vizName = "Cyclic Automata";

struct Cyclic : CellularGrid {
    int gridWidth() const override { return 168; }
    int gridHeight() const override { return 96; }
    double stepsPerSecond() const override { return 1.0; }
    int warmupSteps() const override { return 72; }
    std::vector<float> initialState() const override {
        std::mt19937 rng(35291);
        std::vector<float> result(gridWidth() * gridHeight());
        for (float& cell : result) cell = float(rng() % 12);
        return result;
    }
    const char* simulationSource() const override { return R"(#version 450 core
layout(local_size_x=16, local_size_y=16) in;
layout(r32f, binding=0) uniform readonly image2D src;
layout(r32f, binding=1) uniform writeonly image2D dst;
uniform ivec2 size;
void main() {
    ivec2 p = ivec2(gl_GlobalInvocationID.xy);
    if (any(greaterThanEqual(p, size))) return;
    int state = int(imageLoad(src, p).r), successor = (state + 1) % 12, count = 0;
    for (int y=-1; y<=1; ++y) for (int x=-1; x<=1; ++x)
        if (x != 0 || y != 0)
            count += int(int(imageLoad(src, (p + ivec2(x,y) + size) % size).r) == successor);
    imageStore(dst, p, vec4(count >= 1 ? successor : state));
})"; }
    const char* displaySource() const override { return R"(#version 450 core
in vec2 uv; out vec4 col;
uniform sampler2D cells, previousCells; uniform vec2 res; uniform float interpolation;
vec3 palette(float state) {
    vec3 blue = vec3(0.08, 0.16, 0.48);
    vec3 teal = vec3(0.06, 0.49, 0.48);
    vec3 violet = vec3(0.48, 0.14, 0.46);
    float phase = fract(state / 12.0) * 3.0;
    float blend = smoothstep(0.0, 1.0, fract(phase));
    if (phase < 1.0) return mix(blue, teal, blend);
    if (phase < 2.0) return mix(teal, violet, blend);
    return mix(violet, blue, blend);
}
vec3 cellColor(ivec2 p, ivec2 size) {
    p = (p % size + size) % size;
    float state = texelFetch(cells, p, 0).r;
    float previous = texelFetch(previousCells, p, 0).r;
    return mix(palette(previous), palette(state), interpolation);
}
void main() {
    ivec2 size = textureSize(cells, 0);
    vec2 grid = vec2(size);
    float cellSize = max(res.x / grid.x, res.y / grid.y);
    vec2 pos = (gl_FragCoord.xy - 0.5 * res) / cellSize + 0.5 * grid - 0.5;
    ivec2 origin = ivec2(floor(pos));
    vec2 f = fract(pos);
    f = f * f * (3.0 - 2.0 * f);
    vec3 bottom = mix(cellColor(origin, size), cellColor(origin + ivec2(1, 0), size), f.x);
    vec3 top = mix(cellColor(origin + ivec2(0, 1), size), cellColor(origin + ivec2(1, 1), size), f.x);
    col = vec4(mix(bottom, top, f.y), 1.0);
})"; }
};
Viz* createViz() { return new Cyclic; }
