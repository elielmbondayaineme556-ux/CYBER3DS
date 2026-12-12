#pragma once

#include <cstdint>

namespace cyber3ds {

struct ArmConditionFlags {
    bool negative;
    bool zero;
    bool carry;
    bool overflow;
};

// Evaluates ARM A32 condition codes 0x0 through 0xE.
// Reserved condition 0xF is always rejected (false).
bool evaluateArmCondition(std::uint8_t condition,
                          const ArmConditionFlags& flags) noexcept;

}  // namespace cyber3ds
