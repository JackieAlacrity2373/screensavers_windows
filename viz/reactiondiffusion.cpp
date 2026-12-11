#include "common.h"
#include "reaction_cycle.h"
#include <cmath>
#include <cstdlib>
#include <vector>
const char* g_vizName = "Reaction Diffusion";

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
void main() {
    vec2 s = texture(tex, uv).xy;
    float v = clamp(s.y * 2.6, 0.0, 1.0);
    vec3 c = mix(vec3(0.035, 0.025, 0.12), vec3(0.20, 0.08, 0.36), smoothstep(0.0, 0.22, v));
    c = mix(c, vec3(0.15, 0.38, 0.62), smoothstep(0.18, 0.45, v));
    c = mix(c, vec3(0.15, 0.78, 0.72), smoothstep(0.42, 0.72, v));
    c = mix(c, vec3(0.88, 0.94, 0.67), smoothstep(0.68, 1.0, v));
    col = vec4(c, 1);
})";

struct V : Viz {
    GLuint sim = 0, show = 0, vao = 0, tex[2] = {0, 0};
    int W = 0, H = 0, cur = 0;
    double cycleStart = 0, lastCheck = 0;
    std::vector<float> initial, sample;
    ReactionCycle cycle;
    bool restarted = false;
    bool complete() const override { return restarted; }
    void alloc(int w, int h) {
        // simulation runs at half resolution, upscaled with bilinear filtering
        W = std::max(64, w / 2); H = std::max(64, h / 2);
        std::vector<float> init((size_t)W * H * 2);
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
            float* p = &init[((size_t)y * W + x) * 2];
            p[0] = 1; p[1] = 0;
        }
        for (int s = 0; s < 40; s++) {   // seed random blobs of B
            int cx = rand() % W, cy = rand() % H, r = 4 + rand() % 8;
            for (int y = -r; y <= r; y++) for (int x = -r; x <= r; x++)
                if (x * x + y * y <= r * r) { float* p = &init[((size_t)((cy + y + H) % H) * W + (cx + x + W) % W) * 2]; p[1] = 1; p[0] = 0.5f; }
        }
        initial = init;
        sample.resize(init.size());
        for (int i = 0; i < 2; i++) {
            if (!tex[i]) glGenTextures(1, &tex[i]);
            glBindTexture(GL_TEXTURE_2D, tex[i]);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RG32F, W, H, 0, GL_RG, GL_FLOAT, init.data());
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
        // feed/kill drift through the spots -> worms -> maze region
        double elapsed = t - cycleStart;
        float feed = 0.037f + 0.012f * (float)std::sin(elapsed * 0.03);
        float kill = 0.060f + 0.003f * (float)std::sin(elapsed * 0.021 + 1.0);
        glUseProgram(sim);
        glUniform1f(glGetUniformLocation(sim, "feed"), feed);
        glUniform1f(glGetUniformLocation(sim, "kill"), kill);
        glUniform2i(glGetUniformLocation(sim, "size"), W, H);
        for (int i = 0; i < 12; i++) {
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
        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
};
Viz* createViz() { return new V; }
