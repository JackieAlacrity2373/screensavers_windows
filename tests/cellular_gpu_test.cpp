#define g_vizName lifeName
#define createViz createLife
#include "../viz/life.cpp"
#undef g_vizName
#undef createViz
#define g_vizName cyclicName
#define createViz createCyclic
#include "../viz/cyclic_automata.cpp"
#undef g_vizName
#undef createViz
#define g_vizName leniaName
#define createViz createLenia
#include "../viz/lenia.cpp"
#undef g_vizName
#undef createViz
#include <windows.h>
#include <cmath>
#include <cstdio>

const char* g_vizName = "Cellular GPU tests";

[[noreturn]] void failTest(const char* message) {
    OutputDebugStringA(message);
    std::fprintf(stderr, "%s\n", message);
    ExitProcess(1);
}

std::vector<float> step(CellularGrid& grid, const std::vector<float>& input) {
    int w = grid.gridWidth(), h = grid.gridHeight();
    glBindTexture(GL_TEXTURE_2D, grid.textures[0]);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, GL_RED, GL_FLOAT, input.data());
    glUseProgram(grid.simulation);
    glUniform2i(glGetUniformLocation(grid.simulation, "size"), w, h);
    grid.setSimulationUniforms();
    glBindImageTexture(0, grid.textures[0], 0, GL_FALSE, 0, GL_READ_ONLY, GL_R32F);
    glBindImageTexture(1, grid.textures[1], 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_R32F);
    glDispatchCompute((w + 15) / 16, (h + 15) / 16, 1);
    glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT | GL_TEXTURE_UPDATE_BARRIER_BIT);
    std::vector<float> output(w * h);
    glBindTexture(GL_TEXTURE_2D, grid.textures[1]);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RED, GL_FLOAT, output.data());
    return output;
}

struct Test : Viz {
    void init() override {
        Life life;
        life.init();
        int w = life.gridWidth(), h = life.gridHeight();
        std::mt19937 rng(44);
        std::vector<float> cells(w * h);
        for (auto& cell : cells) cell = rng() % 4 == 0 ? 1.0f : 0.0f;
        auto result = step(life, cells);
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
            int neighbors = 0;
            for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx)
                if (dx || dy) neighbors += int(cells[((y+dy+h)%h)*w+(x+dx+w)%w]);
            bool expected = neighbors == 3 || (cells[y*w+x] > 0.5f && neighbors == 2);
            if (result[y*w+x] != float(expected)) failTest("Life GPU rule mismatch");
        }

        Cyclic cyclic;
        cyclic.init();
        w = cyclic.gridWidth(); h = cyclic.gridHeight();
        cells.resize(w * h);
        for (auto& cell : cells) cell = float(rng() % 12);
        result = step(cyclic, cells);
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
            int state = int(cells[y*w+x]), successor = (state + 1) % 12, count = 0;
            for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx)
                if (dx || dy) count += int(cells[((y+dy+h)%h)*w+(x+dx+w)%w]) == successor;
            if (result[y*w+x] != float(count ? successor : state))
                failTest("Cyclic GPU rule mismatch");
        }
        int initialTexture = cyclic.current;
        cyclic.frame(0.0, 320, 240);
        cyclic.frame(0.2, 320, 240);
        if (cyclic.current != initialTexture) failTest("Cyclic simulation stepped too early");
        float blend = 0.0f;
        glGetUniformfv(cyclic.display, glGetUniformLocation(cyclic.display, "interpolation"), &blend);
        if (std::abs(blend - 0.2f) > 0.0001f) failTest("Cyclic interpolation timing mismatch");
        cyclic.frame(0.34, 320, 240);
        if (cyclic.current != initialTexture) failTest("Cyclic simulation stepped too early");
        cyclic.frame(0.56, 320, 240);
        cyclic.frame(0.80, 320, 240);
        cyclic.frame(1.01, 320, 240);
        if (cyclic.current == initialTexture || cyclic.accumulated > 0.02)
            failTest("Cyclic simulation did not advance once per second");

        Lenia lenia;
        lenia.init();
        w = lenia.gridWidth(); h = lenia.gridHeight();
        cells = lenia.initialState();
        result = step(lenia, cells);
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
            float sum = 0.0f;
            for (int dy = -10; dy <= 10; ++dy) for (int dx = -10; dx <= 10; ++dx)
                sum += lenia.kernel[(dy+10)*21+dx+10] * cells[((y+dy+h)%h)*w+(x+dx+w)%w];
            float a = (sum - 0.15f) / 0.02f;
            float expected = std::clamp(cells[y*w+x] + 0.1f * (2.0f * std::exp(-0.5f*a*a) - 1.0f), 0.0f, 1.0f);
            if (std::abs(result[y*w+x] - expected) > 0.00005f)
                failTest("Lenia GPU rule mismatch");
        }
        ExitProcess(0);
    }
    void frame(double, int, int) override {}
};
Viz* createViz() { return new Test; }
