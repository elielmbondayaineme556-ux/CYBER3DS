#include "input_port.h"
#include <cassert>
using namespace cyber3ds;

int main() {
    InputState buttons;
    TouchInput touch;
    buttons.setButtons((1U << 0U) | (1U << 7U));
    assert(touch.update(123U, 87U, true));
    const InputSnapshot snapshot = captureInputSnapshot(buttons, touch);

    // InputPort owns a value snapshot, independent of later UI updates.
    buttons.setButtons(0U);
    assert(touch.update(9U, 11U, false));
    const InputPort port(snapshot);

    std::uint32_t value = 0xFFFFFFFFU;
    assert(port.read32(InputPort::kButtonsOffset, value));
    assert(value == ((1U << 0U) | (1U << 7U)));

    assert(port.read32(InputPort::kTouchCoordinatesOffset, value));
    assert(value == (123U | (87U << 16U)));

    assert(port.read32(InputPort::kTouchStatusOffset, value));
    assert(value == 1U);

    assert(!port.read32(0x0CU, value));
    assert(value == 1U);
}
