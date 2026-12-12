#pragma once

#include <cstdint>

namespace cyber3ds {

// Pure arithmetic result. This helper does not read or mutate CPU state.
struct ArmAluResult {
    std::uint32_t value;
    bool carry;
    bool overflow;
};

ArmAluResult armAddWithCarry(std::uint32_t left, std::uint32_t right,
                             bool carryIn) noexcept;
ArmAluResult armSubtractWithCarry(std::uint32_t left, std::uint32_t right,
                                  bool carryIn) noexcept;

}  // namespace cyber3ds
