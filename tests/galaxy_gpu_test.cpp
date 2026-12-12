#define g_vizName galaxyName
#define createViz createGalaxy
#include "../viz/galaxy.cpp"
#undef g_vizName
#undef createViz
#include <cstdio>

const char* g_vizName = "Galaxy GPU test";

[[noreturn]] void failTest(const char* message) {
    std::fprintf(stderr, "%s\n", message);
    OutputDebugStringA(message);
    ExitProcess(1);
}

struct Test : Viz {
    void init() override {
        constexpr int width = 320, height = 180;
        GLuint framebuffer, image;
        glGenFramebuffers(1, &framebuffer);
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
        glGenTextures(1, &image);
        glBindTexture(GL_TEXTURE_2D, image);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, image, 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            failTest("Could not create the galaxy test framebuffer.");

        shared = new SharedGalaxy;
        shared->drives.resize(8);
        Galaxy galaxy;
        galaxy.init();
        auto render = [&](double time) {
            std::vector<unsigned char> pixels(width * height * 4);
            galaxy.frame(time, width, height);
            glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            return pixels;
        };
        auto empty = render(0);
        for (size_t count = 1; count <= 8; ++count) {
            shared->totalStars = 0;
            for (auto& drive : shared->drives) drive.clear();
            for (size_t arm = 0; arm < count; ++arm) {
                unsigned indexedArm = unsigned((arm * 3) % 8);
                for (int i = 0; i < 200; ++i)
                    shared->drives[arm].push_back(galaxyStar(i + 100, i + 1000, indexedArm, i * 128));
                colorGalaxyBySize(shared->drives[arm]);
                layoutGalaxyStars(shared->drives[arm], indexedArm, arm, count);
                shared->totalStars += shared->drives[arm].size();
            }
            ++shared->revision;
            galaxy.lastUpload = -1;
            auto populated = render(0);
            size_t changed = 0;
            for (size_t i = 0; i < empty.size(); i += 4)
                if (int(populated[i]) > int(empty[i]) + 3) ++changed;
            size_t expected = 200 * (count == 1 ? 2 : count);
            if (galaxy.uploaded != expected || changed < 300)
                failTest("Synthetic galaxy stars did not render for a drive count.");
        }
        ExitProcess(0);
    }
    void frame(double, int, int) override {}
};

Viz* createViz() { return new Test; }
