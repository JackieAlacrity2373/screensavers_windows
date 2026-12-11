#include "../common/rule90.h"
#include <cassert>

int main() {
    assert(rule90::next({}).empty());
    assert((rule90::next({1, 0, 0, 0}) == std::vector<uint8_t>{0, 1, 0, 0}));
    assert((rule90::next({1, 0, 1}) == std::vector<uint8_t>{0, 0, 0}));
    assert((rule90::next({0, 1, 0}) == std::vector<uint8_t>{1, 0, 1}));

    auto pixels = rule90::pattern();
    assert(pixels.size() == size_t(rule90::width * rule90::height));
    for (int y = 0; y < rule90::height; ++y) {
        int live = 0;
        for (int x = 0; x < rule90::width; ++x) {
            int offset = x - rule90::width / 2;
            bool expected = false;
            if (offset >= -y && offset <= y && (y + offset) % 2 == 0) {
                int k = (y + offset) / 2;
                expected = (k & y) == k;
            }
            assert((pixels[y * rule90::width + x] != 0) == expected);
            live += pixels[y * rule90::width + x];
        }
        if (y == 0) assert(live == 1);
        if (y == 128) assert(live == 2);
        if (y == 255) assert(live == 256);
    }
}
