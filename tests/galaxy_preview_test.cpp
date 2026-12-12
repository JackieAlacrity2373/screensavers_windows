#include "galaxy_index.h"
#include <cassert>

int wmain(int argc, wchar_t** argv) {
    assert(argc == 2);
    SetErrorMode(SEM_FAILCRITICALERRORS);
    wchar_t temp[MAX_PATH], unique[MAX_PATH];
    assert(GetTempPathW(MAX_PATH, temp));
    assert(GetTempFileNameW(temp, L"gxp", 0, unique));
    assert(DeleteFileW(unique));
    assert(CreateDirectoryW(unique, nullptr));
    assert(SetEnvironmentVariableW(L"LOCALAPPDATA", unique));
    assert(SetEnvironmentVariableW(L"VIZ_NO_DIALOG", L"1"));
    assert(SetEnvironmentVariableW(L"LIQUID_GALAXY_ROOT", nullptr));
    std::wstring directory = galaxyIndexDirectory();
    auto drives = galaxyLocalDrives();
    auto drive = std::find_if(drives.begin(), drives.end(), [](const GalaxyDrive& item) { return item.ready; });
    assert(drive != drives.end());
    std::wstring path = galaxyIndexPath(directory, *drive);
    {
        std::vector<GalaxyStar> stars;
        for (int i = 0; i < 200; ++i) stars.push_back(galaxyStar(i + 10, i + 100, drive->arm, i));
        GalaxyScanResult result;
        result.files = stars.size();
        GalaxyIndexWriter writer(path);
        writer.append(stars);
        writer.finish(*drive, result);
    }

    HWND parent = CreateWindowExW(0, L"STATIC", L"", WS_OVERLAPPED, -32000, -32000, 320, 240,
                                   nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    assert(parent);
    std::wstring command = L"\"" + std::wstring(argv[1]) + L"\" /p " +
                           std::to_wstring(reinterpret_cast<UINT_PTR>(parent));
    STARTUPINFOW startup = {};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process = {};
    assert(CreateProcessW(argv[1], &command[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &process));
    CloseHandle(process.hThread);
    ULONGLONG deadline = GetTickCount64() + 20000;
    HWND child = nullptr;
    while (GetTickCount64() < deadline && !child) {
        assert(WaitForSingleObject(process.hProcess, 0) == WAIT_TIMEOUT);
        child = FindWindowExW(parent, nullptr, L"LiquidVizSaver", nullptr);
        Sleep(20);
    }
    assert(child);
    Sleep(1000);
    assert(WaitForSingleObject(process.hProcess, 0) == WAIT_TIMEOUT);
    assert(DestroyWindow(parent));
    assert(WaitForSingleObject(process.hProcess, 20000) == WAIT_OBJECT_0);
    DWORD exitCode;
    assert(GetExitCodeProcess(process.hProcess, &exitCode) && exitCode == 0);
    CloseHandle(process.hProcess);

    assert(DeleteFileW(path.c_str()));
    assert(RemoveDirectoryW(directory.c_str()));
    std::wstring base = std::wstring(unique) + L"\\LiquidVisualizer";
    assert(RemoveDirectoryW(base.c_str()));
    assert(RemoveDirectoryW(unique));
    return 0;
}
