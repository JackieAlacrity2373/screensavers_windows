#include "../viz/crystal_bloom.cpp"
#include <cassert>

int main() {
    const int expected[3][3] = {{6, 0, 0}, {8, 0, 0}, {4, 6, 8}};
    for (int generation = 0; generation < 3; ++generation) {
        std::vector<Branch> branches = makeBloom(generation, 123);
        std::vector<double> angles[3];
        for (const Branch& branch : branches) {
            int flake = branch.flake < 0 ? 0 : int(branch.flake);
            assert(flake >= 0 && flake < 3);
            assert(generation < 2 ? branch.scale == 1.0f : branch.scale < 1.0f);
            if (branch.x0 == 0 && branch.y0 == 0)
                angles[flake].push_back(std::atan2(branch.y1, branch.x1));
        }
        for (int flake = 0; flake < 3; ++flake) {
            std::vector<double>& a = angles[flake];
            assert(a.size() == size_t(expected[generation][flake]));
            if (a.empty()) continue;
            std::sort(a.begin(), a.end());
            for (size_t i = 0; i < a.size(); ++i) {
                double gap = i + 1 < a.size() ? a[i + 1] - a[i] : a[0] + 2.0 * pi - a[i];
                assert(std::abs(gap - 2.0 * pi / a.size()) < 1e-5);
            }
        }

        float minX = 1, maxX = 0, minY = 1, maxY = 0;
        for (uint32_t seed = 0; seed < 32; ++seed) {
            std::vector<Branch> branches = makeBloom(2, seed);
            std::vector<Branch> repeated = makeBloom(2, seed);
            float x[3] = {-1, -1, -1}, y[3] = {-1, -1, -1};
            assert(branches.size() == repeated.size());
            for (size_t i = 0; i < branches.size(); ++i) {
                const Branch& b = branches[i];
                int flake = int(b.flake);
                assert(flake >= 0 && flake < 3);
                assert(b.positionX >= 0 && b.positionX <= 1 && b.positionY >= 0 && b.positionY <= 1);
                assert(b.positionX == repeated[i].positionX && b.positionY == repeated[i].positionY);
                if (x[flake] < 0) { x[flake] = b.positionX; y[flake] = b.positionY; }
                assert(x[flake] == b.positionX && y[flake] == b.positionY);
            }
            for (int i = 0; i < 3; ++i) {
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
