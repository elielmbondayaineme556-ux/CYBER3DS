#include "arm_alu.h"

#include <cstdint>

namespace cyber3ds {
namespace {

ArmAluResult addWithCarry(std::uint32_t left, std::uint32_t right,
                          bool carryIn) noexcept {
    const std::uint64_t wide = static_cast<std::uint64_t>(left)
            + static_cast<std::uint64_t>(right)
            + (carryIn ? 1ULL : 0ULL);
    const std::uint32_t result = static_cast<std::uint32_t>(wide);
    const bool carryOut = (wide >> 32U) != 0U;
    const bool overflow = ((~(left ^ right) & (left ^ result)) & 0x80000000U) != 0U;
    return {result, carryOut, overflow};
}

}  // namespace

ArmAluResult armAddWithCarry(std::uint32_t left, std::uint32_t right,
                             bool carryIn) noexcept {
    return addWithCarry(left, right, carryIn);
}

ArmAluResult armSubtractWithCarry(std::uint32_t left, std::uint32_t right,
                                  bool carryIn) noexcept {
    return addWithCarry(left, ~right, carryIn);
}

}  // namespace cyber3ds
