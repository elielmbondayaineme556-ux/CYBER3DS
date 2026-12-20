#include "input_state.h"
namespace cyber3ds {
void InputState::setButtons(std::uint32_t mask) noexcept {
    buttonMask_ = mask & kSupportedButtonMask;
}
}
