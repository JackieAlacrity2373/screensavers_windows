#include "common.h"
#include "galaxy_index.h"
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
    bool indexProblem = false;
    uint64_t revision = 0;
    SharedGalaxy() { InitializeCriticalSection(&lock); }
};

SharedGalaxy* shared = nullptr;

struct ScanTask {
    SharedGalaxy* data;
    std::wstring root, indexPath;
    GalaxyDrive drive;
    size_t index, driveIndex, driveCount;
    bool sample;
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
    std::vector<GalaxyStar> stars;
    bool indexProblem = false;
    try {
        if (task->sample) {
            GalaxyScanResult result = scanGalaxy({task->root}, 60000, 50000, [&stars](const std::vector<GalaxyStar>& batch) {
                stars.insert(stars.end(), batch.begin(), batch.end());
            });
            char summary[256];
            std::snprintf(summary, sizeof(summary),
                          "File Galaxy sample: %zu files, %zu directories, %zu errors, %zu skipped directories.\n",
                          result.files, result.directories, result.errors, result.skippedDirectories);
            OutputDebugStringA(summary);
            colorGalaxyBySize(stars);
        } else {
            GalaxyIndexHeader header;
            if (!loadGalaxyIndex(task->indexPath, task->drive, 7500, stars, header)) {
                OutputDebugStringA("File Galaxy index is missing for a drive; run galaxy-index.exe.\n");
                indexProblem = true;
            } else if (header.errors || header.skippedDirectories)
                OutputDebugStringA("File Galaxy index is partial; see the indexer's summary.\n");
        }
    } catch (const std::runtime_error& error) {
        OutputDebugStringA(error.what());
        OutputDebugStringA("\n");
        stars.clear();
        indexProblem = true;
    }
    layoutGalaxyStars(stars, task->drive.arm, task->driveIndex, task->driveCount);
    EnterCriticalSection(&data->lock);
    data->totalStars += stars.size();
    data->drives[task->index] = std::move(stars);
    data->indexProblem = data->indexProblem || indexProblem;
    ++data->revision;
    bool finished = --data->remaining == 0;
    bool empty = finished && data->totalStars == 0;
    bool warn = finished && data->indexProblem && !empty;
    LeaveCriticalSection(&data->lock);
    if (empty) galaxyError("File Galaxy found no stars. Run galaxy-index.exe to build the local index.");
    if (warn && !std::getenv("VIZ_NO_DIALOG"))
        MessageBoxA(nullptr, "Some drive indexes are missing or invalid. Run galaxy-index.exe to rebuild them.",
                    g_vizName, MB_OK | MB_ICONWARNING);
    SetThreadErrorMode(oldMode, nullptr);
    return 0;
}

std::wstring sampleRoot() {
    DWORD needed = GetEnvironmentVariableW(L"LIQUID_GALAXY_ROOT", nullptr, 0);
    if (needed) {
        std::vector<wchar_t> value(needed);
        DWORD length = GetEnvironmentVariableW(L"LIQUID_GALAXY_ROOT", value.data(), needed);
        if (!length || length >= needed) galaxyError("Could not read the File Galaxy root override.");
        return std::wstring(value.data(), length);
    }
    return L"";
}
}

struct Galaxy : Viz {
    GLuint background = 0, stars = 0, vao = 0, buffer = 0;
    size_t uploaded = 0;
    uint64_t uploadedRevision = 0;
    double lastUpload = -1.0;

    void prepare(bool) override {
        shared = new SharedGalaxy;
        std::wstring sample = sampleRoot();
        try {
            DWORD oldMode = 0;
            if (!SetThreadErrorMode(SEM_FAILCRITICALERRORS, &oldMode))
                throw std::runtime_error("Could not suppress drive error dialogs.");
            std::vector<GalaxyDrive> drives = sample.empty() ? galaxyLocalDrives() :
                std::vector<GalaxyDrive>{{sample, 0, 0, true}};
            if (!SetThreadErrorMode(oldMode, nullptr))
                throw std::runtime_error("Could not restore the drive error mode.");
            std::wstring directory = sample.empty() ? galaxyIndexDirectory() : L"";
            std::vector<ScanTask> tasks;
            for (const GalaxyDrive& drive : drives) {
                if (!drive.ready) continue;
                tasks.push_back({shared, sample, sample.empty() ? galaxyIndexPath(directory, drive) : L"",
                                 drive, drive.arm, tasks.size(), 0, !sample.empty()});
            }
            if (tasks.empty()) throw std::runtime_error("No local drives are ready for File Galaxy.");
            shared->remaining = tasks.size();
            shared->drives.resize(8);
            for (const ScanTask& value : tasks) {
                std::unique_ptr<ScanTask> task(new ScanTask(value));
                task->driveCount = tasks.size();
                HANDLE worker = CreateThread(nullptr, 0, scanThread, task.get(), 0, nullptr);
                if (!worker) galaxyError("Could not start a File Galaxy index reader.");
                task.release();
                CloseHandle(worker);
            }
        } catch (const std::runtime_error& error) {
            galaxyError(error.what());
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
    float lensRadius = length(p * vec2(1.0, 1.7));
    float lensInfluence = 1.0 - smoothstep(0.04, 0.34, lensRadius);
    float lensAngle = lensInfluence * lensInfluence * (0.035 + 0.025 * sin(time * 0.22));
    float lc = cos(lensAngle), ls = sin(lensAngle);
    vec2 lensed = vec2(lc * p.x - ls * p.y, ls * p.x + lc * p.y);
    vec2 drift = vec2(time * 0.0015, -time * 0.0007);
    float haze = clouds(lensed * 3.0 + drift);
    float dust = smoothstep(0.3, 0.72, clouds(lensed * 4.5 + vec2(8.0, 2.0) - drift));
    vec3 space = vec3(0.017, 0.022, 0.055) + haze * vec3(0.045, 0.05, 0.105);
    space += dust * vec3(0.085, 0.042, 0.10);
    space += core * vec3(0.13, 0.08, 0.12);
    float horizon = 1.0 - smoothstep(0.035, 0.065, lensRadius);
    float ring = exp(-pow((lensRadius - 0.072) / 0.012, 2.0));
    float halo = exp(-pow((lensRadius - 0.085) / 0.028, 2.0));
    float orbit = 0.78 + 0.22 * sin(atan(p.y * 1.7, p.x) - time * 0.45);
    space *= 1.0 - horizon * 0.55;
    space += (ring * vec3(0.11, 0.065, 0.032) + halo * vec3(0.035, 0.025, 0.055)) * orbit;
    col = vec4(space, 1.0);
})";
        static const char* vertex = R"(#version 450 core
layout(location=0) in vec2 position;
layout(location=1) in float magnitude;
layout(location=2) in float tint;
layout(location=3) in float phase;
uniform vec2 res; uniform float time; uniform float exposure;
out float colorKey; out float light;
void main() {
    float a = time * -0.025;
    float c = cos(a), s = sin(a);
    vec2 p = vec2(c * position.x - s * position.y, s * position.x + c * position.y);
    float lensRadius = length(p * vec2(1.0, 1.7));
    float frameDrag = 0.018 * exp(-lensRadius * 10.0) * sin(time * 0.35);
    float lc = cos(frameDrag), ls = sin(frameDrag);
    p = vec2(lc * p.x - ls * p.y, ls * p.x + lc * p.y);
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
