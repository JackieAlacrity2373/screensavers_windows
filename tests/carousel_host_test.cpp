#define WinMain testWinMain
#include "../common/main.cpp"
#undef WinMain
#include <cassert>

const char* g_vizName = "Host test";
Viz* createViz() { return nullptr; }

struct TestViz : Viz {
    bool handlesNavigation = true;
    int total = 0;
    unsigned long startedPid = 0;
    unsigned long completedPid = 0;
    void init() override {}
    void frame(double, int, int) override {}
    bool navigate(int direction) override {
        total += direction;
        return handlesNavigation;
    }
    void childStarted(unsigned long pid) override { startedPid = pid; }
    void childComplete(unsigned long pid) override { completedPid = pid; }
};

int main() {
    TestViz first, second;
    HWND a = reinterpret_cast<HWND>(1);
    HWND b = reinterpret_cast<HWND>(2);
    g_wins = {{a, nullptr, nullptr, &first, 0, 0},
              {b, nullptr, nullptr, &second, 0, 0}};
    g_mode = RUN;
    WndProc(a, WM_KEYDOWN, VK_RIGHT, 0);
    assert(first.total == 1 && second.total == 1 && !g_quit);
    WndProc(b, WM_KEYDOWN, VK_LEFT, 0);
    assert(first.total == 0 && second.total == 0 && !g_quit);
    WndProc(b, carouselCompleteMessage, 123, 0);
    assert(first.completedPid == 0 && second.completedPid == 123);
    WndProc(a, carouselStartedMessage, 456, 0);
    assert(first.startedPid == 456 && second.startedPid == 0);
    WndProc(a, WM_KEYDOWN, 'A', 0);
    assert(g_quit);
    g_quit = false;
    first.handlesNavigation = second.handlesNavigation = false;
    WndProc(a, WM_KEYDOWN, VK_RIGHT, 0);
    assert(g_quit);
    for (Mode mode : {RUN, WINDOWED, PREVIEW, SHOT}) {
        g_quit = false;
        g_mode = mode;
        WndProc(a, WM_KEYDOWN, VK_ESCAPE, 0);
        assert(g_quit);
    }
    g_quit = false;
    g_mode = PREVIEW;
    WndProc(a, WM_KEYDOWN, 'A', 0);
    assert(!g_quit);
    g_wins.clear();
}
