// Windows screensaver host: /s run, /p <hwnd> preview, /c configure, plus /w (windowed test)
// and /shot <file.bmp> <seconds> (render offscreen-ish and save a screenshot, for testing).
#include "common.h"
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <algorithm>
#define WGL_CONTEXT_MAJOR_VERSION_ARB 0x2091
#define WGL_CONTEXT_MINOR_VERSION_ARB 0x2092
#define WGL_CONTEXT_PROFILE_MASK_ARB 0x9126
#define WGL_CONTEXT_CORE_PROFILE_BIT_ARB 0x1
typedef HGLRC(WINAPI* PFNWGLCREATECONTEXTATTRIBSARB)(HDC, HGLRC, const int*);
typedef BOOL(WINAPI* PFNWGLSWAPINTERVALEXT)(int);

const char* kFullscreenVS = R"(#version 450 core
out vec2 uv;
void main() {
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    uv = p;
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
})";

static void fail(const char* title, const char* log) {
    char path[MAX_PATH]; GetTempPathA(MAX_PATH, path); strcat(path, "liquidviz.log");
    if (FILE* f = fopen(path, "a")) { fprintf(f, "[%s]\n%s\n", title, log); fclose(f); }
    if (!getenv("VIZ_NO_DIALOG")) MessageBoxA(nullptr, log, title, MB_OK | MB_ICONERROR);
    ExitProcess(1);
}

static GLuint compile(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { char log[4096]; glGetShaderInfoLog(s, sizeof log, nullptr, log); fail("Shader compile error", log); }
    return s;
}
static GLuint link(GLuint a, GLuint b) {
    GLuint p = glCreateProgram();
    glAttachShader(p, a); if (b) glAttachShader(p, b);
    glLinkProgram(p);
    GLint ok; glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) { char log[4096]; glGetProgramInfoLog(p, sizeof log, nullptr, log); fail("Program link error", log); }
    return p;
}
GLuint buildProgram(const char* vs, const char* fs) { return link(compile(GL_VERTEX_SHADER, vs), compile(GL_FRAGMENT_SHADER, fs)); }
GLuint buildCompute(const char* cs) { return link(compile(GL_COMPUTE_SHADER, cs), 0); }

