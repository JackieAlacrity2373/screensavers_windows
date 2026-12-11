#include "cellular_grid.h"
#include <random>

const char* g_vizName = "Conway's Game of Life";

struct Life : CellularGrid {
    int gridWidth() const override { return 240; }
    int gridHeight() const override { return 144; }
    double stepsPerSecond() const override { return 10.0; }
    double resetSeconds() const override { return 120.0; }
    std::vector<float> initialState() const override {
        std::vector<float> cells(gridWidth() * gridHeight());
        static const char* gun[] = {
            "........................O...........",
            "......................O.O...........",
            "............OO......OO............OO",
            "...........O...O....OO............OO",
            "OO........O.....O...OO..............",
            "OO........O...O.OO....O.O...........",
            "..........O.....O.......O...........",
            "...........O...O....................",
            "............OO......................"
        };
        for (int originY : {25, 100})
            for (int y = 0; y < 9; ++y)
                for (int x = 0; gun[y][x]; ++x)
                    if (gun[y][x] == 'O') cells[(originY + y) * gridWidth() + 12 + x] = 1.0f;
        std::mt19937 rng(4381);
        for (int i = 0; i < 75; ++i) {
            int x = 70 + int(rng() % 160), y = 3 + int(rng() % 137);
            cells[y * gridWidth() + x + 1] = 1.0f;
            cells[(y + 1) * gridWidth() + x + 2] = 1.0f;
            cells[(y + 2) * gridWidth() + x] = 1.0f;
            cells[(y + 2) * gridWidth() + x + 1] = 1.0f;
            cells[(y + 2) * gridWidth() + x + 2] = 1.0f;
        }
        return cells;
    }
    const char* simulationSource() const override { return R"(#version 450 core
layout(local_size_x=16, local_size_y=16) in;
layout(r32f, binding=0) uniform readonly image2D src;
layout(r32f, binding=1) uniform writeonly image2D dst;
uniform ivec2 size;
void main() {
    ivec2 p = ivec2(gl_GlobalInvocationID.xy);
    if (any(greaterThanEqual(p, size))) return;
    int count = 0;
    for (int y=-1; y<=1; ++y) for (int x=-1; x<=1; ++x)
        if (x != 0 || y != 0) count += int(imageLoad(src, (p + ivec2(x,y) + size) % size).r > 0.5);
    bool alive = imageLoad(src, p).r > 0.5;
    imageStore(dst, p, vec4(count == 3 || (alive && count == 2) ? 1.0 : 0.0));
})"; }
    const char* displaySource() const override { return R"(#version 450 core
in vec2 uv; out vec4 col;
uniform sampler2D cells; uniform vec2 res; uniform float time, fade;
void main() {
    vec2 grid = vec2(textureSize(cells, 0));
    float cellSize = max(res.x / grid.x, res.y / grid.y);
    vec2 pos = (gl_FragCoord.xy - 0.5 * res) / cellSize + 0.5 * grid;
    vec2 local = abs(fract(pos) - 0.5);
    float shape = 1.0 - smoothstep(0.35, 0.50, max(local.x, local.y));
    float alive = texture(cells, (floor(pos) + 0.5) / grid).r;
    float wave = 0.5 + 0.5 * sin(pos.x * 0.035 + pos.y * 0.025 + time * 0.12);
    vec3 tint = mix(vec3(0.20, 0.59, 0.72), vec3(0.69, 0.42, 0.76), wave);
    vec3 bg = vec3(0.012, 0.018, 0.035);
    col = vec4(bg + alive * shape * tint * fade, 1.0);
})"; }
};
Viz* createViz() { return new Life; }
