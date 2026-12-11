#include "common.h"
#include "galaxy_scan.h"
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>

const char* g_vizName = "File Galaxy";

namespace {
struct SharedGalaxy {
    CRITICAL_SECTION lock;
    std::vector<std::vector<GalaxyStar>> drives;
    size_t remaining = 0, totalStars = 0;
    uint64_t revision = 0;
    SharedGalaxy() { InitializeCriticalSection(&lock); }
};

SharedGalaxy* shared = nullptr;

struct ScanTask {
    SharedGalaxy* data;
    std::wstring root;
    size_t index, fileLimit, directoryLimit;
};

[[noreturn]] void galaxyError(const char* message) {
    OutputDebugStringA(message);
    if (!std::getenv("VIZ_NO_DIALOG")) MessageBoxA(nullptr, message, g_vizName, MB_OK | MB_ICONERROR);
    ExitProcess(1);
}

DWORD WINAPI scanThread(void* parameter) {
    std::unique_ptr<ScanTask> task(static_cast<ScanTask*>(parameter));
    SharedGalaxy* data = task->data;
    DWORD oldMode = 0;
    if (!SetThreadErrorMode(SEM_FAILCRITICALERRORS, &oldMode))
        OutputDebugStringA("File Galaxy could not suppress drive error dialogs.\n");
    GalaxyScanResult result = scanGalaxy({task->root}, task->fileLimit, task->directoryLimit, [data, &task](const std::vector<GalaxyStar>& batch) {
        EnterCriticalSection(&data->lock);
        auto& stars = data->drives[task->index];
        stars.insert(stars.end(), batch.begin(), batch.end());
        data->totalStars += batch.size();
        ++data->revision;
        LeaveCriticalSection(&data->lock);
    });
    char summary[256];
    std::snprintf(summary, sizeof(summary),
                  "File Galaxy scan: %zu files, %zu directories, %zu errors, %zu skipped directories, limit %s.\n",
                  result.files, result.directories, result.errors, result.skippedDirectories,
                  result.fileLimitReached ? "reached" : "not reached");
    OutputDebugStringA(summary);
    EnterCriticalSection(&data->lock);
    colorGalaxyBySize(data->drives[task->index]);
    ++data->revision;
    bool empty = --data->remaining == 0 && data->totalStars == 0;
    LeaveCriticalSection(&data->lock);
    if (empty) galaxyError("File Galaxy could not find any accessible files to display.");
    SetThreadErrorMode(oldMode, nullptr);
    return 0;
}

std::vector<std::wstring> scanRoots() {
    DWORD needed = GetEnvironmentVariableW(L"LIQUID_GALAXY_ROOT", nullptr, 0);
    if (needed) {
        std::vector<wchar_t> value(needed);
        DWORD length = GetEnvironmentVariableW(L"LIQUID_GALAXY_ROOT", value.data(), needed);
        if (!length || length >= needed) galaxyError("Could not read the File Galaxy root override.");
        return {std::wstring(value.data(), length)};
    }
    needed = GetLogicalDriveStringsW(0, nullptr);
    if (!needed) galaxyError("Could not enumerate drives for File Galaxy.");
    std::vector<wchar_t> drives(needed + 1);
    DWORD length = GetLogicalDriveStringsW(static_cast<DWORD>(drives.size()), drives.data());
    if (!length || length >= drives.size()) galaxyError("Could not enumerate drives for File Galaxy.");
    std::vector<std::wstring> roots;
    for (const wchar_t* p = drives.data(); *p; p += std::wcslen(p) + 1)
        roots.emplace_back(p);
    if (roots.empty()) galaxyError("No drives were found for File Galaxy.");
    return roots;
}
}

struct Galaxy : Viz {
    GLuint background = 0, stars = 0, vao = 0, buffer = 0;
    size_t uploaded = 0;
    uint64_t uploadedRevision = 0;
    double lastUpload = -1.0;

    void prepare(bool) override {
        shared = new SharedGalaxy;
        std::vector<std::wstring> roots = scanRoots();
        shared->remaining = roots.size();
        shared->drives.resize(roots.size());
        for (size_t i = 0; i < roots.size(); ++i) {
            std::unique_ptr<ScanTask> task(new ScanTask{shared, roots[i], i, 60000 / roots.size(), 50000 / roots.size()});
            HANDLE worker = CreateThread(nullptr, 0, scanThread, task.get(), 0, nullptr);
            if (!worker) galaxyError("Could not start the File Galaxy scan.");
            task.release();
            CloseHandle(worker);
        }
    }

