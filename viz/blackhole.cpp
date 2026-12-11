#include "common.h"
#include "blackhole_motion.h"
#include "desktop_snapshot.h"
#include <windows.h>
#include <cmath>
#include <cstring>
#include <vector>

const char* g_vizName = "Desktop Black Hole";

namespace {
DesktopSnapshot desktop;
bool captured = false;

[[noreturn]] void captureError(const char* message) {
    MessageBoxA(nullptr, message, g_vizName, MB_OK | MB_ICONERROR);
    ExitProcess(1);
}

uint64_t motionSeed() {
    LARGE_INTEGER ticks;
    if (!QueryPerformanceCounter(&ticks)) captureError("Could not initialize black hole motion.");
    static uint64_t sequence = 0;
    return uint64_t(ticks.QuadPart) ^ (++sequence * 0x9e3779b97f4a7c15ULL);
}
}

struct BlackHole : FragViz {
    GLuint texture = 0;
    BlackHoleMotion motion{motionSeed()};

    void prepare(bool capture) override {
        desktop = capture ? captureDesktopSnapshot() : previewDesktopSnapshot();
        captured = capture;
    }
    void prepareCarousel(const std::string& name) override {
        if (name.empty()) { prepare(false); return; }
        enableDesktopDpiAwareness();
        desktop = readDesktopSnapshot(name);
        captured = true;
    }

    const char* fragmentSource() override { return R"(#version 450 core
in vec2 uv;
out vec4 col;
uniform sampler2D desktopImage;
uniform vec4 desktopRegion;
uniform vec2 res;
uniform vec2 center;
uniform float lensRadius;
uniform float flash;

void main() {
    vec2 p = (uv - center) * res * (0.105 / lensRadius);
    float r = length(p);
    float influence = 1.0 - smoothstep(0.12, 0.38, r);
    vec2 displaced = p * (1.0 - 0.012 * influence / max(r * r, 0.001));
    vec2 local = clamp(center + displaced * (lensRadius / 0.105) / res, vec2(0.0), vec2(1.0));
    vec2 texcoord = desktopRegion.xy + vec2(local.x, 1.0 - local.y) * desktopRegion.zw;
    vec3 background = texture(desktopImage, texcoord).rgb;
    float ring = exp(-pow((r - 0.084) / 0.006, 2.0));
    float halo = exp(-pow((r - 0.095) / 0.025, 2.0));
    vec3 glow = vec3(1.0, 0.58, 0.22) * ring * 0.85 + vec3(0.25, 0.38, 0.7) * halo * 0.25;
    glow *= 1.0 - smoothstep(0.10, 0.105, r);
    float horizon = smoothstep(0.074, 0.080, r);
    float flashMask = 1.0 - smoothstep(0.095, 0.105, r);
    col = vec4(mix(background * horizon + glow, vec3(1.0), flash * flashMask), 1.0);
})"; }

    void init() override {
        FragViz::init();
        GLint maxSize = 0;
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxSize);
        if (desktop.width > maxSize || desktop.height > maxSize)
            captureError("The desktop is larger than the GPU's maximum texture size.");
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, desktop.width, desktop.height, 0, GL_BGRA, GL_UNSIGNED_BYTE, desktop.pixels.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }

    void frame(double t, int w, int h) override {
        if (w > 0 && h > 0) FragViz::frame(t, w, h);
    }

    void setUniforms(double t, int w, int h) override {
        auto region = desktopRegionForWindow(desktop, captured, w, h);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);
        glUniform1i(glGetUniformLocation(prog, "desktopImage"), 0);
        glUniform4fv(glGetUniformLocation(prog, "desktopRegion"), 1, region.data());
        glUniform2f(glGetUniformLocation(prog, "res"), (float)w, (float)h);
        BlackHoleFrame state = motion.advance(t, w, h);
        glUniform2f(glGetUniformLocation(prog, "center"), float(state.x / w), float(state.y / h));
        glUniform1f(glGetUniformLocation(prog, "lensRadius"), float(state.radius));
        glUniform1f(glGetUniformLocation(prog, "flash"), float(state.flash));
    }
};

Viz* createViz() { return new BlackHole; }
