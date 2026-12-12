#pragma once
#include "common.h"
#include <algorithm>
#include <vector>

struct CellularGrid : Viz {
    GLuint simulation = 0, display = 0, vao = 0, textures[2] = {};
    int current = 0;
    double previous = -1.0, accumulated = 0.0, elapsed = 0.0;
    std::vector<float> initial;

    virtual int gridWidth() const = 0;
    virtual int gridHeight() const = 0;
    virtual double stepsPerSecond() const = 0;
    virtual double resetSeconds() const { return 0.0; }
    virtual int warmupSteps() const { return 0; }
    virtual bool smoothDisplay() const { return false; }
    virtual const char* simulationSource() const = 0;
    virtual const char* displaySource() const = 0;
    virtual std::vector<float> initialState() const = 0;
    virtual void setSimulationUniforms() {}

    void uploadInitial() {
        glMemoryBarrier(GL_TEXTURE_UPDATE_BARRIER_BIT);
        for (GLuint texture : textures) {
            glBindTexture(GL_TEXTURE_2D, texture);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, gridWidth(), gridHeight(),
                            GL_RED, GL_FLOAT, initial.data());
        }
        current = 0;
    }

    void simulateStep() {
        glBindImageTexture(0, textures[current], 0, GL_FALSE, 0, GL_READ_ONLY, GL_R32F);
        glBindImageTexture(1, textures[current ^ 1], 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_R32F);
        glDispatchCompute((gridWidth() + 15) / 16, (gridHeight() + 15) / 16, 1);
        glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT | GL_TEXTURE_FETCH_BARRIER_BIT);
        current ^= 1;
    }

    void init() override {
        simulation = buildCompute(simulationSource());
        display = buildProgram(kFullscreenVS, displaySource());
        glGenVertexArrays(1, &vao);
        initial = initialState();
        glGenTextures(2, textures);
        for (GLuint texture : textures) {
            glBindTexture(GL_TEXTURE_2D, texture);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, gridWidth(), gridHeight(),
                         0, GL_RED, GL_FLOAT, initial.data());
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, smoothDisplay() ? GL_LINEAR : GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, smoothDisplay() ? GL_LINEAR : GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        }
        if (warmupSteps() > 0) {
            glUseProgram(simulation);
            glUniform2i(glGetUniformLocation(simulation, "size"), gridWidth(), gridHeight());
            setSimulationUniforms();
            for (int i = 0; i < warmupSteps(); ++i) simulateStep();
        }
    }

    void frame(double t, int w, int h) override {
        if (w <= 0 || h <= 0) return;
        if (previous < 0.0) previous = t;
        double dt = std::clamp(t - previous, 0.0, 0.25);
        previous = t;
        elapsed += dt;
        if (resetSeconds() > 0.0 && elapsed >= resetSeconds()) {
            initial = initialState();
            uploadInitial();
            elapsed = 0.0;
            accumulated = 0.0;
        }
        accumulated += dt;
        double interval = 1.0 / stepsPerSecond();
        glUseProgram(simulation);
        glUniform2i(glGetUniformLocation(simulation, "size"), gridWidth(), gridHeight());
        setSimulationUniforms();
        while (accumulated >= interval) {
            simulateStep();
            accumulated -= interval;
        }
        float fade = 1.0f;
        if (resetSeconds() > 0.0)
            fade = float(std::min({1.0, elapsed / 2.0, (resetSeconds() - elapsed) / 2.0}));
        glViewport(0, 0, w, h);
        glBindVertexArray(vao);
        glUseProgram(display);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, textures[current]);
        glUniform1i(glGetUniformLocation(display, "cells"), 0);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, textures[current ^ 1]);
        glUniform1i(glGetUniformLocation(display, "previousCells"), 1);
        glUniform1f(glGetUniformLocation(display, "interpolation"), float(accumulated / interval));
        glUniform2f(glGetUniformLocation(display, "res"), float(w), float(h));
        glUniform1f(glGetUniformLocation(display, "time"), float(t));
        glUniform1f(glGetUniformLocation(display, "fade"), fade);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
};
