#include "common.h"
#include "blackhole_motion.h"
#include <windows.h>
#include <cmath>
#include <cstring>
#include <vector>

const char* g_vizName = "Desktop Black Hole";

namespace {
std::vector<unsigned char> desktop;
int desktopX = 0, desktopY = 0, desktopWidth = 0, desktopHeight = 0;
bool captured = false;

[[noreturn]] void captureError(const char* message) {
    MessageBoxA(nullptr, message, g_vizName, MB_OK | MB_ICONERROR);
    ExitProcess(1);
}

void makePreview() {
    desktopWidth = 1024;
    desktopHeight = 576;
    desktop.resize((size_t)desktopWidth * desktopHeight * 4);
    for (int y = 0; y < desktopHeight; ++y) {
        for (int x = 0; x < desktopWidth; ++x) {
            const size_t i = ((size_t)y * desktopWidth + x) * 4;
            bool window = x > 140 && x < 820 && y > 95 && y < 470;
            bool stripe = window && ((y - 110) / 30) % 2 == 0;
            desktop[i] = (unsigned char)(window ? (stripe ? 140 : 120) : 95 + y / 16);
            desktop[i + 1] = (unsigned char)(window ? (stripe ? 100 : 75) : 40 + x / 24);
            desktop[i + 2] = (unsigned char)(window ? (stripe ? 60 : 40) : 20 + x / 36);
            desktop[i + 3] = 255;
        }
    }
}

void captureDesktop() {
    using SetDpiContext = BOOL(WINAPI*)(HANDLE);
    auto setDpiContext = (SetDpiContext)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDpiAwarenessContext");
    if (setDpiContext) setDpiContext((HANDLE)-4);
    else SetProcessDPIAware();

    desktopX = GetSystemMetrics(SM_XVIRTUALSCREEN);
    desktopY = GetSystemMetrics(SM_YVIRTUALSCREEN);
    desktopWidth = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    desktopHeight = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (desktopWidth <= 0 || desktopHeight <= 0 || desktopWidth > 16384 || desktopHeight > 16384)
        captureError("The virtual desktop dimensions are not supported.");

    HDC screen = GetDC(nullptr);
    if (!screen) captureError("Could not access the desktop for capture.");
    HDC memory = CreateCompatibleDC(screen);
    if (!memory) captureError("Could not create a desktop capture context.");
    BITMAPINFO info = {};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = desktopWidth;
    info.bmiHeader.biHeight = -desktopHeight;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HBITMAP bitmap = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bitmap || !bits) captureError("Could not allocate the desktop capture.");
    HGDIOBJ previous = SelectObject(memory, bitmap);
    if (!previous || previous == HGDI_ERROR) captureError("Could not select the desktop capture bitmap.");
    if (!BitBlt(memory, 0, 0, desktopWidth, desktopHeight, screen, desktopX, desktopY, SRCCOPY | CAPTUREBLT))
        captureError("Could not capture the desktop.");
    GdiFlush();
    desktop.resize((size_t)desktopWidth * desktopHeight * 4);
    std::memcpy(desktop.data(), bits, desktop.size());
    SelectObject(memory, previous);
    DeleteObject(bitmap);
    DeleteDC(memory);
    ReleaseDC(nullptr, screen);
    captured = true;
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
        if (capture) captureDesktop();
        else makePreview();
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
        if (desktopWidth > maxSize || desktopHeight > maxSize)
            captureError("The desktop is larger than the GPU's maximum texture size.");
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, desktopWidth, desktopHeight, 0, GL_BGRA, GL_UNSIGNED_BYTE, desktop.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }

    void frame(double t, int w, int h) override {
        if (w > 0 && h > 0) FragViz::frame(t, w, h);
    }

    void setUniforms(double t, int w, int h) override {
        float x = 0, y = 0, width = 1, height = 1;
        if (captured) {
            HWND window = WindowFromDC(wglGetCurrentDC());
            POINT origin = {0, 0};
            if (!window || !ClientToScreen(window, &origin))
                captureError("Could not locate the screensaver window on the desktop.");
            x = float(origin.x - desktopX) / desktopWidth;
            y = float(origin.y - desktopY) / desktopHeight;
            width = float(w) / desktopWidth;
            height = float(h) / desktopHeight;
        }
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);
        glUniform1i(glGetUniformLocation(prog, "desktopImage"), 0);
        glUniform4f(glGetUniformLocation(prog, "desktopRegion"), x, y, width, height);
        glUniform2f(glGetUniformLocation(prog, "res"), (float)w, (float)h);
        BlackHoleFrame state = motion.advance(t, w, h);
        glUniform2f(glGetUniformLocation(prog, "center"), float(state.x / w), float(state.y / h));
        glUniform1f(glGetUniformLocation(prog, "lensRadius"), float(state.radius));
        glUniform1f(glGetUniformLocation(prog, "flash"), float(state.flash));
    }
};

Viz* createViz() { return new BlackHole; }
