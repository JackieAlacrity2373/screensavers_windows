#define g_vizName penroseName
#define createViz createPenrose
#include "../viz/penrose.cpp"
#undef g_vizName
#undef createViz
#include <cstdio>

const char* g_vizName = "Penrose GPU test";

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
            failTest("Could not create the Penrose test framebuffer.");

        unsigned previousIndex = 0, previousStyle = 0;
        for (bool hexagons : {false, true}) {
            FrostedTiles frost(hexagons);
            frost.prepare(false);
            frost.init();
            if (hexagons && frost.frontIndex == previousIndex && frost.sweepStyle == previousStyle)
                failTest("Separate instances did not vary their sweep.");
            previousIndex = frost.frontIndex;
            previousStyle = frost.sweepStyle;
            auto render = [&](double time) {
                std::vector<unsigned char> pixels(width * height * 4);
                frost.frame(time, width, height);
                glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
                return pixels;
            };
            const size_t count = width * height;
            std::vector<unsigned char> firstPartial, straightPartial, circularPartial;
            for (unsigned style = 0; style < 3; ++style) {
                frost.sweepStyle = style;
                for (unsigned direction = 0; direction < 8; ++direction) {
                    frost.frontIndex = direction;
                    auto initial = render(0);
                    auto partial = render(10);
                    auto complete = render(40);
                    auto held = render(70);
                    if (complete != held) failTest("Completed tiles did not stay visible.");
                    size_t partialChanged = 0, completeChanged = 0, colored = 0, varied = 0;
                    for (size_t i = 0; i < initial.size(); i += 4) {
                        if (std::abs(int(initial[i]) - int(partial[i])) > 2) ++partialChanged;
                        if (std::abs(int(initial[i]) - int(complete[i])) > 2) ++completeChanged;
                        if (std::abs(int(complete[i]) - int(complete[i + 2])) > 5) ++colored;
                        if (!firstPartial.empty() && std::abs(int(firstPartial[i]) - int(partial[i])) > 2) ++varied;
                    }
                    if (partialChanged < count / 100 || partialChanged > count * 8 / 10)
                        failTest("Tiles did not progressively frost the desktop.");
                    if (completeChanged < count * 9 / 10)
                        failTest("The frost did not cover the desktop.");
                    if (colored < count / 2) failTest("Tiles did not receive individual colors.");
                    if (direction == 1 && style == 0 && varied < count / 20)
                        failTest("Reveal directions did not change.");
                    if (direction == 0 && style > 0) {
                        size_t styleChanged = 0, circularChanged = 0;
                        for (size_t i = 0; i < partial.size(); i += 4) {
                            if (std::abs(int(straightPartial[i]) - int(partial[i])) > 2) ++styleChanged;
                            if (style == 2 && std::abs(int(circularPartial[i]) - int(partial[i])) > 2) ++circularChanged;
                        }
                        if (styleChanged < count / 20) failTest("Sweep styles are not visibly different.");
                        if (style == 2 && circularChanged < count / 20)
                            failTest("Circular and wavy sweeps are not visibly different.");
                    }
                    if (direction == 0) {
                        firstPartial = partial;
                        if (style == 0) straightPartial = partial;
                        if (style == 1) circularPartial = partial;
                        double aspect = double(width) / height;
                        double scale = 1.05 * std::hypot(aspect * 0.5, 0.5) / std::cos(penrose::pi / 10.0);
                        size_t left = 0, diagonal = 0;
                        for (int y = 0; y < height; ++y) for (int x = 0; x < width; ++x) {
                            double px = ((x + 0.5) / width - 0.5) * aspect / scale;
                            double py = ((y + 0.5) / height - 0.5) / scale;
                            size_t i = size_t(y * width + x) * 4;
                            bool changed = std::abs(int(initial[i]) - int(partial[i])) > 2;
                            if (changed && px < -0.55 && std::abs(py) < 0.08) ++left;
                            if (changed && px > 0.50 && py < -0.22) ++diagonal;
                        }
                        if (left < 100 || diagonal < 100)
                            failTest("Side and diagonal fronts did not appear together.");
                    }
                }
            }
            std::vector<unsigned char> solid((size_t)frostedTiles::desktop.width * frostedTiles::desktop.height * 4, 0);
            glBindTexture(GL_TEXTURE_2D, frost.texture);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, frostedTiles::desktop.width, frostedTiles::desktop.height,
                            GL_BGRA, GL_UNSIGNED_BYTE, solid.data());
            auto dark = render(70);
            std::fill(solid.begin(), solid.end(), 255);
            glBindTexture(GL_TEXTURE_2D, frost.texture);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, frostedTiles::desktop.width, frostedTiles::desktop.height,
                            GL_BGRA, GL_UNSIGNED_BYTE, solid.data());
            auto light = render(70);
            long long difference = 0;
            for (size_t i = 0; i < dark.size(); i += 4) difference += int(light[i]) - int(dark[i]);
            if (difference < static_cast<long long>(count) * 30)
                failTest("The frosted tiles did not reflect the underlying desktop.");
        }
        ExitProcess(0);
    }
    void frame(double, int, int) override {}
};

Viz* createViz() { return new Test; }