void FragViz::init() {
    prog = buildProgram(kFullscreenVS, fragmentSource());
    glGenVertexArrays(1, &vao);
}
void FragViz::frame(double t, int w, int h) {
    glViewport(0, 0, w, h);
    glUseProgram(prog);
    setUniforms(t, w, h);
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

enum Mode { RUN, PREVIEW, WINDOWED, SHOT };
static Mode g_mode = RUN;
static HWND g_parent = nullptr;
static const char* g_shotFile = nullptr;
static double g_shotSeconds = 3;
static bool g_glLoaded = false;
static bool g_quit = false;
static HANDLE g_carouselStop = nullptr;
static bool g_carouselChild = false;
static std::string g_carouselDesktop;

static void matchParentDpiAwareness(HWND parent) {
    HMODULE user = GetModuleHandleW(L"user32.dll");
    using GetWindowContext = HANDLE(WINAPI*)(HWND);
    using GetThreadContext = HANDLE(WINAPI*)();
    using SetContext = BOOL(WINAPI*)(HANDLE);
    using EqualContexts = BOOL(WINAPI*)(HANDLE, HANDLE);
    auto getWindow = (GetWindowContext)GetProcAddress(user, "GetWindowDpiAwarenessContext");
    auto getThread = (GetThreadContext)GetProcAddress(user, "GetThreadDpiAwarenessContext");
    auto set = (SetContext)GetProcAddress(user, "SetProcessDpiAwarenessContext");
    auto equal = (EqualContexts)GetProcAddress(user, "AreDpiAwarenessContextsEqual");
    if (!getWindow || !getThread || !set || !equal) return;
    HANDLE context = getWindow(parent);
    if (!context && !IsWindow(parent)) ExitProcess(0);
    if (!context || (!set(context) && !equal(getThread(), context)))
        fail("Carousel error", "Could not match the parent window's DPI awareness.");
}

struct Win { HWND hwnd; HDC dc; HGLRC rc; Viz* viz; int w, h; };
static std::vector<Win> g_wins;
static POINT g_initialMouse; static bool g_haveMouse = false;
static ULONGLONG g_mouseReadyAt = 0;

static void initializeMousePosition() {
    if (g_mode == RUN && !g_haveMouse && GetTickCount64() >= g_mouseReadyAt) {
        if (!GetCursorPos(&g_initialMouse)) fail("Mouse error", "Could not read the cursor position.");
        g_haveMouse = true;
    }
}

static GLADapiproc loadGL(const char* name) {
    void* p = (void*)wglGetProcAddress(name);
    if (!p || p == (void*)1 || p == (void*)2 || p == (void*)3 || p == (void*)-1) {
        static HMODULE m = LoadLibraryA("opengl32.dll");
        p = (void*)GetProcAddress(m, name);
    }
    return (GLADapiproc)p;
}

static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    bool interactiveExit = (g_mode == RUN);
    switch (m) {
    case WM_SYSCOMMAND:
        if ((wp & 0xFFF0) == SC_SCREENSAVE || (wp & 0xFFF0) == SC_MONITORPOWER) return 0;
        break;
    case WM_SETCURSOR:
        if (g_carouselChild && SendMessageA(g_parent, m, wp, lp)) return TRUE;
        if (g_mode == RUN) { SetCursor(nullptr); return TRUE; }
        break;
    case WM_KEYDOWN:
        if (g_carouselChild) {
            if (!PostMessageA(g_parent, m, wp, lp)) {
                if (IsWindow(g_parent)) fail("Carousel error", "Could not forward keyboard input to the parent.");
                g_quit = true;
            }
            return 0;
        }
        if (wp == VK_ESCAPE) {
            g_quit = true;
            return 0;
        }
        if (wp == VK_LEFT || wp == VK_RIGHT) {
            bool handled = false;
            for (auto& w : g_wins) {
                if (w.viz->navigate(wp == VK_RIGHT ? 1 : -1)) handled = true;
            }
            if (handled) return 0;
        }
        if (interactiveExit) g_quit = true;
        return 0;
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN:
        if (g_carouselChild) { PostMessageA(g_parent, m, wp, lp); return 0; }
        if (interactiveExit) g_quit = true;
        return 0;
    case WM_MOUSEMOVE:
        if (g_carouselChild) { PostMessageA(g_parent, m, wp, lp); return 0; }
        if (interactiveExit && g_haveMouse) {
            POINT p;
            if (!GetCursorPos(&p)) fail("Mouse error", "Could not read the cursor position.");
            if (abs(p.x - g_initialMouse.x) > 8 || abs(p.y - g_initialMouse.y) > 8) g_quit = true;
        }
        return 0;
    case carouselCompleteMessage:
        for (auto& w : g_wins)
            if (w.hwnd == h) w.viz->childComplete((unsigned long)wp);
        return 0;
    case carouselStartedMessage:
        for (auto& w : g_wins)
            if (w.hwnd == h) w.viz->childStarted((unsigned long)wp);
        return 0;
    case WM_DESTROY:
        if (g_mode == WINDOWED) g_quit = true;
        return 0;
    }
    return DefWindowProcA(h, m, wp, lp);
}

