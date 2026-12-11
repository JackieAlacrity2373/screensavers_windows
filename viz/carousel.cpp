#include "common.h"
#include "carousel_schedule.h"
#include "desktop_snapshot.h"
#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <cwctype>
#include <string>
#include <vector>

const char* g_vizName = "Visualizer Carousel";

namespace {
struct Entry {
    std::wstring path, name;
};
std::vector<Entry> entries;
std::string desktopName;
HANDLE desktopMapping = nullptr;
unsigned nextMonitor = 0;
unsigned nextChild = 0;

[[noreturn]] void carouselError(const char* message) {
    char text[1024];
    std::snprintf(text, sizeof(text), "%s (Windows error %lu)", message, GetLastError());
    OutputDebugStringA(text);
    if (!std::getenv("VIZ_NO_DIALOG")) MessageBoxA(nullptr, text, g_vizName, MB_OK | MB_ICONERROR);
    ExitProcess(1);
}

void findVisualizers() {
    wchar_t path[32768];
    DWORD length = GetModuleFileNameW(nullptr, path, DWORD(sizeof(path) / sizeof(*path)));
    if (!length || length >= sizeof(path) / sizeof(*path)) carouselError("Could not locate the carousel.");
    std::wstring executable(path, length);
    size_t slash = executable.find_last_of(L"\\");
    if (slash == std::wstring::npos) carouselError("Could not locate the screensaver directory.");
    std::wstring directory = executable.substr(0, slash + 1);
    std::wstring ownName = executable.substr(slash + 1);
    WIN32_FIND_DATAW data;
    HANDLE search = FindFirstFileW((directory + L"*.scr").c_str(), &data);
    if (search == INVALID_HANDLE_VALUE) carouselError("Could not enumerate screensavers.");
    do {
        if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
            _wcsicmp(data.cFileName, ownName.c_str()) != 0 &&
            _wcsicmp(data.cFileName, L"carousel.scr") != 0) {
            std::wstring lower = data.cFileName;
            std::transform(lower.begin(), lower.end(), lower.begin(), [](wchar_t c) { return std::towlower(c); });
            entries.push_back({directory + data.cFileName, lower});
        }
    } while (FindNextFileW(search, &data));
    DWORD error = GetLastError();
    FindClose(search);
    if (error != ERROR_NO_MORE_FILES) { SetLastError(error); carouselError("Could not enumerate screensavers."); }
    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) { return a.name < b.name; });
    if (entries.empty()) carouselError("No other .scr files were found beside the carousel.");
}

void shareDesktop() {
    DesktopSnapshot snapshot = captureDesktopSnapshot();
    desktopName = "Local\\LiquidCarouselDesktop-" + std::to_string(GetCurrentProcessId());
    size_t bytes = sizeof(DesktopSnapshotHeader) + snapshot.pixels.size();
    unsigned long long size = bytes;
    desktopMapping = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE,
                                        DWORD(size >> 32), DWORD(size), desktopName.c_str());
    if (!desktopMapping || GetLastError() == ERROR_ALREADY_EXISTS)
        carouselError("Could not create the shared desktop capture.");
    void* data = MapViewOfFile(desktopMapping, FILE_MAP_WRITE, 0, 0, bytes);
    if (!data) carouselError("Could not write the shared desktop capture.");
    DesktopSnapshotHeader header = { snapshot.x, snapshot.y, snapshot.width, snapshot.height };
    std::memcpy(data, &header, sizeof(header));
    std::memcpy(static_cast<unsigned char*>(data) + sizeof(header), snapshot.pixels.data(), snapshot.pixels.size());
    UnmapViewOfFile(data);
}
}

struct Carousel : Viz {
    HWND parent = nullptr;
    HANDLE process = nullptr, stopEvent = nullptr;
    DWORD processId = 0;
    size_t index = 0;
    int pending = 0;
    bool finished = false, startPending = false;
    double started = -1, launched = 0;

