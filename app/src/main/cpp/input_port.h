#pragma once
#include "input_snapshot.h"
#include <cstdint>

namespace cyber3ds {
// Internal prototype input port. Offsets are private to CYBER3DS and are
// deliberately not presented as Nintendo 3DS hardware register addresses.
class InputPort final {
public:
    static constexpr std::uint32_t kButtonsOffset = 0x00U;
    static constexpr std::uint32_t kTouchCoordinatesOffset = 0x04U;
    static constexpr std::uint32_t kTouchStatusOffset = 0x08U;

    explicit InputPort(const InputSnapshot& snapshot) noexcept;
    bool read32(std::uint32_t offset, std::uint32_t& value) const noexcept;

private:
    InputSnapshot snapshot_;
};
}
