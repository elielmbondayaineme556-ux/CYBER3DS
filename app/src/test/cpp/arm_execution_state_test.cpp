#include "arm_cpu_state.h"

#include <cassert>
#include <cstdint>
#include <iostream>

int main() {
    cyber3ds::ArmCpuState state{};
    using cyber3ds::ArmInstructionSetState;

    assert(cyber3ds::readArmInstructionSetState(state) ==
           ArmInstructionSetState::kA32);

    state.cpsr = 0xF0000000U | 0x00000003U;
    cyber3ds::writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);
    assert(cyber3ds::readArmInstructionSetState(state) ==
           ArmInstructionSetState::kThumb);
    assert((state.cpsr & 0xF0000000U) == 0xF0000000U);
    assert((state.cpsr & 0x00000003U) == 0x00000003U);
    assert((state.cpsr & cyber3ds::kArmCpsrThumbStateMask) != 0U);

    cyber3ds::writeArmInstructionSetState(state, ArmInstructionSetState::kA32);
    assert(cyber3ds::readArmInstructionSetState(state) ==
           ArmInstructionSetState::kA32);
    assert((state.cpsr & 0xF0000000U) == 0xF0000000U);
    assert((state.cpsr & 0x00000003U) == 0x00000003U);
    assert((state.cpsr & cyber3ds::kArmCpsrThumbStateMask) == 0U);

    std::cout << "ARM instruction-set state tests passed\n";
    return 0;
}
