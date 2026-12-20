#include "arm_thumb_step.h"

#include <array>
#include <cassert>
#include <cstdint>

using namespace cyber3ds;

int main() {
    std::array<std::uint8_t, 16U> bytes{};
    ArmMemoryBus memory(bytes.data(), bytes.size());
    ArmCpuState state{};
    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);

    // MOVS r0, #42: fetch, execute, and advance PC by one halfword.
    assert(memory.write16(0U, 0x202AU));
    state.registers[kArmProgramCounter] = 0U;
    auto result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.fetchStatus == ArmThumbFetchStatus::kReady);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(result.instructionHalfword == 0x202AU);
    assert(state.registers[0] == 42U);
    assert(state.registers[kArmProgramCounter] == 2U);

    // Unsupported encoding must not advance PC.
    assert(memory.write16(2U, 0xE000U));
    result = executeArmThumbFetchedStep(2U, state, memory);
    assert(result.fetchStatus == ArmThumbFetchStatus::kReady);
    assert(result.executeStatus == ArmThumbExecuteStatus::kUnsupported);
    assert(state.registers[kArmProgramCounter] == 2U);

    // Out-of-range fetch must not mutate registers or PC.
    const std::uint32_t before = state.registers[0];
    result = executeArmThumbFetchedStep(16U, state, memory);
    assert(result.fetchStatus == ArmThumbFetchStatus::kMemoryOutOfRange);
    assert(state.registers[0] == before);
    assert(state.registers[kArmProgramCounter] == 2U);

    // Wrong instruction-set state is rejected without mutation.
    writeArmInstructionSetState(state, ArmInstructionSetState::kA32);
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.fetchStatus == ArmThumbFetchStatus::kWrongInstructionSetState);
    assert(state.registers[kArmProgramCounter] == 2U);
    // Conditional branch EQ is taken when Z is set: B.EQ +2 -> PC + 6.\n    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);\n    writeArmStatusFlag(state, ArmStatusFlag::Zero, true);\n    assert(memory.write16(0U, 0xD001U));\n    result = executeArmThumbFetchedStep(0U, state, memory);\n    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);\n    assert(state.registers[kArmProgramCounter] == 6U);\n\n    // B.NE is not taken when Z is set and advances by one halfword.\n    writeArmStatusFlag(state, ArmStatusFlag::Zero, true);\n    assert(memory.write16(2U, 0xD101U));\n    result = executeArmThumbFetchedStep(2U, state, memory);\n    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);\n    assert(state.registers[kArmProgramCounter] == 4U);\n\n    // A negative conditional displacement branches backwards. B.EQ -8 at 6 -> 2.\n    assert(memory.write16(6U, 0xD0FCU));\n    result = executeArmThumbFetchedStep(6U, state, memory);\n    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);\n    assert(state.registers[kArmProgramCounter] == 2U);\n\n    // Reserved condition 0xE is rejected without changing PC.\n    assert(memory.write16(8U, 0xDE00U));\n    result = executeArmThumbFetchedStep(8U, state, memory);\n    assert(result.executeStatus == ArmThumbExecuteStatus::kUnsupported);\n    assert(state.registers[kArmProgramCounter] == 2U);\n    return 0;
}
