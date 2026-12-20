#include "input_snapshot.h"
#include <cassert>
using namespace cyber3ds;

int main() {
    InputState buttons;
    TouchInput touch;

    InputSnapshot snapshot = captureInputSnapshot(buttons, touch);
    assert(snapshot.buttons == 0U);
    assert(!snapshot.touch.pressed);
    assert(snapshot.touch.x == 0U && snapshot.touch.y == 0U);

    buttons.setButtons((1U << 1U) | (1U << 5U));
    assert(touch.update(123U, 87U, true));
    snapshot = captureInputSnapshot(buttons, touch);
    assert(snapshot.buttons == ((1U << 1U) | (1U << 5U)));
    assert(snapshot.touch.pressed);
    assert(snapshot.touch.x == 123U && snapshot.touch.y == 87U);

    assert(touch.update(0U, 0U, false));
    snapshot = captureInputSnapshot(buttons, touch);
    assert(snapshot.buttons == ((1U << 1U) | (1U << 5U)));
    assert(!snapshot.touch.pressed);
    assert(snapshot.touch.x == 0U && snapshot.touch.y == 0U);

    buttons.setButtons(0xFFFFFFFFU);
    snapshot = captureInputSnapshot(buttons, touch);
    assert(snapshot.buttons == kSupportedButtonMask);
}
