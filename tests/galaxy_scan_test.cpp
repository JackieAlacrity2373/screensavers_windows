#include "galaxy_index.h"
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

    std::wstring privateFile = root + L"\\private-galaxy-fixture-name.txt";
    HANDLE privateHandle = CreateFileW(privateFile.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    assert(privateHandle != INVALID_HANDLE_VALUE && CloseHandle(privateHandle));
    stars.clear();
    result = scanGalaxy({root}, 20, 100, publish, 2, root + L"\\1\\");
    assert(result.files == 5 && result.skippedDirectories == 1);
    std::vector<GalaxyDrive> assignments = {{L"C:\\", 0, 0, true}, {L"H:\\", 0, 0, true},
                                             {L"I:\\", 0, 0, false}, {L"K:\\", 0, 0, true}};
    galaxyAssignArms(assignments);
    assert(assignments[0].arm == 0 && assignments[1].arm == 5);
    assert(assignments[2].arm == 8 && assignments[3].arm == 1);
    assignments.erase(assignments.begin());
    galaxyAssignArms(assignments);
    assert(assignments[0].arm == 5 && assignments[1].arm == 8);
    std::vector<GalaxyDrive> manyDrives;
    for (wchar_t letter = L'C'; letter <= L'J'; ++letter)
        manyDrives.push_back({std::wstring(1, letter) + L":\\", 0, 0, true});
    manyDrives.push_back({L"K:\\", 0, 0, false});
    galaxyAssignArms(manyDrives);
    assert(manyDrives.back().arm == 8);
    manyDrives.back().ready = true;
    bool tooMany = false;
    try { galaxyAssignArms(manyDrives); }
    catch (const std::runtime_error&) { tooMany = true; }
    assert(tooMany);
    GalaxyStar a = galaxyStar(123, 456, 0, 789);
    for (int arm = 0; arm < 8; ++arm) {
        GalaxyStar b = galaxyStar(123, 456, arm, 789);
        float angle = arm * 3.14159265358979323846f / 4.0f;
        assert(std::abs(b.x - (a.x * std::cos(angle) - a.y * std::sin(angle))) < 0.00001f);
        assert(std::abs(b.y - (a.x * std::sin(angle) + a.y * std::cos(angle))) < 0.00001f);
    }
    for (size_t driveCount = 1; driveCount <= 8; ++driveCount) {
        for (size_t driveIndex = 0; driveIndex < driveCount; ++driveIndex) {
            for (unsigned indexedArm = 0; indexedArm < 8; ++indexedArm) {
                GalaxyStar original = galaxyStar(123, 456, indexedArm, 789);
                std::vector<GalaxyStar> layout{original};
                layoutGalaxyStars(layout, indexedArm, driveIndex, driveCount);
                float angle = float(2.0 * 3.14159265358979323846 * driveIndex / std::max<size_t>(2, driveCount));
                assert(std::abs(layout[0].x - (a.x * std::cos(angle) - a.y * std::sin(angle))) < 0.00001f);
                assert(std::abs(layout[0].y - (a.x * std::sin(angle) + a.y * std::cos(angle))) < 0.00001f);
                assert(layout[0].bytes == original.bytes && layout[0].phase == original.phase);
                assert(layout.size() == (driveCount == 1 ? 2 : 1));
                if (driveCount == 1) {
                    assert(layout[1].x == -layout[0].x && layout[1].y == -layout[0].y);
                    assert(layout[1].bytes == original.bytes && layout[1].phase == original.phase);
                }
            }
        }
    }

    std::wstring indexPath = root + L"\\test.gidx";
    GalaxyDrive drive{L"C:\\", 2, 12345, true};
    {
        GalaxyIndexWriter writer(indexPath);
        writer.append(stars);
        writer.finish(drive, result);
    }
    GalaxyIndexHeader header;
    std::vector<GalaxyStar> loaded;
    assert(loadGalaxyIndex(indexPath, drive, 2, loaded, header));
    assert(header.files == 5 && header.skippedDirectories == 1 && loaded.size() == 2);
    assert(loadGalaxyIndex(indexPath, drive, 100, loaded, header));
    assert(loaded.size() == stars.size());
    for (size_t i = 0; i < stars.size(); ++i) {
        assert(loaded[i].x == stars[i].x && loaded[i].y == stars[i].y);
        assert(loaded[i].bytes == stars[i].bytes);
    }
    FILE* raw = _wfopen(indexPath.c_str(), L"rb");
    assert(raw);
    std::vector<char> bytes(sizeof(GalaxyIndexHeader) + stars.size() * sizeof(GalaxyIndexStar));
    assert(std::fread(bytes.data(), 1, bytes.size(), raw) == bytes.size());
    assert(std::fclose(raw) == 0);
    const char name[] = "private-galaxy-fixture-name.txt";
    assert(std::search(bytes.begin(), bytes.end(), name, name + sizeof(name) - 1) == bytes.end());
    const wchar_t wideName[] = L"private-galaxy-fixture-name.txt";
    const char* wideBytes = reinterpret_cast<const char*>(wideName);
    assert(std::search(bytes.begin(), bytes.end(), wideBytes, wideBytes + sizeof(wideName) - sizeof(wchar_t)) == bytes.end());
    bool rejected = false;
    try {
        GalaxyDrive other = drive;
        ++other.serial;
        loadGalaxyIndex(indexPath, other, 100, loaded, header);
    } catch (const std::runtime_error&) { rejected = true; }
    assert(rejected);
    HANDLE index = CreateFileW(indexPath.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    assert(index != INVALID_HANDLE_VALUE);
    assert(SetEndOfFile(index));
    assert(CloseHandle(index));
    rejected = false;
    try { loadGalaxyIndex(indexPath, drive, 100, loaded, header); }
    catch (const std::runtime_error&) { rejected = true; }
    assert(rejected);
    assert(DeleteFileW(indexPath.c_str()));
    assert(!loadGalaxyIndex(indexPath, drive, 100, loaded, header));
    assert(DeleteFileW(privateFile.c_str()));

    for (int d = 0; d < 3; ++d) {
        std::wstring folder = root + L"\\" + std::to_wstring(d);
        for (int f = 0; f < 2; ++f)
            assert(DeleteFileW((folder + L"\\" + std::to_wstring(f)).c_str()));
        assert(RemoveDirectoryW(folder.c_str()));
    }
    assert(RemoveDirectoryW(root.c_str()));
}
