#include "common.h"
#include "rule90.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

const char* g_vizName = "Rule 90 Pyramid";

namespace {
struct Vertex { float x, y, z, u, v; };
constexpr Vertex vertices[] = {
    {0,1.15f,0,.5f,0}, {-1,-.85f,1,0,1}, {1,-.85f,1,1,1},
    {0,1.15f,0,.5f,0}, {1,-.85f,1,0,1}, {1,-.85f,-1,1,1},
    {0,1.15f,0,.5f,0}, {1,-.85f,-1,0,1}, {-1,-.85f,-1,1,1},
    {0,1.15f,0,.5f,0}, {-1,-.85f,-1,0,1}, {-1,-.85f,1,1,1},
    {-1,-.85f,1,0,0}, {1,-.85f,1,1,0}, {1,-.85f,-1,1,1},
    {-1,-.85f,1,0,0}, {1,-.85f,-1,1,1}, {-1,-.85f,-1,0,1}
};
}

struct Pyramid : Viz {
    GLuint background = 0, faces = 0, vao = 0, buffer = 0, texture = 0;
    void init() override {
        static const char* sky = R"(#version 450 core
in vec2 uv; out vec4 col;
uniform vec2 res; uniform float time;
float hash21(vec2 p) { p=fract(p*vec2(123.34,456.21)); p+=dot(p,p+45.32); return fract(p.x*p.y); }
void main() {
    vec2 p = (uv - 0.5) * res / min(res.x,res.y);
    float glow = exp(-dot(p,p)*3.0);
    vec2 grid = p*135.0, cell = floor(grid);
    vec2 d = fract(grid)-vec2(hash21(cell),hash21(cell+5.0));
    float stars = step(0.994,hash21(cell+23.0))*exp(-dot(d,d)*70.0);
    col = vec4(vec3(0.012,0.017,0.040)+glow*vec3(0.030,0.024,0.065)
               +stars*vec3(0.20,0.22,0.30),1.0);
})";
        static const char* vertex = R"(#version 450 core
layout(location=0) in vec3 position;
layout(location=1) in vec2 texcoord;
uniform vec2 res; uniform float angle;
out vec2 uvFace;
void main() {
    float c=cos(angle), s=sin(angle);
    vec3 p=vec3(c*position.x+s*position.z,position.y,-s*position.x+c*position.z);
    float tilt=-0.36;
    p=vec3(p.x,cos(tilt)*p.y-sin(tilt)*p.z,sin(tilt)*p.y+cos(tilt)*p.z+5.0);
    gl_Position=vec4(p.xy * 3.0 * min(res.x,res.y)/res, 1.01*p.z-0.201, p.z);
    uvFace=texcoord;
})";
        static const char* fragment = R"(#version 450 core
in vec2 uvFace; out vec4 col;
uniform sampler2D cells; uniform float time; uniform int base;
void main() {
    if (base != 0) { col=vec4(0.025,0.032,0.075,1.0); return; }
    float pattern=texture(cells,uvFace).r;
    vec3 tint=0.57+0.27*cos(6.2831853*(uvFace.y*0.55+time*0.018+vec3(0.52,0.27,0.02)));
    vec3 surface=vec3(0.025,0.030,0.070);
    col=vec4(surface+sqrt(pattern)*tint*0.9,1.0);
})";
        background = buildProgram(kFullscreenVS, sky);
        faces = buildProgram(vertex, fragment);
        glGenVertexArrays(1, &vao);
        glBindVertexArray(vao);
        glGenBuffers(1, &buffer);
        glBindBuffer(GL_ARRAY_BUFFER, buffer);
        glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)(3 * sizeof(float)));
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        auto pixels = rule90::pattern();
        for (auto& p : pixels) p *= 255;
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, rule90::width, rule90::height,
                     0, GL_RED, GL_UNSIGNED_BYTE, pixels.data());
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glGenerateMipmap(GL_TEXTURE_2D);
    }
    void frame(double t, int w, int h) override {
        if (w <= 0 || h <= 0) return;
        float angle = float(std::fmod(t * 0.22, 6.283185307179586));
        float c = std::cos(angle), s = std::sin(angle);
        std::array<int, 5> order = {0,1,2,3,4};
        auto depth = [c,s](int face) {
            int first = face == 4 ? 12 : face * 3;
            int count = face == 4 ? 6 : 3;
            float total = 0.0f;
            for (int i = first; i < first + count; ++i) {
                const auto& p = vertices[i];
                total += std::sin(-0.36f)*p.y + std::cos(-0.36f)*(-s*p.x+c*p.z);
            }
            return total / count;
        };
        std::sort(order.begin(), order.end(), [&](int a, int b) { return depth(a) > depth(b); });
        glViewport(0, 0, w, h);
        glBindVertexArray(vao);
        glUseProgram(background);
        glUniform2f(glGetUniformLocation(background, "res"), float(w), float(h));
        glUniform1f(glGetUniformLocation(background, "time"), float(t));
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glUseProgram(faces);
        glUniform2f(glGetUniformLocation(faces, "res"), float(w), float(h));
        glUniform1f(glGetUniformLocation(faces, "time"), float(t));
        glUniform1f(glGetUniformLocation(faces, "angle"), angle);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);
        glUniform1i(glGetUniformLocation(faces, "cells"), 0);
        for (int face : order) {
            glUniform1i(glGetUniformLocation(faces, "base"), face == 4);
            glDrawArrays(GL_TRIANGLES, face == 4 ? 12 : face * 3, face == 4 ? 6 : 3);
        }
    }
};
Viz* createViz() { return new Pyramid; }
