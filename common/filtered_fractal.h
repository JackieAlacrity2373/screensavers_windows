#pragma once
#include "fractal.h"
#include <windows.h>
#include <algorithm>
#include <cstdlib>

template <typename Base>
struct FilteredFractal : Base {
    GLuint target = 0, image = 0, present = 0;
    int renderW = 0, renderH = 0;

    ~FilteredFractal() override {
        if (target) glDeleteFramebuffers(1, &target);
        if (image) glDeleteTextures(1, &image);
        if (present) glDeleteProgram(present);
    }

    void init() override {
        Base::init();
        static const char* filtered = R"(#version 450 core
in vec2 uv;
out vec4 col;
uniform sampler2D image;
void main() {
    vec2 d = 0.5 / vec2(textureSize(image, 0));
    col = 0.25 * (texture(image, uv + vec2(-d.x, -d.y)) +
                  texture(image, uv + vec2( d.x, -d.y)) +
                  texture(image, uv + vec2(-d.x,  d.y)) +
                  texture(image, uv + vec2( d.x,  d.y)));
})";
        present = buildProgram(kFullscreenVS, filtered);
        glGenFramebuffers(1, &target);
        glGenTextures(1, &image);
        if (!target || !image) renderError();
        glBindTexture(GL_TEXTURE_2D, image);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }

    [[noreturn]] void renderError() {
        const char* message = "Could not create the fractal render target.";
        OutputDebugStringA(message);
        if (!std::getenv("VIZ_NO_DIALOG")) MessageBoxA(nullptr, message, g_vizName, MB_OK | MB_ICONERROR);
        ExitProcess(1);
    }

    void frame(double t, int w, int h) override {
        if (w <= 0 || h <= 0) return;
        int rw = std::max(1, w * 3 / 4), rh = std::max(1, h * 3 / 4);
        glBindFramebuffer(GL_FRAMEBUFFER, target);
        if (rw != renderW || rh != renderH) {
            renderW = rw; renderH = rh;
            glBindTexture(GL_TEXTURE_2D, image);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, rw, rh, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, image, 0);
            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) renderError();
        }
        Base::frame(t, rw, rh);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, w, h);
        glUseProgram(present);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, image);
        glUniform1i(glGetUniformLocation(present, "image"), 0);
        glBindVertexArray(this->vao);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
};
