#include "galaxy_index.h"
#include <cstdio>
#include <limits>
#include <stdexcept>

int main() {
    SetErrorMode(SEM_FAILCRITICALERRORS);
    try {
        std::wstring directory = galaxyIndexDirectory();
        std::vector<GalaxyDrive> drives = galaxyLocalDrives();
        if (drives.empty()) throw std::runtime_error("No local drives were found.");
        HANDLE mutex = CreateMutexW(nullptr, FALSE, L"Local\\LiquidVisualizerGalaxyIndex");
        if (!mutex) throw std::runtime_error("Could not create the File Galaxy index lock.");
        DWORD wait = WaitForSingleObject(mutex, 0);
        if (wait != WAIT_OBJECT_0 && wait != WAIT_ABANDONED) {
            CloseHandle(mutex);
            throw std::runtime_error("Another File Galaxy indexer is already running.");
        }
        bool failed = false, indexed = false;
        for (const GalaxyDrive& drive : drives) {
            if (!drive.ready) {
                std::printf("Drive %lc is not ready; skipping it.\n", drive.root[0]);
                continue;
            }
            try {
                std::printf("Indexing arm %u (drive %lc)...\n", drive.arm + 1, drive.root[0]);
                std::fflush(stdout);
                GalaxyIndexWriter writer(galaxyIndexPath(directory, drive));
                std::wstring root = L"\\\\?\\" + drive.root;
                std::wstring excluded = L"\\\\?\\" + directory;
                GalaxyScanResult result = scanGalaxy({root}, std::numeric_limits<size_t>::max(),
                    std::numeric_limits<size_t>::max(),
                    [&writer](const std::vector<GalaxyStar>& batch) { writer.append(batch); },
                    int(drive.arm), excluded);
                writer.finish(drive, result);
                indexed = true;
                std::printf("Arm %u: %zu files, %zu directories, %zu errors, %zu skipped directories.\n",
                            drive.arm + 1, result.files, result.directories, result.errors, result.skippedDirectories);
                if (result.errors) failed = true;
            } catch (const std::runtime_error& error) {
                std::fprintf(stderr, "Arm %u: %s\n", drive.arm + 1, error.what());
                failed = true;
            }
        }
        ReleaseMutex(mutex);
        CloseHandle(mutex);
        if (!indexed) throw std::runtime_error("No accessible drives were indexed.");
        if (failed) {
            std::fprintf(stderr, "Indexing finished with errors; inaccessible locations were not indexed.\n");
            return 1;
        }
        return 0;
    } catch (const std::runtime_error& error) {
        std::fprintf(stderr, "File Galaxy: %s\n", error.what());
        return 1;
    }
}
