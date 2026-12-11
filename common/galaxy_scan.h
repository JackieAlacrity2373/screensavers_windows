#pragma once
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cwchar>
#include <deque>
#include <string>
#include <vector>

struct GalaxyStar {
    float x, y, size, color, phase;
    uint64_t bytes;
};

struct GalaxyScanResult {
    size_t files = 0, directories = 0, errors = 0, skippedDirectories = 0;
    bool fileLimitReached = false;
};

inline uint64_t galaxyHash(uint64_t hash, const wchar_t* text) {
    for (; *text; ++text) {
        hash ^= static_cast<uint16_t>(*text);
        hash *= 1099511628211ULL;
    }
    hash ^= 0xffffu;
    hash *= 1099511628211ULL;
    return hash;
}

inline float galaxyRandom(uint64_t x) {
    x ^= x >> 30; x *= 0xbf58476d1ce4e5b9ULL;
    x ^= x >> 27; x *= 0x94d049bb133111ebULL;
    x ^= x >> 31;
    return float(x >> 40) / float(1u << 24);
}

inline GalaxyStar galaxyStar(uint64_t folder, uint64_t file, int arm, uint64_t bytes) {
    const float pi = 3.14159265358979323846f;
    float base = 0.06f + 0.84f * std::pow(galaxyRandom(folder + 11), 1.3f);
    float radius = std::max(0.035f, std::min(0.98f, base + (galaxyRandom(file + 17) - 0.5f) * 0.16f));
    float angle = arm * (2.0f * pi / 4.0f) + radius * 4.7f +
                  (galaxyRandom(folder + 23) - 0.5f) * 0.23f +
                  (galaxyRandom(file + 29) - 0.5f) * 0.34f;
    return {radius * std::cos(angle), radius * std::sin(angle),
            0.6f + galaxyRandom(file + 31), 0.5f,
            galaxyRandom(file + 41) * 2.0f * pi, bytes};
}

inline uint64_t galaxyFileSize(const WIN32_FIND_DATAW& entry) {
    return (uint64_t(entry.nFileSizeHigh) << 32) | entry.nFileSizeLow;
}

inline void colorGalaxyBySize(std::vector<GalaxyStar>& stars) {
    if (stars.empty()) return;
    std::vector<uint64_t> sizes;
    sizes.reserve(stars.size());
    for (const GalaxyStar& star : stars) sizes.push_back(star.bytes);
    std::sort(sizes.begin(), sizes.end());
    for (GalaxyStar& star : stars) {
        auto range = std::equal_range(sizes.begin(), sizes.end(), star.bytes);
        size_t first = size_t(range.first - sizes.begin());
        size_t last = size_t(range.second - sizes.begin() - 1);
        star.color = sizes.size() == 1 ? 0.5f :
                     float(double(first + last) / (2.0 * double(sizes.size() - 1)));
    }
}

template <typename Publish>
GalaxyScanResult scanGalaxy(const std::vector<std::wstring>& roots, size_t maxFiles,
                            size_t maxDirectories, Publish publish) {
    struct Folder { std::wstring path; uint64_t hash; int depth, arm; };
    std::vector<std::deque<Folder>> queues(roots.size());
    size_t queued = 0;
    for (size_t i = 0; i < roots.size() && queued < maxDirectories; ++i) {
        std::wstring root = roots[i];
        if (root.empty()) continue;
        if (root.back() != L'\\') root += L'\\';
        uint64_t hash = galaxyHash(14695981039346656037ULL, root.c_str());
        queues[i].push_back({root, hash, 0, 0});
        ++queued;
    }
    GalaxyScanResult result;
    bool remaining = true;
    while (remaining && result.files < maxFiles) {
        remaining = false;
        for (auto& queue : queues) {
            if (queue.empty() || result.files >= maxFiles) continue;
            remaining = true;
            Folder folder = std::move(queue.front());
            queue.pop_front();
            ++result.directories;
            WIN32_FIND_DATAW entry;
            HANDLE find = FindFirstFileExW((folder.path + L"*").c_str(), FindExInfoBasic,
                                          &entry, FindExSearchNameMatch, nullptr, 0);
            if (find == INVALID_HANDLE_VALUE) {
                if (GetLastError() != ERROR_FILE_NOT_FOUND) ++result.errors;
                continue;
            }
            std::vector<GalaxyStar> batch;
            DWORD error = ERROR_NO_MORE_FILES;
            do {
                if (std::wcscmp(entry.cFileName, L".") == 0 ||
                    std::wcscmp(entry.cFileName, L"..") == 0) continue;
                uint64_t hash = galaxyHash(folder.hash, entry.cFileName);
                if (entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                    if (entry.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) {
                        ++result.skippedDirectories;
                    } else if (queued < maxDirectories) {
                        int arm = folder.depth == 0 ? int(hash % 4) : folder.arm;
                        queue.push_back({folder.path + entry.cFileName + L'\\', hash, folder.depth + 1, arm});
                        ++queued;
                    } else {
                        ++result.skippedDirectories;
                    }
                } else {
                    int arm = folder.depth == 0 ? int(hash % 4) : folder.arm;
                    batch.push_back(galaxyStar(folder.hash, hash, arm, galaxyFileSize(entry)));
                    ++result.files;
                    if (result.files >= maxFiles) {
                        result.fileLimitReached = true;
                        break;
                    }
                }
            } while (FindNextFileW(find, &entry) || ((error = GetLastError()), false));
            if (error != ERROR_NO_MORE_FILES) ++result.errors;
            FindClose(find);
            if (!batch.empty()) publish(batch);
        }
    }
    return result;
}
