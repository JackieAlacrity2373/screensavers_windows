#include "reaction_cycle.h"
#include <cassert>
#include <vector>

int main() {
    ReactionCycle cycle;
    std::vector<float> state(200, 0.0f);
    for (int i = 0; i < 90; ++i) state[2 * i + 1] = 0.2f;
    for (int t = 0; t <= 15; ++t) assert(!cycle.observe(t, state.data(), 100));

    state[181] = 0.01f;
    assert(!cycle.observe(16, state.data(), 100));
    for (int t = 17; t < 26; ++t) assert(!cycle.observe(t, state.data(), 100));
    assert(cycle.observe(26, state.data(), 100));

    cycle.reset();
    assert(!cycle.observe(27, state.data(), 100));
    assert(!cycle.observe(28, state.data(), 100));
    for (int t = 29; t <= 36; ++t) assert(!cycle.observe(t, state.data(), 100));
    for (int i = 0; i < 5; ++i) state[2 * i + 1] = 0.5f;
    assert(!cycle.observe(37, state.data(), 100));
    for (int t = 38; t <= 47; ++t) assert(!cycle.observe(t, state.data(), 100));
    assert(cycle.observe(48, state.data(), 100));

    cycle.reset();
    assert(!cycle.observe(0, state.data(), 100));
    assert(!cycle.observe(1, state.data(), 100));
    assert(!cycle.observe(12, state.data(), 100));
}
