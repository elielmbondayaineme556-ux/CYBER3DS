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

    // Compare both operations against independent wide signed/unsigned arithmetic.
    // Include deterministic pseudo-random inputs and both carry-in values.
    std::uint32_t seed = 0x12345678U;
    const auto next = [&seed]() {
        seed = seed * 1664525U + 1013904223U;
        return seed;
    };
    const auto signedValue = [](std::uint32_t x) -> std::int64_t {
        return (x & 0x80000000U) != 0U
                ? static_cast<std::int64_t>(x) - 0x100000000LL
                : static_cast<std::int64_t>(x);
    };
    for (unsigned i = 0; i < 4096U; ++i) {
        const auto left = next();
        const auto right = next();
        for (unsigned carry = 0; carry < 2U; ++carry) {
            const auto sum = static_cast<std::uint64_t>(left) + right + carry;
            const auto signedSum = signedValue(left) + signedValue(right) + carry;
            const auto add = armAddWithCarry(left, right, carry != 0U);
            assert(add.value == static_cast<std::uint32_t>(sum));
            assert(add.carry == (sum > kMax));
            assert(add.overflow == (signedSum < -2147483648LL || signedSum > 2147483647LL));
            const auto difference = static_cast<std::int64_t>(left)
                    - static_cast<std::int64_t>(right) - (1LL - carry);
            const auto signedDifference = signedValue(left) - signedValue(right) - (1LL - carry);
            const auto sub = armSubtractWithCarry(left, right, carry != 0U);
            assert(sub.value == static_cast<std::uint32_t>(difference));
            assert(sub.carry == (difference >= 0));
            assert(sub.overflow == (signedDifference < -2147483648LL || signedDifference > 2147483647LL));
        }
    }

    // Exhaustive low-byte pairs at signed and unsigned boundaries.
    for (std::uint32_t a = 0; a < 256U; ++a) {
        for (std::uint32_t b = 0; b < 256U; ++b) {
            for (unsigned carry = 0; carry < 2U; ++carry) {
                const std::uint32_t left = 0x7FFFFF00U | a;
                const std::uint32_t right = b;
                const std::int64_t sum = signedValue(left) + signedValue(right) + carry;
                const auto result = armAddWithCarry(left, right, carry != 0U);
                assert(result.value == static_cast<std::uint32_t>(sum));
                assert(result.overflow == (sum > 2147483647LL));
                const std::int64_t diff = signedValue(left) - signedValue(right) - (1LL - carry);
                const auto sub = armSubtractWithCarry(left, right, carry != 0U);
                assert(sub.value == static_cast<std::uint32_t>(diff));
                assert(sub.overflow == (diff < -2147483648LL || diff > 2147483647LL));
            }
        }
    }

    std::cout << "ARM ALU arithmetic tests passed\\n";
    return 0;
}
