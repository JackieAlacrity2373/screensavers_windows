#include "../common/rule110.h"
#include <cassert>

int main() {
    for (int n = 0; n < 8; ++n) {
        std::vector<uint8_t> row = {uint8_t((n >> 2) & 1), uint8_t((n >> 1) & 1), uint8_t(n & 1)};
        assert(rule110::next(row)[1] == ((110 >> n) & 1));
    }
    assert(rule110::next({}).empty());
    assert((rule110::next({1, 0, 0}) == std::vector<uint8_t>{1, 0, 0}));
    auto pixels = rule110::pattern();
    assert(pixels.size() == size_t(rule110::width * rule110::height));
    for (int y = 0; y + 1 < rule110::height; ++y) {
        auto first = pixels.begin() + y * rule110::width;
        std::vector<uint8_t> row(first, first + rule110::width);
        auto next = rule110::next(row);
        assert(std::equal(next.begin(), next.end(), first + rule110::width));
    }
}
