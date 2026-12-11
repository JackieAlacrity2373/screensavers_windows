#include "../common/rule110.h"
#include <cassert>

int main() {
    const uint8_t expected[] = {0, 1, 1, 1, 0, 1, 1, 0};
    const uint8_t rule30[] = {0, 1, 1, 1, 1, 0, 0, 0};
    for (int n = 0; n < 8; ++n) {
        std::vector<uint8_t> row = {uint8_t((n >> 2) & 1), uint8_t((n >> 1) & 1), uint8_t(n & 1)};
        assert(rule110::next(row)[1] == expected[n]);
        assert(elementaryAutomaton::next(row, 30)[1] == rule30[n]);
    }
    assert(rule110::next({}).empty());
    assert((rule110::next({1, 0, 0}) == std::vector<uint8_t>{1, 0, 0}));
    auto pixels = rule110::pattern();
    assert(pixels.size() == size_t(rule110::width * rule110::height));
    std::mt19937 random(110);
    for (int x = 0; x < rule110::width; ++x)
        assert(pixels[x] == uint8_t(random() & 1));
    for (int y = 0; y + 1 < rule110::height; ++y) {
        auto first = pixels.begin() + y * rule110::width;
        for (int x = 0; x < rule110::width; ++x) {
            int left = x > 0 ? first[x - 1] : 0;
            int right = x + 1 < rule110::width ? first[x + 1] : 0;
            int neighborhood = left * 4 + first[x] * 2 + right;
            assert(first[rule110::width + x] == expected[neighborhood]);
        }
    }
}
