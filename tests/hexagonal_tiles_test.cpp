#include "hexagonal_tiles.h"
#include <cassert>
#include <cmath>
#include <set>
#include <utility>

int main() {
    auto cells = hexagonalTiles::makePatch();
    std::set<std::pair<int, int>> indices;
    for (const auto& cell : cells) {
        assert(indices.emplace(cell.q, cell.r).second);
        assert(std::abs(cell.x) <= 1.35 && std::abs(cell.y) <= 1.35);
    }
    const int neighbors[][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, -1}, {-1, 1}};
    for (const auto& cell : cells) {
        if (std::abs(cell.x) > 1 || std::abs(cell.y) > 1) continue;
        for (const auto& offset : neighbors)
            assert(indices.count({cell.q + offset[0], cell.r + offset[1]}) == 1);
    }
    for (int iy = -50; iy <= 50; ++iy) {
        for (int ix = -50; ix <= 50; ++ix) {
            double x = ix / 50.0, y = iy / 50.0;
            bool covered = false;
            for (const auto& cell : cells) {
                double dx = std::abs(x - cell.x) / hexagonalTiles::radius;
                double dy = std::abs(y - cell.y) / hexagonalTiles::radius;
                if (dx <= 1.0 + 1e-10 && dy <= hexagonalTiles::root3 / 2.0 + 1e-10 &&
                    hexagonalTiles::root3 * dx + dy <= hexagonalTiles::root3 + 1e-10) {
                    covered = true;
                    break;
                }
            }
            assert(covered);
        }
    }
}
