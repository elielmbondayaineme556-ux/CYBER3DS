#include "touch_input.h"
namespace cyber3ds {
bool TouchInput::update(std::uint32_t x, std::uint32_t y, bool pressed) noexcept {
    if (!pressed) {
        state_ = {false, 0, 0};
        return true;
    }
    if (x >= 320U || y >= 240U) return false;
    state_ = {true, static_cast<std::uint16_t>(x), static_cast<std::uint16_t>(y)};
    return true;
}
}
