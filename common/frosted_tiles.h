#pragma once
#include "common.h"
#include "desktop_snapshot.h"
#include "hexagonal_tiles.h"
#include "penrose.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace frostedTiles {
struct Vertex {
    float x, y, baryA, baryB, kind, centerX, centerY;
};
inline DesktopSnapshot desktop;
inline bool captured = false;
}

struct FrostedTiles : Viz {
    bool hexagons;
    GLuint background = 0, tiles = 0, vao = 0, buffer = 0, texture = 0;
    GLsizei vertices = 0;
    unsigned frontIndex = 0;
    unsigned sweepStyle = 0;

    explicit FrostedTiles(bool useHexagons) : hexagons(useHexagons) {}

    void prepare(bool capture) override {
        frostedTiles::desktop = capture ? captureDesktopSnapshot() : previewDesktopSnapshot();
        frostedTiles::captured = capture;
    }

    void prepareCarousel(const std::string& name) override {
        if (name.empty()) { prepare(false); return; }
        enableDesktopDpiAwareness();
        frostedTiles::desktop = readDesktopSnapshot(name);
        frostedTiles::captured = true;
    }

    void init() override {
        static const char* sky = R"(#version 450 core
in vec2 uv; out vec4 col;
uniform sampler2D desktopImage;
uniform vec4 desktopRegion;
void main() {
    vec2 coords = desktopRegion.xy + vec2(uv.x, 1.0 - uv.y) * desktopRegion.zw;
    col = vec4(texture(desktopImage, coords).rgb, 1.0);
})";
        static const char* vertex = R"(#version 450 core
layout(location = 0) in vec2 position;
layout(location = 1) in vec2 barycentric;
layout(location = 2) in float kind;
layout(location = 3) in vec2 center;
uniform vec2 res;
uniform float scale;
out vec2 bary;
flat out float tileKind;
flat out vec2 tileCenter;
void main() {
    gl_Position = vec4(position * scale * vec2(2.0 * res.y / res.x, 2.0), 0.0, 1.0);
    bary = barycentric;
    tileKind = kind;
    tileCenter = center;
})";
        static const char* fragment = R"(#version 450 core
