#include "touch_input.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    TouchInput input;
    TouchState state = input.state();
    assert(!state.pressed && state.x == 0 && state.y == 0);
    assert(input.update(0, 0, true));
    state = input.state();
    assert(state.pressed && state.x == 0 && state.y == 0);
    assert(input.update(319, 239, true));
    state = input.state();
    assert(state.pressed && state.x == 319 && state.y == 239);
    assert(!input.update(320, 100, true));
    assert(!input.update(100, 240, true));
    state = input.state();
    assert(state.pressed && state.x == 319 && state.y == 239);
    assert(input.update(0, 0, false));
    state = input.state();
    assert(!state.pressed && state.x == 0 && state.y == 0);
}
