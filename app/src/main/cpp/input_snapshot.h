#pragma once
#include "input_state.h"
#include "touch_input.h"
#include <cstdint>

namespace cyber3ds {
struct InputSnapshot {
    std::uint32_t buttons;
    TouchState touch;
};

InputSnapshot captureInputSnapshot(const InputState& buttons,
                                   const TouchInput& touch) noexcept;
}
