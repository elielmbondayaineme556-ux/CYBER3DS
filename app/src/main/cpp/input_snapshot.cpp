#include "input_snapshot.h"

namespace cyber3ds {
InputSnapshot captureInputSnapshot(const InputState& buttons,
                                   const TouchInput& touch) noexcept {
    return {buttons.buttonMask(), touch.state()};
}
}
