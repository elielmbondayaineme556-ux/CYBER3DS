#include "arm_thumb_executor.h"

#include <cassert>
#include <cstdint>

using namespace cyber3ds;

int main() {
    ArmCpuState state{};
    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);

    // MOVS r3, #0xA5 updates N/Z and preserves C/V.
    writeArmStatusFlag(state, ArmStatusFlag::Carry, true);
    writeArmStatusFlag(state, ArmStatusFlag::Overflow, true);
    assert(executeArmThumbInstruction(state, 0x23A5U) ==
           ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[3] == 0xA5U);
    assert(!readArmStatusFlag(state, ArmStatusFlag::Negative));
    assert(!readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    assert(readArmStatusFlag(state, ArmStatusFlag::Overflow));

    // ADDS r1, #0x12.
    state.registers[1] = 0xFFFFFFF0U;
    assert(executeArmThumbInstruction(state, 0x3112U) ==
           ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[1] == 2U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    assert(!readArmStatusFlag(state, ArmStatusFlag::Zero));

    // SUBS r4, #0x34.
    state.registers[4] = 0x20U;
    assert(executeArmThumbInstruction(state, 0x3C34U) ==
           ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[4] == 0xFFFFFFECU);
    assert(readArmStatusFlag(state, ArmStatusFlag::Negative));
    assert(!readArmStatusFlag(state, ArmStatusFlag::Carry));

    // CMP r2, #0x7F changes flags but preserves r2.
    state.registers[2] = 0x7FU;
    assert(executeArmThumbInstruction(state, 0x2A7FU) ==
           ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[2] == 0x7FU);
    assert(readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));

    // LSL r0, r0, #1.
    state.registers[0] = 0x80000001U;
    assert(executeArmThumbInstruction(state, 0x0040U) ==
           ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[0] == 2U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));

    // No execution outside Thumb state; unsupported formats remain rejected.
    writeArmInstructionSetState(state, ArmInstructionSetState::kA32);
    assert(executeArmThumbInstruction(state, 0x2001U) ==
           ArmThumbExecuteStatus::kInvalidState);
    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);
    assert(executeArmThumbInstruction(state, 0xE000U) ==
           ArmThumbExecuteStatus::kUnsupported);
    return 0;
}