static bool makeWindow(int x, int y, int w, int hgt, HWND parent, DWORD style, DWORD exStyle) {
    static bool reg = false;
    HINSTANCE inst = GetModuleHandleA(nullptr);
    if (!reg) {
        WNDCLASSA wc = {};
        wc.style = CS_OWNDC; wc.lpfnWndProc = WndProc; wc.hInstance = inst;
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW); wc.lpszClassName = "LiquidVizSaver";
        RegisterClassA(&wc); reg = true;
    }
    HWND hwnd = CreateWindowExA(exStyle, "LiquidVizSaver", g_vizName, style, x, y, w, hgt, parent, nullptr, inst, nullptr);
    if (!hwnd) return false;
    HDC dc = GetDC(hwnd);
    PIXELFORMATDESCRIPTOR pfd = {};
    pfd.nSize = sizeof pfd; pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA; pfd.cColorBits = 32; pfd.cDepthBits = 0;
    SetPixelFormat(dc, ChoosePixelFormat(dc, &pfd), &pfd);
    HGLRC tmp = wglCreateContext(dc);
    wglMakeCurrent(dc, tmp);
    auto createAttribs = (PFNWGLCREATECONTEXTATTRIBSARB)wglGetProcAddress("wglCreateContextAttribsARB");
    int attribs[] = { WGL_CONTEXT_MAJOR_VERSION_ARB, 4, WGL_CONTEXT_MINOR_VERSION_ARB, 5,
                      WGL_CONTEXT_PROFILE_MASK_ARB, WGL_CONTEXT_CORE_PROFILE_BIT_ARB, 0 };
    HGLRC rc = createAttribs ? createAttribs(dc, nullptr, attribs) : nullptr;
    wglMakeCurrent(nullptr, nullptr); wglDeleteContext(tmp);
    if (!rc) { MessageBoxA(nullptr, "OpenGL 4.5 is required.", g_vizName, MB_OK | MB_ICONERROR); return false; }
    wglMakeCurrent(dc, rc);
    if (!g_glLoaded) { gladLoadGL(loadGL); g_glLoaded = true; }
    auto swapInterval = (PFNWGLSWAPINTERVALEXT)wglGetProcAddress("wglSwapIntervalEXT");
    if (swapInterval) swapInterval(1);
    Viz* v = createViz();
    v->init();
    RECT r; GetClientRect(hwnd, &r);
    g_wins.push_back({ hwnd, dc, rc, v, r.right, r.bottom });
    ShowWindow(hwnd, SW_SHOW);
    return true;
}

static BOOL CALLBACK monitorProc(HMONITOR, HDC, LPRECT r, LPARAM) {
    makeWindow(r->left, r->top, r->right - r->left, r->bottom - r->top, nullptr,
               WS_POPUP, WS_EX_TOPMOST);
    return TRUE;
}

