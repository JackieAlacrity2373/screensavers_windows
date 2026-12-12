#include "common.h"
#include "reaction_cycle.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <random>
#include <vector>
#include <windows.h>
const char* g_vizName = "Reaction Diffusion";

namespace {
uint32_t seedValue() {
    static uint32_t sequence = 0;
    LARGE_INTEGER ticks = {};
    QueryPerformanceCounter(&ticks);
    return uint32_t(ticks.QuadPart) ^ uint32_t(GetTickCount64()) ^
           uint32_t(GetCurrentThreadId()) ^ (++sequence * 0x85ebca6bu);
}

struct AccentPalette {
    float low[3] = {0.20f, 0.08f, 0.36f};
    float middle[3] = {0.15f, 0.38f, 0.62f};
    float high[3] = {0.15f, 0.78f, 0.72f};
    float peak[3] = {0.88f, 0.94f, 0.67f};
};

AccentPalette windowsAccentPalette() {
    AccentPalette result;
    HMODULE dwm = GetModuleHandleW(L"dwmapi.dll");
    if (!dwm) dwm = LoadLibraryW(L"dwmapi.dll");
    if (!dwm) return result;
    using GetColorizationColor = HRESULT(WINAPI*)(DWORD*, BOOL*);
    auto getColor = reinterpret_cast<GetColorizationColor>(
        GetProcAddress(dwm, "DwmGetColorizationColor"));
    DWORD color = 0;
    BOOL blended = FALSE;
    if (!getColor || FAILED(getColor(&color, &blended))) return result;
    const float r = float((color >> 16) & 0xff) / 255.0f;
    const float g = float((color >> 8) & 0xff) / 255.0f;
    const float b = float(color & 0xff) / 255.0f;
    const float accent[3] = {std::max(0.12f, r), std::max(0.12f, g), std::max(0.12f, b)};
    for (int i = 0; i < 3; ++i) {
        result.low[i] = result.low[i] * 0.28f + accent[i] * 0.72f;
        result.middle[i] = result.middle[i] * 0.38f + accent[i] * 0.62f;
        result.high[i] = result.high[i] * 0.28f + accent[i] * 0.72f;
        result.peak[i] = accent[i] * 0.35f + 0.65f;
    }
    return result;
}
}

// Gray-Scott on a GPU compute shader. State (A,B) ping-pongs between two rg32f textures.
static const char* kSim = R"(#version 450 core
layout(local_size_x = 16, local_size_y = 16) in;
layout(rg32f, binding = 0) uniform readonly image2D src;
layout(rg32f, binding = 1) uniform writeonly image2D dst;
uniform float feed, kill; uniform ivec2 size;
vec2 at(ivec2 p) { return imageLoad(src, (p + size) % size).xy; }
void main() {
    ivec2 p = ivec2(gl_GlobalInvocationID.xy);
    if (p.x >= size.x || p.y >= size.y) return;
    vec2 c = at(p);
    vec2 lap = -c + 0.2 * (at(p + ivec2(1,0)) + at(p + ivec2(-1,0)) + at(p + ivec2(0,1)) + at(p + ivec2(0,-1)))
                  + 0.05 * (at(p + ivec2(1,1)) + at(p + ivec2(-1,1)) + at(p + ivec2(1,-1)) + at(p + ivec2(-1,-1)));
    float abb = c.x * c.y * c.y;
    float a = c.x + 1.0 * lap.x - abb + feed * (1.0 - c.x);
    float b = c.y + 0.5 * lap.y + abb - (kill + feed) * c.y;
    imageStore(dst, p, vec4(clamp(a, 0.0, 1.0), clamp(b, 0.0, 1.0), 0, 0));
}
)";

static const char* kShow = R"(#version 450 core
in vec2 uv; out vec4 col;
uniform sampler2D tex; uniform float time;
uniform vec3 accentLow, accentMiddle, accentHigh, accentPeak;
void main() {
    vec2 s = texture(tex, uv).xy;
    float v = clamp(s.y * 2.6, 0.0, 1.0);
    vec3 background = vec3(0.035, 0.025, 0.12) * 0.55 + accentLow * 0.08;
    vec3 c = mix(background, accentLow, smoothstep(0.0, 0.22, v));
    c = mix(c, accentMiddle, smoothstep(0.18, 0.45, v));
    c = mix(c, accentHigh, smoothstep(0.42, 0.72, v));
    c = mix(c, accentPeak, smoothstep(0.68, 1.0, v));
    col = vec4(c, 1);
})";

struct V : Viz {
    GLuint sim = 0, show = 0, vao = 0, tex[2] = {0, 0};
    int W = 0, H = 0, cur = 0;
    double cycleStart = 0, lastCheck = 0;
    std::vector<float> initial, sample;
    ReactionCycle cycle;
    AccentPalette accent;
    double lastAccentCheck = -1.0;
    bool restarted = false;
    bool complete() const override { return restarted; }

