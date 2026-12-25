#include "arm_condition_state.h"

#include <cassert>
#include <cstdint>
#include <iostream>

int main() {
    using cyber3ds::ArmCpuState;
    using cyber3ds::ArmStatusFlag;

    ArmCpuState state{};
    assert(!cyber3ds::evaluateArmConditionForState(0x0U, state));
    assert(cyber3ds::evaluateArmConditionForState(0x1U, state));
    assert(cyber3ds::evaluateArmConditionForState(0xEU, state));
    assert(!cyber3ds::evaluateArmConditionForState(0xFU, state));

    cyber3ds::writeArmStatusFlag(state, ArmStatusFlag::Zero, true);
    assert(cyber3ds::evaluateArmConditionForState(0x0U, state));
    assert(!cyber3ds::evaluateArmConditionForState(0x1U, state));

    cyber3ds::writeArmStatusFlag(state, ArmStatusFlag::Carry, true);
    assert(!cyber3ds::evaluateArmConditionForState(0x8U, state));
    assert(cyber3ds::evaluateArmConditionForState(0x9U, state));

    cyber3ds::writeArmStatusFlag(state, ArmStatusFlag::Zero, false);
    assert(cyber3ds::evaluateArmConditionForState(0x8U, state));
    assert(!cyber3ds::evaluateArmConditionForState(0x9U, state));

    cyber3ds::writeArmStatusFlag(state, ArmStatusFlag::Negative, true);
    cyber3ds::writeArmStatusFlag(state, ArmStatusFlag::Overflow, true);
    assert(cyber3ds::evaluateArmConditionForState(0xAU, state));
    assert(!cyber3ds::evaluateArmConditionForState(0xBU, state));

    const std::uint32_t savedCpsr = state.cpsr;
    const std::uint32_t savedR0 = state.registers[0];
    (void)cyber3ds::evaluateArmConditionForState(0xCU, state);
    assert(state.cpsr == savedCpsr);
    assert(state.registers[0] == savedR0);

    // Verify the CPSR bridge for every NZCV combination and condition.
    for (unsigned bits = 0; bits < 16U; ++bits) {
        ArmCpuState sample{};
        cyber3ds::writeArmStatusFlag(sample, ArmStatusFlag::Negative, (bits & 8U) != 0);
        cyber3ds::writeArmStatusFlag(sample, ArmStatusFlag::Zero, (bits & 4U) != 0);
        cyber3ds::writeArmStatusFlag(sample, ArmStatusFlag::Carry, (bits & 2U) != 0);
        cyber3ds::writeArmStatusFlag(sample, ArmStatusFlag::Overflow, (bits & 1U) != 0);
        const auto before = sample.cpsr;
        const auto flags = cyber3ds::readArmConditionFlags(sample);
        assert(flags.negative == ((bits & 8U) != 0));
        assert(flags.zero == ((bits & 4U) != 0));
        assert(flags.carry == ((bits & 2U) != 0));
        assert(flags.overflow == ((bits & 1U) != 0));
        for (unsigned cond = 0; cond < 256U; ++cond) {
            const auto code = static_cast<std::uint8_t>(cond);
            assert(cyber3ds::evaluateArmConditionForState(code, sample) ==
                   cyber3ds::evaluateArmCondition(code, flags));
            assert(sample.cpsr == before);
        }
    }

    std::cout << "ARM CPSR condition bridge tests passed\n";
    return 0;
}