static void saveBMP(const char* file, int w, int h) {
    std::vector<unsigned char> px((size_t)w * h * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_BGR, GL_UNSIGNED_BYTE, px.data());
    BITMAPFILEHEADER bf = {}; BITMAPINFOHEADER bi = {};
    bf.bfType = 0x4D42; bf.bfOffBits = sizeof bf + sizeof bi; bf.bfSize = bf.bfOffBits + (DWORD)px.size();
    bi.biSize = sizeof bi; bi.biWidth = w; bi.biHeight = h; bi.biPlanes = 1; bi.biBitCount = 24;
    FILE* f = fopen(file, "wb");
    if (!f) { fail("saveBMP", file); return; }
    fwrite(&bf, sizeof bf, 1, f); fwrite(&bi, sizeof bi, 1, f); fwrite(px.data(), 1, px.size(), f);
    fclose(f);
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    int argc; LPWSTR* argvW = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::vector<std::string> args;
    for (int i = 1; i < argc; i++) {
        char buf[1024]; WideCharToMultiByte(CP_UTF8, 0, argvW[i], -1, buf, sizeof buf, nullptr, nullptr);
        args.push_back(buf);
    }
    std::string a0 = args.empty() ? "/c" : args[0];
    for (auto& c : a0) c = (char)tolower(c);
    // Accept "/p:1234", "/p 1234", "/c:1234"
    std::string flag = a0.substr(0, 2);
    std::string inlineVal = a0.size() > 3 && a0[2] == ':' ? a0.substr(3) : "";

    if (flag == "/c" || args.empty()) {
        std::string msg = std::string(g_vizName) + "\n\nThis screensaver has no settings.";
        MessageBoxA(nullptr, msg.c_str(), g_vizName, MB_OK | MB_ICONINFORMATION);
        return 0;
    }
    if (flag == "/p") {
        g_mode = PREVIEW;
        std::string v = !inlineVal.empty() ? inlineVal : (args.size() > 1 ? args[1] : "0");
        g_parent = (HWND)(UINT_PTR)_strtoui64(v.c_str(), nullptr, 10);
        if (args.size() >= 5 && args[2] == "/carousel-child") {
            g_carouselChild = true;
            matchParentDpiAwareness(g_parent);
            g_carouselStop = OpenEventA(SYNCHRONIZE, FALSE, args[3].c_str());
            if (!g_carouselStop) fail("Carousel error", "Could not open the child stop event.");
            if (args[4] != "-") g_carouselDesktop = args[4];
        }
    } else if (flag == "/w") g_mode = WINDOWED;
    else if (a0 == "/shot") {
        g_mode = SHOT;
        g_shotFile = args.size() > 1 ? args[1].c_str() : "shot.bmp";
        if (args.size() > 2) g_shotSeconds = atof(args[2].c_str());
    }

    Viz* preparation = createViz();
    if (g_mode == SHOT && !preparation->supportsScreenshot())
        fail("Screenshot error", "This screensaver does not support /shot.");
    if (g_carouselChild) preparation->prepareCarousel(g_carouselDesktop);
    else preparation->prepare(g_mode == RUN || g_mode == WINDOWED);
    delete preparation;

    if (g_mode == PREVIEW) {
        RECT r; GetClientRect(g_parent, &r);
        if (!makeWindow(0, 0, r.right, r.bottom, g_parent, WS_CHILD | WS_VISIBLE, 0)) return 1;
    } else if (g_mode == WINDOWED || g_mode == SHOT) {
        RECT r = { 0, 0, 1280, 720 };
        DWORD style = WS_OVERLAPPEDWINDOW;
        AdjustWindowRect(&r, style, FALSE);
        if (!makeWindow(100, 100, r.right - r.left, r.bottom - r.top, nullptr, style, 0)) return 1;
    } else {
        EnumDisplayMonitors(nullptr, nullptr, monitorProc, 0);
        if (g_wins.empty()) return 1;
    }

    g_mouseReadyAt = GetTickCount64() + 1500;
    LARGE_INTEGER freq, start; QueryPerformanceFrequency(&freq); QueryPerformanceCounter(&start);
    if (g_carouselChild && !PostMessageA(g_parent, carouselStartedMessage, GetCurrentProcessId(), 0) && IsWindow(g_parent))
        fail("Carousel error", "Could not report startup to the parent.");
    bool completionSent = false;
    while (!g_quit) {
        if (g_carouselStop) {
            DWORD status = WaitForSingleObject(g_carouselStop, 0);
            if (status == WAIT_OBJECT_0) break;
            if (status == WAIT_FAILED) fail("Carousel error", "Could not check the child stop event.");
        }
        initializeMousePosition();
        MSG msg;
        while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) g_quit = true;
            TranslateMessage(&msg); DispatchMessageA(&msg);
        }
        if (g_quit) break;
        if (g_mode == PREVIEW && !IsWindow(g_parent)) break;
        if (g_carouselChild && !g_wins.empty()) {
            RECT parentRect, childRect;
            if (GetClientRect(g_parent, &parentRect) && GetClientRect(g_wins[0].hwnd, &childRect) &&
                (parentRect.right != childRect.right || parentRect.bottom != childRect.bottom))
                MoveWindow(g_wins[0].hwnd, 0, 0, parentRect.right, parentRect.bottom, TRUE);
        }
        LARGE_INTEGER now; QueryPerformanceCounter(&now);
        double t = double(now.QuadPart - start.QuadPart) / freq.QuadPart;
        for (auto& w : g_wins) {
            wglMakeCurrent(w.dc, w.rc);
            RECT r; GetClientRect(w.hwnd, &r);
            w.viz->frame(t, r.right, r.bottom);
            if (g_carouselChild && !completionSent && w.viz->complete()) {
                if (!PostMessageA(g_parent, carouselCompleteMessage, GetCurrentProcessId(), 0) && IsWindow(g_parent))
                    fail("Carousel error", "Could not report completion to the parent.");
                completionSent = true;
            }
            if (g_mode == SHOT && t >= g_shotSeconds) { saveBMP(g_shotFile, r.right, r.bottom); g_quit = true; }
            if (!w.viz->ownsPresentation()) SwapBuffers(w.dc);
        }
    }
    for (auto& w : g_wins) { wglMakeCurrent(w.dc, w.rc); delete w.viz; wglMakeCurrent(nullptr, nullptr); wglDeleteContext(w.rc); }
    if (g_carouselStop) CloseHandle(g_carouselStop);
    return 0;
}
