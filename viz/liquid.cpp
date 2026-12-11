#include "common.h"
#include <cmath>
#include <cstdlib>
#include <vector>
const char* g_vizName = "Liquid";

// Hybrid particle/grid liquid (PIC-style) on compute shaders. Particles are splatted into a density
// and momentum grid; pressure pushes particles down the density gradient, and grid-averaged velocity
// gives viscosity. Gravity direction sloshes slowly so the liquid never settles.
// Simulation units are grid cells (GRID_H rows), so every monitor shows the same simulation.

static const char* kClear = R"(#version 450 core
layout(local_size_x = 256) in;
)" "" R"(
layout(std430, binding = 1) buffer Dens  { uint dens[]; };
layout(std430, binding = 2) buffer VelX  { int velx[]; };
layout(std430, binding = 3) buffer VelY  { int vely[]; };
uniform int total;
void main() {
    uint i = gl_GlobalInvocationID.x;
    if (i >= uint(total)) return;
    dens[i] = 0u; velx[i] = 0; vely[i] = 0;
})";

static const char* kSplat = R"(#version 450 core
layout(local_size_x = 256) in;
)" "" R"(
layout(std430, binding = 0) buffer Parts { vec4 parts[]; };
layout(std430, binding = 1) buffer Dens  { uint dens[]; };
layout(std430, binding = 2) buffer VelX  { int velx[]; };
layout(std430, binding = 3) buffer VelY  { int vely[]; };
uniform ivec2 grid; uniform int count;
void main() {
    uint id = gl_GlobalInvocationID.x;
    if (id >= uint(count)) return;
    vec4 p = parts[id];
    vec2 g = p.xy - 0.5;
    ivec2 c = ivec2(floor(g)); vec2 f = g - vec2(c);
    for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++) {
        ivec2 q = c + ivec2(i, j);
        if (q.x < 0 || q.y < 0 || q.x >= grid.x || q.y >= grid.y) continue;
        float w = (i == 0 ? 1.0 - f.x : f.x) * (j == 0 ? 1.0 - f.y : f.y);
        int cell = q.y * grid.x + q.x;
        atomicAdd(dens[cell], uint(w * 1024.0));
        atomicAdd(velx[cell], int(w * p.z * 1024.0 / 16.0));
        atomicAdd(vely[cell], int(w * p.w * 1024.0 / 16.0));
    }
})";

static const char* kAdvance = R"(#version 450 core
layout(local_size_x = 256) in;
)" "" R"(
layout(std430, binding = 0) buffer Parts { vec4 parts[]; };
layout(std430, binding = 1) buffer Dens  { uint dens[]; };
layout(std430, binding = 2) buffer VelX  { int velx[]; };
layout(std430, binding = 3) buffer VelY  { int vely[]; };
uniform ivec2 grid; uniform int count;
uniform float dt; uniform vec2 gravity; uniform float rho0; uniform float stiff; uniform float visc;

float D(ivec2 q) {
    q = clamp(q, ivec2(0), grid - 1);
    return float(dens[q.y * grid.x + q.x]) / 1024.0;
}
vec2 V(ivec2 q) {
    q = clamp(q, ivec2(0), grid - 1);
    int i = q.y * grid.x + q.x;
    return vec2(float(velx[i]), float(vely[i])) * (16.0 / 1024.0);
}
float densAt(vec2 p) {
    vec2 g = p - 0.5; ivec2 c = ivec2(floor(g)); vec2 f = g - vec2(c);
    return mix(mix(D(c), D(c + ivec2(1, 0)), f.x), mix(D(c + ivec2(0, 1)), D(c + ivec2(1, 1)), f.x), f.y);
}
vec2 momAt(vec2 p) {
    vec2 g = p - 0.5; ivec2 c = ivec2(floor(g)); vec2 f = g - vec2(c);
    return mix(mix(V(c), V(c + ivec2(1, 0)), f.x), mix(V(c + ivec2(0, 1)), V(c + ivec2(1, 1)), f.x), f.y);
}
float pressure(float d) { return stiff * max(d - rho0, 0.0) + 0.04 * stiff * max(d, 0.0); }
void main() {
    uint id = gl_GlobalInvocationID.x;
    if (id >= uint(count)) return;
    vec4 pv = parts[id];
    vec2 p = pv.xy, v = pv.zw;
    float d = densAt(p);
    // pressure gradient over a 2-cell stencil
    vec2 grad = vec2(pressure(densAt(p + vec2(1.5, 0))) - pressure(densAt(p - vec2(1.5, 0))),
                     pressure(densAt(p + vec2(0, 1.5))) - pressure(densAt(p - vec2(0, 1.5)))) / 3.0;
    vec2 gv = momAt(p) / max(d, 1e-3);
    v = mix(v, gv, visc);
    v += (gravity - grad / max(d, 1.0)) * dt;
    float sp = length(v); if (sp > 120.0) v *= 120.0 / sp;
    p += v * dt;
    vec2 lo = vec2(1.0), hi = vec2(grid) - 1.0;
    if (p.x < lo.x) { p.x = lo.x; v.x = abs(v.x) * 0.6; }
    if (p.y < lo.y) { p.y = lo.y; v.y = abs(v.y) * 0.6; }
    if (p.x > hi.x) { p.x = hi.x; v.x = -abs(v.x) * 0.6; }
    if (p.y > hi.y) { p.y = hi.y; v.y = -abs(v.y) * 0.6; }
    parts[id] = vec4(p, v);
})";

