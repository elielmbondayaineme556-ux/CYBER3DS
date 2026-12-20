#include "input_port.h"
#include <cassert>
using namespace cyber3ds;

int main() {
    InputState buttons;
    TouchInput touch;
    buttons.setButtons((1U << 0U) | (1U << 7U));
    assert(touch.update(123U, 87U, true));
    const InputSnapshot snapshot = captureInputSnapshot(buttons, touch);
    // The port owns a value snapshot: later UI changes must not mutate it.\n    buttons.setButtons(0U);\n    assert(touch.update(9U, 11U, false));\n    const InputPort port(snapshot);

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
