#pragma once
#include <windows.h>
#include <array>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

struct DesktopSnapshot {
    int x = 0, y = 0, width = 0, height = 0;
    std::vector<unsigned char> pixels;
};

inline DesktopSnapshot previewDesktopSnapshot() {
    DesktopSnapshot result;
    result.width = 1024;
    result.height = 576;
    result.pixels.resize((size_t)result.width * result.height * 4);
    for (int y = 0; y < result.height; ++y) {
        for (int x = 0; x < result.width; ++x) {
            size_t i = ((size_t)y * result.width + x) * 4;
            bool window = x > 140 && x < 820 && y > 95 && y < 470;
            bool stripe = window && ((y - 110) / 30) % 2 == 0;
            result.pixels[i] = (unsigned char)(window ? (stripe ? 140 : 120) : 95 + y / 16);
            result.pixels[i + 1] = (unsigned char)(window ? (stripe ? 100 : 75) : 40 + x / 24);
            result.pixels[i + 2] = (unsigned char)(window ? (stripe ? 60 : 40) : 20 + x / 36);
            result.pixels[i + 3] = 255;
        }
    }
    return result;
}

[[noreturn]] inline void desktopSnapshotError(const char* message) {
    OutputDebugStringA(message);
    if (!std::getenv("VIZ_NO_DIALOG"))
        MessageBoxA(nullptr, message, "Desktop capture", MB_OK | MB_ICONERROR);
    ExitProcess(1);
}

inline void enableDesktopDpiAwareness() {
    using SetDpiContext = BOOL(WINAPI*)(HANDLE);
    auto setDpiContext = (SetDpiContext)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDpiAwarenessContext");
    if (setDpiContext) setDpiContext((HANDLE)-4);
    else SetProcessDPIAware();
}

inline DesktopSnapshot captureDesktopSnapshot() {
    enableDesktopDpiAwareness();
    DesktopSnapshot result;
    result.x = GetSystemMetrics(SM_XVIRTUALSCREEN);
    result.y = GetSystemMetrics(SM_YVIRTUALSCREEN);
    result.width = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    result.height = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (result.width <= 0 || result.height <= 0 || result.width > 16384 || result.height > 16384)
        desktopSnapshotError("The virtual desktop dimensions are not supported.");
    HDC screen = GetDC(nullptr);
    if (!screen) desktopSnapshotError("Could not access the desktop for capture.");
    HDC memory = CreateCompatibleDC(screen);
    if (!memory) desktopSnapshotError("Could not create a desktop capture context.");
    BITMAPINFO info = {};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = result.width;
    info.bmiHeader.biHeight = -result.height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HBITMAP bitmap = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bitmap || !bits) desktopSnapshotError("Could not allocate the desktop capture.");
    HGDIOBJ previous = SelectObject(memory, bitmap);
    if (!previous || previous == HGDI_ERROR) desktopSnapshotError("Could not select the desktop capture bitmap.");
    if (!BitBlt(memory, 0, 0, result.width, result.height, screen, result.x, result.y, SRCCOPY | CAPTUREBLT))
        desktopSnapshotError("Could not capture the desktop.");
    GdiFlush();
    result.pixels.resize((size_t)result.width * result.height * 4);
    std::memcpy(result.pixels.data(), bits, result.pixels.size());
    SelectObject(memory, previous);
    DeleteObject(bitmap);
    DeleteDC(memory);
    ReleaseDC(nullptr, screen);
    return result;
}

inline std::array<float, 4> desktopRegionForWindow(const DesktopSnapshot& desktop, bool captured, int w, int h) {
    if (!captured) return {0, 0, 1, 1};
    HWND window = WindowFromDC(wglGetCurrentDC());
    POINT origin = {0, 0};
    if (!window || !ClientToScreen(window, &origin))
        desktopSnapshotError("Could not locate the screensaver window on the desktop.");
    return {float(origin.x - desktop.x) / desktop.width, float(origin.y - desktop.y) / desktop.height,
            float(w) / desktop.width, float(h) / desktop.height};
}

struct DesktopSnapshotHeader { int x, y, width, height; };

inline DesktopSnapshot readDesktopSnapshot(const std::string& name) {
    HANDLE mapping = OpenFileMappingA(FILE_MAP_READ, FALSE, name.c_str());
    if (!mapping) desktopSnapshotError("Could not open the shared desktop capture.");
    auto* header = static_cast<const DesktopSnapshotHeader*>(MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, sizeof(DesktopSnapshotHeader)));
    if (!header) desktopSnapshotError("Could not read the shared desktop capture.");
    DesktopSnapshotHeader copy = *header;
    UnmapViewOfFile(header);
    if (copy.width <= 0 || copy.height <= 0 || copy.width > 16384 || copy.height > 16384)
        desktopSnapshotError("The shared desktop capture has invalid dimensions.");
    size_t bytes = (size_t)copy.width * copy.height * 4;
    auto* data = static_cast<const unsigned char*>(MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, sizeof(copy) + bytes));
    if (!data) desktopSnapshotError("The shared desktop capture is incomplete.");
    DesktopSnapshot result;
    result.x = copy.x; result.y = copy.y;
    result.width = copy.width; result.height = copy.height;
    result.pixels.assign(data + sizeof(copy), data + sizeof(copy) + bytes);
    UnmapViewOfFile(data);
    CloseHandle(mapping);
    return result;
}
