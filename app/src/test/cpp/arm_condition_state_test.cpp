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

    std::cout << "ARM CPSR condition bridge tests passed\n";
    return 0;
}