    void prepare(bool capture) override {
        findVisualizers();
        if (capture && std::any_of(entries.begin(), entries.end(),
                                   [](const Entry& entry) { return carousel::needsDesktop(entry.name); }))
            shareDesktop();
    }

    void init() override {
        parent = WindowFromDC(wglGetCurrentDC());
        if (!parent) carouselError("Could not locate the carousel window.");
        index = nextMonitor++ % entries.size();
    }

    bool ownsPresentation() const override { return true; }
    bool supportsScreenshot() const override { return false; }
    bool navigate(int direction) override { pending += direction; return true; }
    void childStarted(unsigned long pid) override {
        if (pid == processId) startPending = true;
    }
    void childComplete(unsigned long pid) override {
        if (pid == processId) finished = true;
    }

    void stop() {
        if (!process) return;
        if (!SetEvent(stopEvent)) carouselError("Could not stop a screensaver.");
        DWORD wait = WaitForSingleObject(process, 5000);
        if (wait == WAIT_TIMEOUT) {
            OutputDebugStringA("Carousel: child did not stop gracefully; terminating it.\n");
            if (!TerminateProcess(process, 1) || WaitForSingleObject(process, 5000) != WAIT_OBJECT_0)
                carouselError("Could not terminate an unresponsive screensaver.");
        } else if (wait != WAIT_OBJECT_0) carouselError("Could not wait for a screensaver.");
        CloseHandle(process);
        CloseHandle(stopEvent);
        process = stopEvent = nullptr;
        processId = 0;
    }

    ~Carousel() override { stop(); }

    void start(double t) {
        std::string eventName = "Local\\LiquidCarouselStop-" + std::to_string(GetCurrentProcessId()) +
                                "-" + std::to_string(++nextChild);
        stopEvent = CreateEventA(nullptr, TRUE, FALSE, eventName.c_str());
        if (!stopEvent || GetLastError() == ERROR_ALREADY_EXISTS) carouselError("Could not create a stop event.");
        const Entry& entry = entries[index];
        std::wstring event(eventName.begin(), eventName.end());
        std::string desktop = carousel::needsDesktop(entry.name) && !desktopName.empty() ? desktopName : "-";
        std::wstring mapping(desktop.begin(), desktop.end());
        std::wstring command = L"\"" + entry.path + L"\" /p " +
            std::to_wstring(reinterpret_cast<UINT_PTR>(parent)) + L" /carousel-child " + event + L" " + mapping;
        STARTUPINFOW startup = {};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION child = {};
        if (!CreateProcessW(entry.path.c_str(), &command[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &child))
            carouselError("Could not launch a screensaver.");
        CloseHandle(child.hThread);
        process = child.hProcess;
        processId = child.dwProcessId;
        launched = t;
        started = -1;
        startPending = false;
        finished = false;
    }

    void frame(double t, int, int) override {
        if (process && startPending) {
            started = t;
            startPending = false;
        } else if (process && started < 0 && t - launched >= 5.0) {
            started = launched;
        }
        if (pending || finished || (process && started >= 0 && t - started >= carousel::duration(entries[index].name))) {
            int direction = pending ? pending : 1;
            pending = 0;
            stop();
            index = carousel::advance(index, direction, entries.size());
            started = -1;
        }
        if (!process) start(t);
        DWORD status = WaitForSingleObject(process, 0);
        if (status == WAIT_OBJECT_0) {
            DWORD code = 0;
            if (!GetExitCodeProcess(process, &code)) carouselError("Could not read the screensaver's exit code.");
            char message[128];
            std::snprintf(message, sizeof(message), "A screensaver exited unexpectedly with code %lu.", code);
            SetLastError(ERROR_SUCCESS);
            carouselError(message);
        }
        if (status == WAIT_FAILED) carouselError("Could not check a screensaver process.");
        Sleep(10);
    }
};

Viz* createViz() { return new Carousel; }
