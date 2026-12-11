#include <windows.h>
#include <cassert>
#include <cwchar>
#include <string>
#include <cstring>
#include "desktop_snapshot.h"

static void pump() {
    MSG message;
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
}

static HWND waitChild(HWND parent, DWORD oldPid, const wchar_t* expected) {
    ULONGLONG deadline = GetTickCount64() + 25000;
    while (GetTickCount64() < deadline) {
        pump();
        HWND child = FindWindowExW(parent, nullptr, L"LiquidVizSaver", nullptr);
        if (child) {
            DWORD pid = 0;
            GetWindowThreadProcessId(child, &pid);
            HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
            if (process) {
                wchar_t path[32768];
                DWORD size = sizeof(path) / sizeof(*path);
                bool found = QueryFullProcessImageNameW(process, 0, path, &size) != 0;
                CloseHandle(process);
                const wchar_t* name = found ? std::wcsrchr(path, L'\\') : nullptr;
                if (pid != oldPid && name && _wcsicmp(name + 1, expected) == 0) return child;
            }
        }
        Sleep(20);
    }
    return nullptr;
}

static unsigned long long processStart(DWORD pid) {
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    assert(process);
    FILETIME creation, exit, kernel, user;
    assert(GetProcessTimes(process, &creation, &exit, &kernel, &user));
    CloseHandle(process);
    ULARGE_INTEGER value;
    value.LowPart = creation.dwLowDateTime;
    value.HighPart = creation.dwHighDateTime;
    return value.QuadPart;
}

