#include "../viz/crystal_bloom.cpp"
#include <cassert>

int main() {
    for (int generation = 0; generation < 3; ++generation) {
        std::vector<Branch> branches = makeBloom(generation, 123);
        std::vector<size_t> branchCounts(5);
        for (const Branch& branch : branches) {
            int flake = branch.flake < 0 ? 0 : int(branch.flake);
            assert(flake >= 0 && flake < 5);
            assert(generation < 2 ? branch.scale == 1.0f : branch.scale < 1.0f);
            assert(std::isfinite(branch.x0) && std::isfinite(branch.y0));
            assert(std::isfinite(branch.x1) && std::isfinite(branch.y1));
            ++branchCounts[flake];
        }
        if (generation < 2) assert(branchCounts[0] > 0);
        if (generation >= 2)
            for (size_t count : branchCounts) assert(count > 0);

        float minX = 1, maxX = 0, minY = 1, maxY = 0;
        for (uint32_t seed = 0; seed < 32; ++seed) {
            std::vector<Branch> branches = makeBloom(2, seed);
            std::vector<Branch> repeated = makeBloom(2, seed);
            float x[5] = {-1, -1, -1, -1, -1};
            float y[5] = {-1, -1, -1, -1, -1};
            assert(branches.size() == repeated.size());
            for (size_t i = 0; i < branches.size(); ++i) {
                const Branch& b = branches[i];
                int flake = int(b.flake);
                assert(flake >= 0 && flake < 5);
                assert(b.positionX >= 0 && b.positionX <= 1 && b.positionY >= 0 && b.positionY <= 1);
                assert(b.positionX == repeated[i].positionX && b.positionY == repeated[i].positionY);
                if (x[flake] < 0) { x[flake] = b.positionX; y[flake] = b.positionY; }
                assert(x[flake] == b.positionX && y[flake] == b.positionY);
            }
            for (int i = 0; i < 5; ++i) {
                assert(x[i] >= 0 && y[i] >= 0);
                minX = std::min(minX, x[i]); maxX = std::max(maxX, x[i]);
                minY = std::min(minY, y[i]); maxY = std::max(maxY, y[i]);
                for (int j = 0; j < i; ++j) {
                    float dx = x[i] - x[j], dy = y[i] - y[j];
                    assert(dx * dx + dy * dy >= 0.09f);
                }
            }
        }
        assert(minX < 0.1f && maxX > 0.9f && minY < 0.1f && maxY > 0.9f);
        std::vector<Branch> first = makeBloom(2, 123);
        std::vector<Branch> later = makeBloom(3, 123);
        assert(first[0].positionX != later[0].positionX || first[0].positionY != later[0].positionY);
    }
}
