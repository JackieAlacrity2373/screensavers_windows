#include "common.h"
#include "rule90.h"
#include <cmath>
#include <vector>

const char* g_vizName = "Rule 90";

namespace {
constexpr double initialRows = 32.0;
constexpr double rowsPerSecond = 10.0;
constexpr double holdSeconds = 3.0;
constexpr double fadeSeconds = 2.0;
constexpr double growthSeconds = (rule90::height - initialRows) / rowsPerSecond;
constexpr double cycleSeconds = growthSeconds + holdSeconds + fadeSeconds;
}

struct Rule90 : Viz {
    GLuint program = 0, vao = 0, texture = 0;

    void init() override {
        static const char* fragment = R"(#version 450 core
in vec2 uv; out vec4 col;
uniform sampler2D cells;
uniform vec2 res;
uniform float time, visibleRows, opacity;
const vec2 gridSize = vec2(511.0, 256.0);
float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}
void main() {
    vec2 screen = gl_FragCoord.xy / res;
    vec2 centered = gl_FragCoord.xy - 0.5 * res;
    vec2 extent = res;
    if (res.x < res.y) {
        centered = vec2(centered.y, -centered.x);
        extent = res.yx;
    }
    float cellSize = min(extent.x * 0.90 / gridSize.x, extent.y * 0.84 / gridSize.y);
    vec2 coord = vec2(centered.x, -centered.y) / cellSize + 0.5 * gridSize;
    vec2 cell = floor(coord);
    float vignette = 1.0 - 0.45 * length(screen - 0.5);
    float ambient = 0.5 + 0.5 * sin(screen.x * 3.0 + screen.y * 2.0 + time * 0.07);
    vec3 background = vec3(0.012, 0.019, 0.035) * vignette
                    + ambient * vec3(0.007, 0.006, 0.014);
    float alive = 0.0;
    if (all(greaterThanEqual(cell, vec2(0.0))) && all(lessThan(cell, gridSize)) && cell.y < visibleRows) {
        alive = texelFetch(cells, ivec2(cell), 0).r;
    }
    vec2 local = abs(fract(coord) - 0.5);
    float shape = 1.0 - smoothstep(0.36, 0.50, max(local.x, local.y));
    float shimmer = 0.84 + 0.16 * sin(cell.y * 0.045 - time * 0.7);
    float colorPhase = cell.y / gridSize.y * 0.7 + time * 0.014;
    vec3 color = 0.56 + 0.30 * cos(6.2831853 * (colorPhase + vec3(0.52, 0.27, 0.02)));
    float leading = exp(-abs(visibleRows - cell.y) * 0.16);
    color *= (0.65 + 0.30 * shimmer + 0.18 * leading);
    col = vec4(background + alive * shape * color * opacity, 1.0);
})";
        program = buildProgram(kFullscreenVS, fragment);
        glGenVertexArrays(1, &vao);
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        std::vector<uint8_t> pixels = rule90::pattern();
        for (auto& pixel : pixels) pixel *= 255;
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, rule90::width, rule90::height,
                     0, GL_RED, GL_UNSIGNED_BYTE, pixels.data());
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    }

    void frame(double t, int w, int h) override {
        if (w <= 0 || h <= 0) return;
        double phase = std::fmod(t, cycleSeconds);
        double rows = std::min<double>(rule90::height, initialRows + phase * rowsPerSecond);
        double fadeIn = std::min(1.0, phase / 1.2);
        double fadeOut = std::min(1.0, std::max(0.0, (cycleSeconds - phase) / fadeSeconds));
        glViewport(0, 0, w, h);
        glBindVertexArray(vao);
        glUseProgram(program);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);
        glUniform1i(glGetUniformLocation(program, "cells"), 0);
        glUniform2f(glGetUniformLocation(program, "res"), float(w), float(h));
        glUniform1f(glGetUniformLocation(program, "time"), float(t));
        glUniform1f(glGetUniformLocation(program, "visibleRows"), float(rows));
        glUniform1f(glGetUniformLocation(program, "opacity"), float(fadeIn * fadeOut));
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
};

Viz* createViz() { return new Rule90; }
