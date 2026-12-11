#include "common.h"
#include "rule110.h"
#include <algorithm>
#include <cmath>
#include <vector>

const char* g_vizName = "Rule 110";

struct Rule110 : Viz {
    GLuint program = 0, vao = 0, texture = 0;
    void init() override {
        static const char* fragment = R"(#version 450 core
in vec2 uv; out vec4 col;
uniform sampler2D cells;
uniform vec2 res; uniform float time, visibleRows, opacity;
void main() {
    vec2 grid = vec2(textureSize(cells, 0));
    vec2 centered = gl_FragCoord.xy - 0.5 * res, extent = res;
    if (res.x < res.y) { centered = vec2(centered.y, -centered.x); extent = res.yx; }
    float cellSize = min(extent.x * 0.94 / grid.x, extent.y * 0.88 / grid.y);
    vec2 pos = vec2(centered.x, -centered.y) / cellSize + 0.5 * grid;
    vec2 cell = floor(pos);
    float alive = 0.0;
    if (all(greaterThanEqual(cell, vec2(0))) && all(lessThan(cell, grid)) && cell.y < visibleRows)
        alive = texelFetch(cells, ivec2(cell), 0).r;
    vec2 local = abs(fract(pos) - 0.5);
    float shape = 1.0 - smoothstep(0.37, 0.50, max(local.x, local.y));
    float wave = 0.5 + 0.5 * sin(cell.x * 0.018 + cell.y * 0.025 - time * 0.2);
    vec3 tint = mix(vec3(0.25, 0.49, 0.82), vec3(0.82, 0.40, 0.58), wave);
    col = vec4(vec3(0.012, 0.018, 0.035) + alive * shape * tint * opacity, 1.0);
})";
        program = buildProgram(kFullscreenVS, fragment);
        glGenVertexArrays(1, &vao);
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        auto pixels = rule110::pattern();
        for (auto& p : pixels) p *= 255;
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, rule110::width, rule110::height,
                     0, GL_RED, GL_UNSIGNED_BYTE, pixels.data());
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    }
    void frame(double t, int w, int h) override {
        if (w <= 0 || h <= 0) return;
        constexpr double growth = (rule110::height - 24.0) / 10.0;
        constexpr double cycle = growth + 5.0;
        double phase = std::fmod(t, cycle);
        float rows = float(std::min<double>(rule110::height, 24.0 + phase * 10.0));
        float opacity = float(std::min({1.0, phase / 1.2, (cycle - phase) / 2.0}));
        glViewport(0, 0, w, h);
        glBindVertexArray(vao);
        glUseProgram(program);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);
        glUniform1i(glGetUniformLocation(program, "cells"), 0);
        glUniform2f(glGetUniformLocation(program, "res"), float(w), float(h));
        glUniform1f(glGetUniformLocation(program, "time"), float(t));
        glUniform1f(glGetUniformLocation(program, "visibleRows"), rows);
        glUniform1f(glGetUniformLocation(program, "opacity"), opacity);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
};
Viz* createViz() { return new Rule110; }
