#include "galaxy_scan.h"
#include <cassert>

int main() {
    wchar_t temp[MAX_PATH], unique[MAX_PATH];
    assert(GetTempPathW(MAX_PATH, temp));
    assert(GetTempFileNameW(temp, L"gal", 0, unique));
    assert(DeleteFileW(unique));
    assert(CreateDirectoryW(unique, nullptr));
    std::wstring root = unique;
    for (int d = 0; d < 3; ++d) {
        std::wstring folder = root + L"\\" + std::to_wstring(d);
        assert(CreateDirectoryW(folder.c_str(), nullptr));
        for (int f = 0; f < 2; ++f) {
            std::wstring file = folder + L"\\" + std::to_wstring(f);
            HANDLE h = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
            assert(h != INVALID_HANDLE_VALUE);
            LARGE_INTEGER length = {};
            length.QuadPart = f ? (d + 1) * 128 : 0;
            assert(SetFilePointerEx(h, length, nullptr, FILE_BEGIN));
            assert(SetEndOfFile(h));
            assert(CloseHandle(h));
        }
    }

    std::vector<GalaxyStar> stars;
    auto publish = [&stars](const std::vector<GalaxyStar>& batch) {
        stars.insert(stars.end(), batch.begin(), batch.end());
    };
    GalaxyScanResult result = scanGalaxy({root}, 20, 100, publish);
    assert(result.files == 6 && result.directories == 4);
    assert(result.errors == 0 && result.skippedDirectories == 0 && !result.fileLimitReached);
    assert(stars.size() == result.files);
    for (const GalaxyStar& star : stars) {
        assert(std::isfinite(star.x) && std::isfinite(star.y));
        assert(star.x * star.x + star.y * star.y <= 1.0f);
    }
    colorGalaxyBySize(stars);
    for (const GalaxyStar& star : stars) {
        float expected = star.bytes == 0 ? 0.2f :
                         star.bytes == 128 ? 0.6f :
                         star.bytes == 256 ? 0.8f : 1.0f;
        assert(star.bytes == 0 || star.bytes == 128 || star.bytes == 256 || star.bytes == 384);
        assert(std::abs(star.color - expected) < 0.00001f);
    }

    WIN32_FIND_DATAW large = {};
    large.nFileSizeHigh = 1;
    large.nFileSizeLow = 17;
    assert(galaxyFileSize(large) == (uint64_t(1) << 32) + 17);
    std::vector<GalaxyStar> same = {galaxyStar(1, 2, 0, 0), galaxyStar(1, 3, 0, 0)};
    colorGalaxyBySize(same);
    assert(same[0].color == 0.5f && same[1].color == 0.5f);
    std::vector<GalaxyStar> otherDrive = {galaxyStar(1, 2, 0, 100000), galaxyStar(1, 3, 0, 200000)};
    colorGalaxyBySize(otherDrive);
    assert(otherDrive[0].color == 0.0f && otherDrive[1].color == 1.0f);
    otherDrive.pop_back();
    colorGalaxyBySize(otherDrive);
    assert(otherDrive[0].color == 0.5f);

    stars.clear();
    result = scanGalaxy({root}, 3, 100, publish);
    assert(result.files == 3 && result.fileLimitReached && stars.size() == 3);
    stars.clear();
    result = scanGalaxy({root}, 20, 2, publish);
    assert(result.directories == 2 && result.skippedDirectories == 2 && stars.size() == 2);

    result = scanGalaxy({root + L"\\does-not-exist"}, 20, 100, publish);
    assert(result.errors == 1 && result.files == 0);

    for (int d = 0; d < 3; ++d) {
        std::wstring folder = root + L"\\" + std::to_wstring(d);
        for (int f = 0; f < 2; ++f)
            assert(DeleteFileW((folder + L"\\" + std::to_wstring(f)).c_str()));
        assert(RemoveDirectoryW(folder.c_str()));
    }
    assert(RemoveDirectoryW(root.c_str()));
}
