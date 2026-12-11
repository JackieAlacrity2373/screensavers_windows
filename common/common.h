#pragma once
#include <glad/gl.h>
#include <string>

// One instance is created per monitor window; each has its own GL context.
struct Viz {
    virtual ~Viz() {}
    virtual void prepare(bool captureDesktop) { (void)captureDesktop; }
    virtual void prepareCarousel(const std::string&) { prepare(false); }
    virtual void init() = 0;
    virtual void frame(double t, int w, int h) = 0;  // t = seconds since start
    virtual bool navigate(int) { return false; }
    virtual void childStarted(unsigned long) {}
    virtual void childComplete(unsigned long) {}
    virtual bool complete() const { return false; }
    virtual bool ownsPresentation() const { return false; }
    virtual bool supportsScreenshot() const { return true; }
};

constexpr unsigned int carouselCompleteMessage = 0x8001;
constexpr unsigned int carouselStartedMessage = 0x8002;

Viz* createViz();               // implemented by each visualizer
extern const char* g_vizName;   // display name, implemented by each visualizer

GLuint buildProgram(const char* vs, const char* fs);
GLuint buildCompute(const char* cs);
extern const char* kFullscreenVS;  // fullscreen triangle, outputs vec2 uv in [0,1]

// Base for visualizers that are a single fragment shader.
struct FragViz : Viz {
    GLuint prog = 0, vao = 0;
    virtual const char* fragmentSource() = 0;
    virtual void setUniforms(double t, int w, int h) = 0;
    void init() override;
    void frame(double t, int w, int h) override;
};
