#pragma once
#include "galaxy_scan.h"
#include <cstdio>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

struct GalaxyDrive {
    std::wstring root;
    unsigned arm;
    DWORD serial;
    bool ready;
};

inline void galaxyAssignArms(std::vector<GalaxyDrive>& drives) {
    if (std::count_if(drives.begin(), drives.end(), [](const GalaxyDrive& drive) { return drive.ready; }) > 8)
        throw std::runtime_error("More than eight ready local drives were found.");
    bool occupied[8] = {};
    for (auto& drive : drives) {
        drive.arm = 8;
        if (!drive.ready) continue;
        wchar_t letter = drive.root[0];
        if (letter >= L'C' && letter <= L'J') {
            drive.arm = unsigned(letter - L'C');
            occupied[drive.arm] = true;
        }
    }
    for (auto& drive : drives) {
        if (!drive.ready || drive.arm != 8) continue;
        unsigned arm = 0;
        while (arm < 8 && occupied[arm]) ++arm;
        if (arm == 8) throw std::runtime_error("More than eight ready local drives were found.");
        drive.arm = arm;
        occupied[arm] = true;
    }
}

inline std::vector<GalaxyDrive> galaxyLocalDrives() {
    DWORD needed = GetLogicalDriveStringsW(0, nullptr);
    if (!needed) throw std::runtime_error("Could not enumerate local drives.");
    std::vector<wchar_t> buffer(needed + 1);
    DWORD length = GetLogicalDriveStringsW(DWORD(buffer.size()), buffer.data());
    if (!length || length >= buffer.size()) throw std::runtime_error("Could not enumerate local drives.");
    std::vector<GalaxyDrive> drives;
    for (const wchar_t* p = buffer.data(); *p; p += std::wcslen(p) + 1) {
        UINT type = GetDriveTypeW(p);
        if (type != DRIVE_FIXED && type != DRIVE_REMOVABLE) continue;
        DWORD serial = 0;
        bool ready = GetVolumeInformationW(p, nullptr, 0, &serial, nullptr, nullptr, nullptr, 0) != FALSE;
        drives.push_back({p, 8, serial, ready});
    }
    galaxyAssignArms(drives);
    return drives;
}

