#include "common.h"
#include <cmath>
#include <vector>
const char* g_vizName = "Strange Attractor";

// Clifford attractor: x' = sin(a y) + c cos(a x), y' = sin(b x) + d cos(b y).
// Millions of orbit points are iterated in a compute shader and accumulated into a density buffer.
static const char* kPlot = R"(#version 450 core
layout(local_size_x = 256) in;
layout(std430, binding = 0) buffer Density { uint dens[]; };
layout(std430, binding = 1) buffer State { vec2 pts[]; };
uniform vec4 par; uniform ivec2 size; uniform int steps; uniform float rot;
void main() {
    uint id = gl_GlobalInvocationID.x;
    vec2 p = pts[id];
    float aspect = float(size.x) / float(size.y);
    float stretch = 1.0 + 0.16 * sin(rot * 7.0);
    for (int i = 0; i < steps; i++) {
        p = vec2(sin(par.x * p.y) + par.z * cos(par.x * p.x), sin(par.y * p.x) + par.w * cos(par.y * p.y));
        vec2 shape = vec2(p.x * stretch, p.y / stretch);
        float twist = rot + 0.28 * sin(rot * 5.0 + dot(p, p) * 0.7);
        float cr = cos(twist), sr = sin(twist);
        vec2 q = vec2(cr * shape.x - sr * shape.y, sr * shape.x + cr * shape.y) * 0.38;
        ivec2 px = ivec2((q.x / aspect * 0.5 + 0.5) * size.x, (q.y * 0.5 + 0.5) * size.y);
        if (i > 8 && px.x >= 0 && px.y >= 0 && px.x < size.x && px.y < size.y)
            atomicAdd(dens[px.y * size.x + px.x], 1u);
    }
    pts[id] = p;
}
)";
static const char* kFade = R"(#version 450 core
layout(local_size_x = 256) in;
layout(std430, binding = 0) buffer Density { uint dens[]; };
uniform float keep; uniform int total;
void main() {
    uint id = gl_GlobalInvocationID.x;
    if (id < uint(total)) dens[id] = uint(float(dens[id]) * keep);   // temporal decay for a smooth morph
}
)";
static const char* kShow = R"(#version 450 core
in vec2 uv; out vec4 col;
layout(std430, binding = 0) buffer Density { uint dens[]; };
uniform ivec2 size; uniform float time; uniform float exposure;
void main() {
    ivec2 p = ivec2(uv * vec2(size));
    float d = 0.0;
    for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) {   // 3x3 soften
        ivec2 q = clamp(p + ivec2(x, y), ivec2(0), size - 1);
        d += float(dens[q.y * size.x + q.x]) * (x == 0 && y == 0 ? 0.25 : 0.09375);
    }
    float v = clamp(log(1.0 + d * exposure) / log(17.0), 0.0, 1.0);
    vec3 c = mix(vec3(0.015, 0.02, 0.07), vec3(0.22, 0.08, 0.40), smoothstep(0.0, 0.25, v));
    c = mix(c, vec3(0.30, 0.38, 0.78), smoothstep(0.2, 0.5, v));
    c = mix(c, vec3(0.25, 0.82, 0.76), smoothstep(0.45, 0.75, v));
    c = mix(c, vec3(1.0, 0.83, 0.55), smoothstep(0.72, 1.0, v));
    col = vec4(c, 1);
})";

struct V : Viz {
    GLuint plot = 0, fade = 0, show = 0, vao = 0, densBuf = 0, ptsBuf = 0;
    int W = 0, H = 0;
    static const int N = 1 << 16;
    void init() override {
        plot = buildCompute(kPlot); fade = buildCompute(kFade); show = buildProgram(kFullscreenVS, kShow);
        glGenVertexArrays(1, &vao);
        std::vector<float> p(N * 2);
        for (int i = 0; i < N * 2; i++) p[i] = (float)(rand() % 2000 - 1000) / 1000.0f;
        glGenBuffers(1, &ptsBuf);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, ptsBuf);
        glBufferData(GL_SHADER_STORAGE_BUFFER, p.size() * 4, p.data(), GL_DYNAMIC_COPY);
        glGenBuffers(1, &densBuf);
    }
    void frame(double t, int w, int h) override {
        if (W != w || H != h) {
            W = w; H = h;
            glBindBuffer(GL_SHADER_STORAGE_BUFFER, densBuf);
            glBufferData(GL_SHADER_STORAGE_BUFFER, (size_t)W * H * 4, nullptr, GL_DYNAMIC_COPY);
            unsigned zero = 0;
            glClearBufferData(GL_SHADER_STORAGE_BUFFER, GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT, &zero);
        }
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, densBuf);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, ptsBuf);
        glUseProgram(fade);
        glUniform1f(glGetUniformLocation(fade, "keep"), 0.82f);
        glUniform1i(glGetUniformLocation(fade, "total"), W * H);
        glDispatchCompute((W * H + 255) / 256, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

        // Morph within a line-rich range instead of drifting into periodic orbits.
        const double phase = 12.5 * (1.0 - std::cos(t * 6.283185307179586 / 24.0));
        float a = -1.4f + 0.08f * (float)std::sin(phase * 0.07);
        float b = 1.7682942f + 0.08f * ((float)std::sin(phase * 0.053 + 1) - 0.841470985f);
        float c = 1.2273244f + 0.08f * ((float)std::sin(phase * 0.041 + 2) - 0.909297427f);
        float d = 0.73528f + 0.08f * ((float)std::sin(phase * 0.061 + 3) - 0.141120008f);
        glUseProgram(plot);
        glUniform4f(glGetUniformLocation(plot, "par"), a, b, c, d);
        glUniform2i(glGetUniformLocation(plot, "size"), W, H);
        glUniform1i(glGetUniformLocation(plot, "steps"), 160);
        glUniform1f(glGetUniformLocation(plot, "rot"), (float)(t * 0.02));
        glDispatchCompute(N / 256, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

        glViewport(0, 0, w, h);
        glUseProgram(show);
        glUniform2i(glGetUniformLocation(show, "size"), W, H);
        glUniform1f(glGetUniformLocation(show, "time"), (float)t);
        glUniform1f(glGetUniformLocation(show, "exposure"), 0.01f);
        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
};
Viz* createViz() { return new V; }
