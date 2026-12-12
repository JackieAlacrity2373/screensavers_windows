#define g_vizName attractorName
#define createViz createAttractor
#include "../viz/attractor.cpp"
#undef g_vizName
#undef createViz
#include <cassert>
#include <windows.h>

const char* g_vizName = "Attractor GPU test";

struct Test : Viz {
    void init() override {
        V attractor;
        attractor.init();
        attractor.frame(1.0, 1920, 1080);
        assert(attractor.W == 1600 && attractor.H == 900);
        glBindFramebuffer(GL_FRAMEBUFFER, attractor.target);
        assert(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);

        attractor.frame(2.0, 3840, 2160);
        assert(attractor.W == 1600 && attractor.H == 900);
        assert(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        assert(glGetError() == GL_NO_ERROR);
        ExitProcess(0);
    }
    void frame(double, int, int) override {}
};

Viz* createViz() { return new Test; }
