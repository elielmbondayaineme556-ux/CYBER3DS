#include "arm_alu.h"

#include <cassert>
#include <cstdint>
#include <iostream>
#include <limits>

int main() {
    using cyber3ds::armAddWithCarry;
    using cyber3ds::armSubtractWithCarry;
    constexpr std::uint32_t kMax = std::numeric_limits<std::uint32_t>::max();

    auto result = armAddWithCarry(1U, 2U, false);
    assert(result.value == 3U && !result.carry && !result.overflow);

    result = armAddWithCarry(kMax, 1U, false);
    assert(result.value == 0U && result.carry && !result.overflow);

    result = armAddWithCarry(0x7FFFFFFFU, 1U, false);
    assert(result.value == 0x80000000U && !result.carry && result.overflow);

    result = armAddWithCarry(kMax, 0U, true);
    assert(result.value == 0U && result.carry && !result.overflow);

    result = armSubtractWithCarry(5U, 3U, true);
    assert(result.value == 2U && result.carry && !result.overflow);

    result = armSubtractWithCarry(3U, 5U, true);
    assert(result.value == kMax - 1U && !result.carry && !result.overflow);

    result = armSubtractWithCarry(0x80000000U, 1U, true);
    assert(result.value == 0x7FFFFFFFU && true == result.carry && result.overflow);

    result = armSubtractWithCarry(0U, 0U, false);
    assert(result.value == kMax && !result.carry && !result.overflow);

    // Signed overflow and carry/borrow boundaries.
    result = armAddWithCarry(0x80000000U, 0x80000000U, false);
    assert(result.value == 0U && result.carry && result.overflow);

    result = armAddWithCarry(0x7FFFFFFFU, 0x7FFFFFFFU, true);
    assert(result.value == 0xFFFFFFFFU && !result.carry && result.overflow);

    result = armSubtractWithCarry(0x80000000U, 0xFFFFFFFFU, true);
    assert(result.value == 0x80000001U && !result.carry && !result.overflow);

    result = armSubtractWithCarry(0x7FFFFFFFU, 0xFFFFFFFFU, true);
    assert(result.value == 0x80000000U && !result.carry && result.overflow);

    result = armSubtractWithCarry(0U, 1U, true);
    assert(result.value == kMax && !result.carry && !result.overflow);

    std::cout << "ARM ALU arithmetic tests passed\\n";
    return 0;
}
