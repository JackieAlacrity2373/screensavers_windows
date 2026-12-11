#include "../common/prime_spiral.h"
#include <cassert>
#include <cmath>
#include <numeric>

int main() {
    using namespace primeSpiral;
    assert(makePoints(1).empty());
    const int primes[] = {2, 3, 5, 7, 11, 13, 17, 19, 23, 29};
    auto points = makePoints(30);
    assert(points.size() == sizeof(primes) / sizeof(primes[0]));
    for (size_t i = 0; i < points.size(); ++i) {
        double p = primes[i];
        assert(std::abs(points[i].x - p * std::cos(p)) < 1e-5);
        assert(std::abs(points[i].y - p * std::sin(p)) < 1e-5);
        assert(std::abs(points[i].residue - (primes[i] % 44) / 44.0) < 1e-6);
    }
    assert(makePoints(limit).size() == 148933);
    int eligible = 0;
    for (int i = 0; i < 44; ++i) eligible += std::gcd(i, 44) == 1;
    assert(eligible == 20);
    assert(std::abs(radius(0) - nearRadius) < 1e-8);
    assert(std::abs(radius(120) - farRadius) < 1e-6);
    assert(std::abs(radius(240) - nearRadius) < 1e-8);
    for (int t = 0; t < 120; ++t) {
        assert(radius(t) < radius(t + 1));
        assert(std::abs(std::log(radius(t) / radius(240 - t))) < 1e-12);
    }
}