static const char* kShow = R"(#version 450 core
in vec2 uv; out vec4 col;
layout(std430, binding = 1) buffer Dens { uint dens[]; };
layout(std430, binding = 2) buffer VelX { int velx[]; };
layout(std430, binding = 3) buffer VelY { int vely[]; };
uniform ivec2 grid; uniform float time; uniform float rho0;
float D(ivec2 q) {
    q = clamp(q, ivec2(0), grid - 1);
    return float(dens[q.y * grid.x + q.x]) / 1024.0;
}
float field(vec2 p) {   // bilinear over a 3x3 blur of the density grid
    vec2 g = p - 0.5; ivec2 c = ivec2(floor(g)); vec2 f = g - vec2(c);
    float s = 0.0;
    for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
        float w = (i == 0 ? 2.0 : 1.0) * (j == 0 ? 2.0 : 1.0) / 16.0;
        ivec2 q = c + ivec2(i, j);
        s += w * mix(mix(D(q), D(q + ivec2(1, 0)), f.x), mix(D(q + ivec2(0, 1)), D(q + ivec2(1, 1)), f.x), f.y);
    }
    return s;
}
void main() {
    vec2 p = vec2(uv.x, 1.0 - uv.y) * vec2(grid);   // flip: sim y grows downward
    float t = rho0 * 0.35;
    float d = field(p);
    vec3 bg = mix(vec3(0.03, 0.05, 0.12), vec3(0.01, 0.01, 0.04), uv.y) ;
    bg += 0.03 * vec3(0.3, 0.5, 1.0) * (0.5 + 0.5 * sin(time * 0.2 + uv.x * 4.0));
    float a = smoothstep(t - 0.15 * rho0, t + 0.15 * rho0, d);
    vec2 gr = vec2(field(p + vec2(1, 0)) - field(p - vec2(1, 0)), field(p + vec2(0, 1)) - field(p - vec2(0, 1)));
    vec3 n = normalize(vec3(-gr * 0.5 / rho0 * 4.0, 1.0));
    float depth = clamp((d - t) / (rho0 * 1.2), 0.0, 1.0);
    vec3 water = mix(vec3(0.28, 0.86, 0.84), vec3(0.03, 0.38, 0.70), smoothstep(0.0, 0.65, depth));
    water = mix(water, vec3(0.17, 0.10, 0.48), smoothstep(0.50, 1.0, depth));
    ivec2 cell = clamp(ivec2(p), ivec2(0), grid - 1);
    int index = cell.y * grid.x + cell.x;
    float speed = length(vec2(float(velx[index]), float(vely[index]))) * 16.0 / max(float(dens[index]), 1.0);
    water = mix(water, vec3(0.62, 0.32, 0.78), 0.55 * smoothstep(10.0, 70.0, speed));
    vec3 l = normalize(vec3(-0.4, 0.6, 0.7));
    float diff = max(dot(n, l), 0.0);
    float spec = pow(max(dot(reflect(-l, n), vec3(0, 0, 1)), 0.0), 40.0);
    float fres = pow(1.0 - n.z, 2.0);
    vec3 c = water * (0.55 + 0.6 * diff) + spec * vec3(1.0, 0.88, 0.72) * 0.9 + fres * vec3(0.6, 0.8, 1.0) * 0.6;
    col = vec4(mix(bg, c, a), 1.0);
})";