    void init() override {
        static const char* sky = R"(#version 450 core
in vec2 uv; out vec4 col;
uniform vec2 res; uniform float time;
float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}
float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash21(i), hash21(i + vec2(1, 0)), f.x),
               mix(hash21(i + vec2(0, 1)), hash21(i + vec2(1, 1)), f.x), f.y);
}
float clouds(vec2 p) {
    float v = 0.0, weight = 0.5;
    for (int i = 0; i < 5; ++i) {
        v += noise(p) * weight;
        p = mat2(1.6, 1.2, -1.2, 1.6) * p;
        weight *= 0.5;
    }
    return v;
}
void main() {
    vec2 p = (uv - 0.5) * vec2(res.x / res.y, 1.0);
    float core = exp(-length(p * vec2(1.7, 3.0)) * 3.0);
    vec2 drift = vec2(time * 0.0015, -time * 0.0007);
    float haze = clouds(p * 3.0 + drift);
    float dust = smoothstep(0.3, 0.72, clouds(p * 4.5 + vec2(8.0, 2.0) - drift));
    vec3 space = vec3(0.017, 0.022, 0.055) + haze * vec3(0.045, 0.05, 0.105);
    space += dust * vec3(0.085, 0.042, 0.10);
    col = vec4(space + core * vec3(0.13, 0.08, 0.12), 1.0);
})";
        static const char* vertex = R"(#version 450 core
layout(location=0) in vec2 position;
layout(location=1) in float magnitude;
layout(location=2) in float tint;
layout(location=3) in float phase;
uniform vec2 res; uniform float time; uniform float exposure;
out float colorKey; out float light;
void main() {
    float a = time * 0.025;
    float c = cos(a), s = sin(a);
    vec2 p = vec2(c * position.x - s * position.y, s * position.x + c * position.y);
    p = vec2(p.x, p.y * 0.58) * 1.45;
    p.x /= res.x / res.y;
    gl_Position = vec4(p, 0.0, 1.0);
    light = (0.75 + 0.25 * sin(time * 1.4 + phase)) * exposure;
    gl_PointSize = (3.0 + magnitude * 3.0) * clamp(res.y / 720.0, 0.5, 2.0) * mix(0.55, 1.0, exposure);
    colorKey = tint;
})";
        static const char* fragment = R"(#version 450 core
in float colorKey; in float light; out vec4 col;
void main() {
    float r = length(gl_PointCoord * 2.0 - 1.0);
    if (r > 1.0) discard;
    vec3 small = vec3(1.0, 0.33, 0.16);
    vec3 medium = vec3(1.0, 0.86, 0.65);
    vec3 large = vec3(0.52, 0.70, 1.0);
    vec3 color = mix(mix(small, medium, smoothstep(0.0, 0.5, colorKey)),
                     large, smoothstep(0.5, 1.0, colorKey));
    float glow = exp(-r * r * 5.0) * 0.8 + exp(-r * r * 35.0) * 0.9;
    col = vec4(color * glow * light, 1.0);
})";
        background = buildProgram(kFullscreenVS, sky);
        stars = buildProgram(vertex, fragment);
        glGenVertexArrays(1, &vao);
        glBindVertexArray(vao);
        glGenBuffers(1, &buffer);
        glBindBuffer(GL_ARRAY_BUFFER, buffer);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(GalaxyStar), (void*)offsetof(GalaxyStar, x));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 1, GL_FLOAT, GL_FALSE, sizeof(GalaxyStar), (void*)offsetof(GalaxyStar, size));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(GalaxyStar), (void*)offsetof(GalaxyStar, color));
        glEnableVertexAttribArray(3);
        glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(GalaxyStar), (void*)offsetof(GalaxyStar, phase));
    }

    void frame(double t, int w, int h) override {
        if (w <= 0 || h <= 0) return;
        if (lastUpload < 0 || t - lastUpload >= 0.5) {
            std::vector<GalaxyStar> snapshot;
            EnterCriticalSection(&shared->lock);
            uint64_t revision = shared->revision;
            if (revision != uploadedRevision) {
                snapshot.reserve(shared->totalStars);
                for (const auto& drive : shared->drives)
                    snapshot.insert(snapshot.end(), drive.begin(), drive.end());
            }
            LeaveCriticalSection(&shared->lock);
            if (revision != uploadedRevision) {
                uploaded = snapshot.size();
                glBindBuffer(GL_ARRAY_BUFFER, buffer);
                glBufferData(GL_ARRAY_BUFFER, snapshot.size() * sizeof(GalaxyStar), snapshot.data(), GL_DYNAMIC_DRAW);
                uploadedRevision = revision;
            }
            lastUpload = t;
        }
        glViewport(0, 0, w, h);
        glBindVertexArray(vao);
        glUseProgram(background);
        glUniform2f(glGetUniformLocation(background, "res"), float(w), float(h));
        glUniform1f(glGetUniformLocation(background, "time"), float(t));
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glUseProgram(stars);
        glUniform2f(glGetUniformLocation(stars, "res"), float(w), float(h));
        glUniform1f(glGetUniformLocation(stars, "time"), float(t));
        float exposure = std::min(1.0f, std::pow(1000.0f / float(std::max<size_t>(uploaded, 1)), 0.28f));
        glUniform1f(glGetUniformLocation(stars, "exposure"), exposure);
        glEnable(GL_PROGRAM_POINT_SIZE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(uploaded));
        glDisable(GL_BLEND);
        glDisable(GL_PROGRAM_POINT_SIZE);
    }
};

Viz* createViz() { return new Galaxy; }
