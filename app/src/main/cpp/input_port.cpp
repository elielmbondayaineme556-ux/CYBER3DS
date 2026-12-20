#include "input_port.h"

namespace cyber3ds {
InputPort::InputPort(const InputSnapshot& snapshot) noexcept
    : snapshot_(snapshot) {}

bool InputPort::read32(std::uint32_t offset,
                       std::uint32_t& value) const noexcept {
    switch (offset) {
        case kButtonsOffset:
            value = snapshot_.buttons;
            return true;
        case kTouchCoordinatesOffset:
            value = (snapshot_.touch.x & 0xFFFFU) |
                    ((snapshot_.touch.y & 0xFFFFU) << 16U);
            return true;
        case kTouchStatusOffset:
            value = snapshot_.touch.pressed ? 1U : 0U;
            return true;
        default:
            return false;
    }
}
}