struct V : Viz {
    GLuint clear = 0, splat = 0, adv = 0, show = 0, vao = 0, parts = 0, dens = 0, vx = 0, vy = 0;
    int GW = 0, GH = 200, cells = 0;
    static const int N = 70000;
    const float rho0 = 4.0f;

    GLuint ssbo(size_t bytes, const void* data) {
        GLuint b; glGenBuffers(1, &b);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, b);
        glBufferData(GL_SHADER_STORAGE_BUFFER, bytes, data, GL_DYNAMIC_COPY);
        return b;
    }
    void setup(int w, int h) {
        GW = (int)std::lround(GH * (double)w / h); cells = GW * GH;
        std::vector<float> p(N * 4);
        // start as a block in the lower-left; gravity does the rest
        int cols = (int)std::sqrt((double)N * 0.6 / 1.0);
        for (int i = 0; i < N; i++) {
            float x = 4.0f + (i % cols) * (0.30f), y = GH - 4.0f - (i / cols) * 0.30f * 1.0f;
            p[i * 4 + 0] = std::fmin(x, GW - 2.0f); p[i * 4 + 1] = y + (rand() % 100) / 400.0f;
            p[i * 4 + 2] = 0; p[i * 4 + 3] = 0;
        }
        parts = ssbo(p.size() * 4, p.data());
        dens = ssbo((size_t)cells * 4, nullptr); vx = ssbo((size_t)cells * 4, nullptr); vy = ssbo((size_t)cells * 4, nullptr);
    }
    void init() override {
        clear = buildCompute(kClear); splat = buildCompute(kSplat); adv = buildCompute(kAdvance);
        show = buildProgram(kFullscreenVS, kShow); glGenVertexArrays(1, &vao);
    }
    void frame(double t, int w, int h) override {
        if (!parts) setup(w, h);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, parts);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, dens);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, vx);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 3, vy);

        // gravity swings widely left/right so the liquid sloshes across the screen instead of pooling
        double ang = 1.5708 + 1.25 * std::sin(t * 0.33) + 0.45 * std::sin(t * 0.81 + 1.3);
        float gx = (float)(std::cos(ang) * 90.0), gy = (float)(std::sin(ang) * 90.0);
        const int sub = 4; const float dt = 1.0f / 60.0f / sub;
        const int groups = (N + 255) / 256;
        for (int s = 0; s < sub; s++) {
            glUseProgram(clear);
            glUniform1i(glGetUniformLocation(clear, "total"), cells);
            glDispatchCompute((cells + 255) / 256, 1, 1);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glUseProgram(splat);
            glUniform2i(glGetUniformLocation(splat, "grid"), GW, GH);
            glUniform1i(glGetUniformLocation(splat, "count"), N);
            glDispatchCompute(groups, 1, 1);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glUseProgram(adv);
            glUniform2i(glGetUniformLocation(adv, "grid"), GW, GH);
            glUniform1i(glGetUniformLocation(adv, "count"), N);
            glUniform1f(glGetUniformLocation(adv, "dt"), dt);
            glUniform2f(glGetUniformLocation(adv, "gravity"), gx, gy);
            glUniform1f(glGetUniformLocation(adv, "rho0"), rho0);
            glUniform1f(glGetUniformLocation(adv, "stiff"), 3000.0f);
            glUniform1f(glGetUniformLocation(adv, "visc"), 0.03f);
            glDispatchCompute(groups, 1, 1);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        }
        glViewport(0, 0, w, h);
        glUseProgram(show);
        glUniform2i(glGetUniformLocation(show, "grid"), GW, GH);
        glUniform1f(glGetUniformLocation(show, "time"), (float)t);
        glUniform1f(glGetUniformLocation(show, "rho0"), rho0);
        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
};
Viz* createViz() { return new V; }
