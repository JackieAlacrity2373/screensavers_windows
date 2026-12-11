#pragma once
#include <cstddef>
#include <string>

namespace carousel {
inline bool needsDesktop(const std::wstring& name) {
    return name == L"blackhole.scr" || name == L"penrose.scr" || name == L"hexagon_frost.scr";
}

inline double duration(const std::wstring& name) {
    if (name == L"phoenix.scr") return 17.5;
    if (name == L"julia.scr") return 60.0;
    if (name == L"rule90.scr") return 27.4;
    if (name == L"rule110.scr") return 28.2;
    if (name == L"lenia.scr") return 150.0;
    if (name == L"penrose.scr") return 60.0;
    if (name == L"hexagon_frost.scr") return 60.0;
    return 120.0;
}

inline size_t advance(size_t index, int delta, size_t count) {
    long long n = static_cast<long long>(count);
    long long next = (static_cast<long long>(index) + delta) % n;
    return static_cast<size_t>(next < 0 ? next + n : next);
}
}