inline std::wstring galaxyIndexDirectory() {
    DWORD needed = GetEnvironmentVariableW(L"LOCALAPPDATA", nullptr, 0);
    if (!needed) throw std::runtime_error("LOCALAPPDATA is not available for the File Galaxy index.");
    std::vector<wchar_t> value(needed);
    DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", value.data(), needed);
    if (!length || length >= needed) throw std::runtime_error("Could not read LOCALAPPDATA.");
    std::wstring base(value.data(), length);
    if (base.size() < 3 || base[1] != L':' || base[2] != L'\\')
        throw std::runtime_error("The File Galaxy index must be stored on a local drive.");
    std::wstring root = base.substr(0, 3);
    UINT type = GetDriveTypeW(root.c_str());
    if (type != DRIVE_FIXED && type != DRIVE_REMOVABLE)
        throw std::runtime_error("The File Galaxy index must be stored on a local drive.");
    base += L"\\LiquidVisualizer";
    if (!CreateDirectoryW(base.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
        throw std::runtime_error("Could not create the local File Galaxy directory.");
    base += L"\\.galaxy-index";
    if (!CreateDirectoryW(base.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
        throw std::runtime_error("Could not create the local File Galaxy index directory.");
    return base + L"\\";
}

inline std::wstring galaxyIndexPath(const std::wstring& directory, const GalaxyDrive& drive) {
    return directory + drive.root[0] + L".gidx";
}

struct GalaxyIndexHeader {
    char magic[8] = {'L', 'V', 'G', 'A', 'L', '0', '1', '\0'};
    uint32_t version = 1, arm = 0, serial = 0, reserved = 0;
    uint64_t files = 0, directories = 0, errors = 0, skippedDirectories = 0;
};

struct GalaxyIndexStar {
    float x, y, size, phase;
    uint64_t bytes;
};

inline GalaxyIndexHeader galaxyIndexHeader(const GalaxyDrive& drive, const GalaxyScanResult& result) {
    GalaxyIndexHeader header;
    header.arm = drive.arm;
    header.serial = drive.serial;
    header.files = result.files;
    header.directories = result.directories;
    header.errors = result.errors;
    header.skippedDirectories = result.skippedDirectories;
    return header;
}

class GalaxyIndexWriter {
    std::wstring target, temporary;
    FILE* file = nullptr;
public:
    explicit GalaxyIndexWriter(const std::wstring& path) : target(path) {
        temporary = path + L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
        file = _wfopen(temporary.c_str(), L"wb");
        if (!file) throw std::runtime_error("Could not create a temporary File Galaxy index.");
        GalaxyIndexHeader header;
        if (std::fwrite(&header, sizeof(header), 1, file) != 1) {
            std::fclose(file); file = nullptr;
            DeleteFileW(temporary.c_str());
            throw std::runtime_error("Could not write the File Galaxy index header.");
        }
    }
    GalaxyIndexWriter(const GalaxyIndexWriter&) = delete;
    GalaxyIndexWriter& operator=(const GalaxyIndexWriter&) = delete;
    ~GalaxyIndexWriter() {
        if (file) std::fclose(file);
        if (!temporary.empty()) DeleteFileW(temporary.c_str());
    }
    void append(const std::vector<GalaxyStar>& stars) {
        std::vector<GalaxyIndexStar> records;
        records.reserve(stars.size());
        for (const auto& star : stars)
            records.push_back({star.x, star.y, star.size, star.phase, star.bytes});
        if (!records.empty() && std::fwrite(records.data(), sizeof(records[0]), records.size(), file) != records.size())
            throw std::runtime_error("Could not write the File Galaxy index.");
    }
    void finish(const GalaxyDrive& drive, const GalaxyScanResult& result) {
        GalaxyIndexHeader header = galaxyIndexHeader(drive, result);
        if (_fseeki64(file, 0, SEEK_SET) || std::fwrite(&header, sizeof(header), 1, file) != 1 ||
            std::fflush(file))
            throw std::runtime_error("Could not finish the File Galaxy index.");
        int closed = std::fclose(file);
        file = nullptr;
        if (closed) throw std::runtime_error("Could not close the File Galaxy index.");
        if (!MoveFileExW(temporary.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            throw std::runtime_error("Could not replace the File Galaxy index.");
        temporary.clear();
    }
};

inline bool loadGalaxyIndex(const std::wstring& path, const GalaxyDrive& drive, size_t maxStars,
                            std::vector<GalaxyStar>& stars, GalaxyIndexHeader& header) {
    FILE* file = _wfopen(path.c_str(), L"rb");
    if (!file) {
        if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_FILE_NOT_FOUND)
            return false;
        throw std::runtime_error("Could not open a local File Galaxy index.");
    }
    struct CloseFile { FILE* file; ~CloseFile() { std::fclose(file); } } close{file};
    GalaxyIndexHeader expected;
    if (std::fread(&header, sizeof(header), 1, file) != 1 ||
        std::memcmp(header.magic, expected.magic, sizeof(header.magic)) != 0 ||
        header.version != expected.version || header.arm != drive.arm || header.serial != drive.serial)
        throw std::runtime_error("A File Galaxy index is invalid or belongs to a different drive; rebuild it.");
    if (header.files > (uint64_t(std::numeric_limits<int64_t>::max()) - sizeof(header)) / sizeof(GalaxyIndexStar) ||
        _fseeki64(file, 0, SEEK_END) ||
        _ftelli64(file) != int64_t(sizeof(header) + header.files * sizeof(GalaxyIndexStar)) ||
        _fseeki64(file, sizeof(header), SEEK_SET))
        throw std::runtime_error("A File Galaxy index is incomplete or damaged; rebuild it.");
    stars.clear();
    stars.reserve(size_t(std::min<uint64_t>(header.files, maxStars)));
    uint64_t random = 0x9e3779b97f4a7c15ULL ^ drive.serial ^ drive.arm;
    GalaxyIndexStar records[1024];
    uint64_t seen = 0;
    while (seen < header.files) {
        size_t count = size_t(std::min<uint64_t>(1024, header.files - seen));
        if (std::fread(records, sizeof(records[0]), count, file) != count)
            throw std::runtime_error("Could not read the File Galaxy index.");
        for (size_t i = 0; i < count; ++i) {
            const auto& r = records[i];
            GalaxyStar star{r.x, r.y, r.size, 0.5f, r.phase, r.bytes};
            ++seen;
            if (stars.size() < maxStars) stars.push_back(star);
            else if (maxStars) {
                random ^= random >> 12; random ^= random << 25; random ^= random >> 27;
                uint64_t slot = (random * 2685821657736338717ULL) % seen;
                if (slot < maxStars) stars[size_t(slot)] = star;
            }
        }
    }
    colorGalaxyBySize(stars);
    return true;
}