    std::vector<float> makeInitialState() {
        std::seed_seq seed{seedValue(), seedValue()};
        std::mt19937 random(seed);
        std::uniform_int_distribution<int> xRange(0, W - 1), yRange(0, H - 1);
        std::uniform_int_distribution<int> radiusRange(4, 11), countRange(30, 50);
        std::uniform_real_distribution<float> concentration(0.35f, 0.7f);
        std::vector<float> state((size_t)W * H * 2);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x)
                state[((size_t)y * W + x) * 2] = 1.0f;
        for (int s = 0, count = countRange(random); s < count; ++s) {
            int cx = xRange(random), cy = yRange(random), radius = radiusRange(random);
            for (int y = -radius; y <= radius; ++y)
                for (int x = -radius; x <= radius; ++x)
                    if (x * x + y * y <= radius * radius) {
                        float* p = &state[((size_t)((cy + y + H) % H) * W +
                                                   ((cx + x + W) % W)) * 2];
                        p[1] = concentration(random);
                        p[0] = 0.5f;
                    }
        }
        return state;
    }

    void alloc(int w, int h) {
        // Keep the field bounded so display resolution does not scale simulation cost.
        const float scale = std::min(0.5f, std::min(960.0f / w, 540.0f / h));
        W = std::max(64, int(w * scale));
        H = std::max(64, int(h * scale));
        initial = makeInitialState();
        sample.resize(initial.size());
        for (int i = 0; i < 2; i++) {
            if (!tex[i]) glGenTextures(1, &tex[i]);
            glBindTexture(GL_TEXTURE_2D, tex[i]);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RG32F, W, H, 0, GL_RG, GL_FLOAT, initial.data());
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        }
    }
    void init() override { sim = buildCompute(kSim); show = buildProgram(kFullscreenVS, kShow); glGenVertexArrays(1, &vao); }
    void frame(double t, int w, int h) override {
        if (w <= 0 || h <= 0) return;
        if (!W) alloc(w, h);
        if (lastAccentCheck < 0.0 || t - lastAccentCheck >= 2.0) {
            accent = windowsAccentPalette();
            lastAccentCheck = t;
        }
        // feed/kill drift through the spots -> worms -> maze region
        double elapsed = t - cycleStart;
        float feed = 0.037f + 0.012f * (float)std::sin(elapsed * 0.03);
        float kill = 0.060f + 0.003f * (float)std::sin(elapsed * 0.021 + 1.0);
        glUseProgram(sim);
        glUniform1f(glGetUniformLocation(sim, "feed"), feed);
        glUniform1f(glGetUniformLocation(sim, "kill"), kill);
        glUniform2i(glGetUniformLocation(sim, "size"), W, H);
        for (int i = 0; i < 8; i++) {
            glBindImageTexture(0, tex[cur], 0, GL_FALSE, 0, GL_READ_ONLY, GL_RG32F);
            glBindImageTexture(1, tex[cur ^ 1], 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RG32F);
            glDispatchCompute((W + 15) / 16, (H + 15) / 16, 1);
            glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT | GL_TEXTURE_FETCH_BARRIER_BIT);
            cur ^= 1;
        }
        if (t - lastCheck >= 1.0) {
            lastCheck = t;
            glMemoryBarrier(GL_TEXTURE_UPDATE_BARRIER_BIT);
            glBindTexture(GL_TEXTURE_2D, tex[cur]);
            glGetTexImage(GL_TEXTURE_2D, 0, GL_RG, GL_FLOAT, sample.data());
            if (cycle.observe(t, sample.data(), (size_t)W * H)) {
                restarted = true;
                initial = makeInitialState();
                for (GLuint texture : tex) {
                    glBindTexture(GL_TEXTURE_2D, texture);
                    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, W, H, GL_RG, GL_FLOAT, initial.data());
                }
                cur = 0;
                cycleStart = t;
                cycle.reset();
            }
        }
        glViewport(0, 0, w, h);
        glUseProgram(show);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tex[cur]);
        glUniform1i(glGetUniformLocation(show, "tex"), 0);
        glUniform1f(glGetUniformLocation(show, "time"), (float)t);
        glUniform3fv(glGetUniformLocation(show, "accentLow"), 1, accent.low);
        glUniform3fv(glGetUniformLocation(show, "accentMiddle"), 1, accent.middle);
        glUniform3fv(glGetUniformLocation(show, "accentHigh"), 1, accent.high);
        glUniform3fv(glGetUniformLocation(show, "accentPeak"), 1, accent.peak);
        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
};
Viz* createViz() { return new V; }