int wmain(int argc, wchar_t** argv) {
    assert(argc == 2 || argc == 3);
    SetEnvironmentVariableW(L"VIZ_NO_DIALOG", L"1");
    HWND parent = CreateWindowExW(0, L"STATIC", L"", WS_OVERLAPPED,
                                  -32000, -32000, 320, 240, nullptr, nullptr,
                                  GetModuleHandleW(nullptr), nullptr);
    assert(parent);
    std::wstring command = L"\"" + std::wstring(argv[1]) + L"\" /p " +
                           std::to_wstring(reinterpret_cast<UINT_PTR>(parent));
    STARTUPINFOW startup = {};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process = {};
    assert(CreateProcessW(argv[1], &command[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &process));
    CloseHandle(process.hThread);
    HWND carousel = waitChild(parent, 0, L"carousel.scr");
    assert(carousel);
    if (argc == 3) {
        HWND first = waitChild(carousel, 0, L"phoenix.scr");
        assert(first);
        DWORD firstPid, secondPid;
        GetWindowThreadProcessId(first, &firstPid);
        FILETIME visible;
        GetSystemTimeAsFileTime(&visible);
        ULARGE_INTEGER firstVisible;
        firstVisible.LowPart = visible.dwLowDateTime;
        firstVisible.HighPart = visible.dwHighDateTime;
        HWND second = waitChild(carousel, firstPid, L"phoenix.scr");
        assert(second);
        GetWindowThreadProcessId(second, &secondPid);
        double elapsed = (processStart(secondPid) - firstVisible.QuadPart) / 10000000.0;
        assert(elapsed >= 17.3 && elapsed < 25.0);
        DestroyWindow(parent);
        assert(WaitForSingleObject(process.hProcess, 20000) == WAIT_OBJECT_0);
        CloseHandle(process.hProcess);
        return 0;
    }
    HWND visualizer = waitChild(carousel, 0, L"attractor.scr");
    assert(visualizer);
    DWORD pid;
    GetWindowThreadProcessId(visualizer, &pid);
    assert(PostMessageW(carousel, WM_KEYDOWN, VK_RIGHT, 0));
    visualizer = waitChild(carousel, pid, L"aurora.scr");
    assert(visualizer);
    GetWindowThreadProcessId(visualizer, &pid);
    assert(PostMessageW(visualizer, WM_KEYDOWN, VK_LEFT, 0));
    visualizer = waitChild(carousel, pid, L"attractor.scr");
    assert(visualizer);
    GetWindowThreadProcessId(visualizer, &pid);
    assert(PostMessageW(carousel, WM_KEYDOWN, VK_LEFT, 0));
    visualizer = waitChild(carousel, pid, L"wave_interference.scr");
    assert(visualizer);
    GetWindowThreadProcessId(visualizer, &pid);
    assert(PostMessageW(carousel, 0x8001, pid, 0));
    visualizer = waitChild(carousel, pid, L"attractor.scr");
    assert(visualizer);
    GetWindowThreadProcessId(visualizer, &pid);
    assert(PostMessageW(carousel, WM_KEYDOWN, VK_RIGHT, 0));
    visualizer = waitChild(carousel, pid, L"aurora.scr");
    assert(visualizer);
    GetWindowThreadProcessId(visualizer, &pid);
    assert(PostMessageW(carousel, WM_KEYDOWN, VK_RIGHT, 0));
    visualizer = waitChild(carousel, pid, L"blackhole.scr");
    assert(visualizer);
    GetWindowThreadProcessId(visualizer, &pid);
    HANDLE last = OpenProcess(SYNCHRONIZE, FALSE, pid);
    assert(last);
    assert(PostMessageW(visualizer, WM_KEYDOWN, VK_ESCAPE, 0));
    assert(WaitForSingleObject(process.hProcess, 20000) == WAIT_OBJECT_0);
    assert(WaitForSingleObject(last, 20000) == WAIT_OBJECT_0);
    assert(IsWindow(parent));
    CloseHandle(last);
    CloseHandle(process.hProcess);
    DestroyWindow(parent);

    parent = CreateWindowExW(0, L"STATIC", L"", WS_OVERLAPPED,
                             -32000, -32000, 320, 240, nullptr, nullptr,
                             GetModuleHandleW(nullptr), nullptr);
    assert(parent);
    std::wstring suffix = std::to_wstring(GetCurrentProcessId());
    std::wstring mappingName = L"Local\\LiquidCarouselTestDesktop-" + suffix;
    std::wstring eventName = L"Local\\LiquidCarouselTestStop-" + suffix;
    constexpr size_t dataSize = sizeof(DesktopSnapshotHeader) + 16;
    HANDLE mapping = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0,
                                        dataSize, mappingName.c_str());
    assert(mapping && GetLastError() != ERROR_ALREADY_EXISTS);
    void* data = MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, dataSize);
    assert(data);
    DesktopSnapshotHeader header = {0, 0, 2, 2};
    std::memcpy(data, &header, sizeof(header));
    std::memset(static_cast<unsigned char*>(data) + sizeof(header), 128, 16);
    UnmapViewOfFile(data);
    HANDLE stop = CreateEventW(nullptr, TRUE, FALSE, eventName.c_str());
    assert(stop && GetLastError() != ERROR_ALREADY_EXISTS);
    std::wstring directory = argv[1];
    directory.resize(directory.find_last_of(L'\\') + 1);
    for (const wchar_t* name : {L"blackhole.scr", L"penrose.scr", L"hexagon_frost.scr"}) {
        std::wstring executable = directory + name;
        command = L"\"" + executable + L"\" /p " +
                  std::to_wstring(reinterpret_cast<UINT_PTR>(parent)) +
                  L" /carousel-child " + eventName + L" " + mappingName;
        process = {};
        assert(CreateProcessW(executable.c_str(), &command[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &process));
        CloseHandle(process.hThread);
        assert(waitChild(parent, 0, name));
        assert(WaitForSingleObject(process.hProcess, 0) == WAIT_TIMEOUT);
        assert(SetEvent(stop));
        assert(WaitForSingleObject(process.hProcess, 20000) == WAIT_OBJECT_0);
        DWORD exitCode;
        assert(GetExitCodeProcess(process.hProcess, &exitCode) && exitCode == 0);
        CloseHandle(process.hProcess);
        assert(ResetEvent(stop));
    }
    CloseHandle(stop);
    CloseHandle(mapping);
    DestroyWindow(parent);
    return 0;
}