in vec2 bary;
flat in float tileKind;
flat in vec2 tileCenter;
out vec4 col;
uniform float elapsed;
uniform vec2 res;
uniform sampler2D desktopImage;
uniform vec4 desktopRegion;
uniform vec4 fronts;
uniform int hexagons;
uniform int sweepStyle;
float sweepDistance(vec2 position, vec2 direction) {
    if (sweepStyle == 1) return length(position + 0.85 * direction) / 1.85;
    float distance = 0.5 + 0.5 * dot(position, direction);
    if (sweepStyle == 2) {
        vec2 perpendicular = vec2(-direction.y, direction.x);
        distance += 0.14 * sin(9.0 * dot(position, perpendicular));
    }
    return distance;
}
void main() {
    float first = sweepDistance(tileCenter, fronts.xy);
    float second = sweepDistance(tileCenter, fronts.zw);
    float birth = 34.0 * clamp(min(first, second), 0.0, 1.0);
    float appear = smoothstep(birth, birth + 1.8, elapsed);
    vec2 local = gl_FragCoord.xy / res;
    vec2 coords = desktopRegion.xy + vec2(local.x, 1.0 - local.y) * desktopRegion.zw;
    vec2 texel = 1.0 / vec2(textureSize(desktopImage, 0));
    vec2 lo = desktopRegion.xy + texel * 0.5;
    vec2 hi = max(lo, desktopRegion.xy + desktopRegion.zw - texel * 0.5);
    vec3 blurred = vec3(0.0);
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x)
            blurred += texture(desktopImage, clamp(coords + vec2(x, y) * texel * 8.0, lo, hi)).rgb;
    blurred /= 9.0;
    float luminance = dot(blurred, vec3(0.2126, 0.7152, 0.0722));
    vec2 cell = floor(tileCenter * 48.0 + 0.5);
    float choice = fract(sin(dot(cell, vec2(127.1, 311.7))) * 43758.5453);
    vec3 blue = vec3(0.26, 0.64, 0.84);
    vec3 teal = vec3(0.26, 0.78, 0.70);
    vec3 violet = vec3(0.65, 0.48, 0.83);
    vec3 tint = mix(blue, teal, smoothstep(0.0, 0.55, choice));
    tint = mix(tint, violet, smoothstep(0.55, 1.0, choice));
    vec3 fill = mix(vec3(luminance), tint, 0.72) * mix(0.94, 1.0, tileKind);
    float edge = hexagons != 0 ? bary.x : min(bary.y, 1.0 - bary.x - bary.y);
    float interior = smoothstep(0.0, max(fwidth(edge) * 1.4, 0.00001), edge);
    vec3 outline = vec3(0.42, 0.50, 0.59);
    col = vec4(mix(outline, fill, interior), appear);
})";
        background = buildProgram(kFullscreenVS, sky);
        tiles = buildProgram(vertex, fragment);
        GLint maxSize = 0;
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxSize);
        if (frostedTiles::desktop.width > maxSize || frostedTiles::desktop.height > maxSize)
            desktopSnapshotError("The desktop is larger than the GPU's maximum texture size.");
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, frostedTiles::desktop.width, frostedTiles::desktop.height, 0,
                     GL_BGRA, GL_UNSIGNED_BYTE, frostedTiles::desktop.pixels.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        std::vector<frostedTiles::Vertex> data;
        const float bary[][2] = {{1, 0}, {0, 1}, {0, 0}};
        if (hexagons) {
            auto cells = hexagonalTiles::makePatch();
            data.reserve(cells.size() * 18);
            for (const auto& cell : cells) {
                for (int face = 0; face < 6; ++face) {
                    double a = face * hexagonalTiles::pi / 3.0;
                    double b = (face + 1) * hexagonalTiles::pi / 3.0;
                    double x[] = {cell.x, cell.x + hexagonalTiles::radius * std::cos(a),
                                  cell.x + hexagonalTiles::radius * std::cos(b)};
                    double y[] = {cell.y, cell.y + hexagonalTiles::radius * std::sin(a),
                                  cell.y + hexagonalTiles::radius * std::sin(b)};
                    for (int i = 0; i < 3; ++i)
                        data.push_back({float(x[i]), float(y[i]), bary[i][0], bary[i][1],
                                        1.0f, float(cell.x), float(cell.y)});
                }
            }
        } else {
            auto patch = penrose::makePatch();
            data.reserve(patch.size() * 3);
            for (const auto& triangle : patch) {
                auto center = (triangle.b + triangle.c) * 0.5;
                const penrose::Point points[] = {triangle.a, triangle.b, triangle.c};
                for (int i = 0; i < 3; ++i)
                    data.push_back({float(points[i].x), float(points[i].y), bary[i][0], bary[i][1],
                                    float(triangle.kind), float(center.x), float(center.y)});
            }
        }
        vertices = GLsizei(data.size());
        glGenVertexArrays(1, &vao);
        glBindVertexArray(vao);
        glGenBuffers(1, &buffer);
        glBindBuffer(GL_ARRAY_BUFFER, buffer);
        glBufferData(GL_ARRAY_BUFFER, data.size() * sizeof(frostedTiles::Vertex), data.data(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(frostedTiles::Vertex), (void*)offsetof(frostedTiles::Vertex, x));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(frostedTiles::Vertex), (void*)offsetof(frostedTiles::Vertex, baryA));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(frostedTiles::Vertex), (void*)offsetof(frostedTiles::Vertex, kind));
        glEnableVertexAttribArray(3);
        glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, sizeof(frostedTiles::Vertex), (void*)offsetof(frostedTiles::Vertex, centerX));
        static unsigned sequence = 0;
        static const unsigned offset = []() {
            LARGE_INTEGER counter;
            if (!QueryPerformanceCounter(&counter)) desktopSnapshotError("Could not initialize the frost animation.");
            uint64_t seed = uint64_t(counter.QuadPart) ^ uint64_t(GetCurrentProcessId());
            seed ^= seed >> 30; seed *= 0xbf58476d1ce4e5b9ULL;
            seed ^= seed >> 27; seed *= 0x94d049bb133111ebULL;
            seed ^= seed >> 31;
            return unsigned(seed % 24);
        }();
        unsigned selection = (offset + sequence++) % 24;
        frontIndex = selection / 3;
        sweepStyle = selection % 3;
    }

    void frame(double t, int w, int h) override {
        if (w <= 0 || h <= 0) return;
        float aspect = float(w) / h;
        float scale = 1.05f * std::hypot(aspect * 0.5f, 0.5f) / float(std::cos(penrose::pi / 10.0));
        auto region = desktopRegionForWindow(frostedTiles::desktop, frostedTiles::captured, w, h);
        glViewport(0, 0, w, h);
        glBindVertexArray(vao);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);
        glUseProgram(background);
        glUniform1i(glGetUniformLocation(background, "desktopImage"), 0);
        glUniform4fv(glGetUniformLocation(background, "desktopRegion"), 1, region.data());
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glUseProgram(tiles);
        glUniform2f(glGetUniformLocation(tiles, "res"), float(w), float(h));
        glUniform1f(glGetUniformLocation(tiles, "scale"), scale);
        glUniform1f(glGetUniformLocation(tiles, "elapsed"), float(t));
        double angle = frontIndex * penrose::pi / 4.0;
        glUniform4f(glGetUniformLocation(tiles, "fronts"), float(std::cos(angle)), float(std::sin(angle)),
                    float(std::cos(angle + 3.0 * penrose::pi / 4.0)),
                    float(std::sin(angle + 3.0 * penrose::pi / 4.0)));
        glUniform1i(glGetUniformLocation(tiles, "hexagons"), hexagons ? 1 : 0);
        glUniform1i(glGetUniformLocation(tiles, "sweepStyle"), int(sweepStyle));
        glUniform1i(glGetUniformLocation(tiles, "desktopImage"), 0);
        glUniform4fv(glGetUniformLocation(tiles, "desktopRegion"), 1, region.data());
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDrawArrays(GL_TRIANGLES, 0, vertices);
        glDisable(GL_BLEND);
    }
};
