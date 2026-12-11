#include "carousel_schedule.h"
#include <cassert>

int main() {
    assert(carousel::advance(0, -1, 4) == 3);
    assert(carousel::advance(3, 1, 4) == 0);
    assert(carousel::advance(0, -5, 4) == 3);
    assert(carousel::advance(1, 0, 4) == 1);
    assert(carousel::duration(L"phoenix.scr") == 17.5);
    assert(carousel::duration(L"rule90.scr") == 27.4);
    assert(carousel::duration(L"rule110.scr") == 28.2);
    assert(carousel::duration(L"lenia.scr") == 150.0);
    assert(carousel::duration(L"penrose.scr") == 60.0);
    assert(carousel::duration(L"hexagon_frost.scr") == 60.0);
    assert(carousel::needsDesktop(L"blackhole.scr"));
    assert(carousel::needsDesktop(L"penrose.scr"));
    assert(carousel::needsDesktop(L"hexagon_frost.scr"));
    assert(!carousel::needsDesktop(L"liquid.scr"));
    assert(carousel::duration(L"unknown.scr") == 120.0);
}
