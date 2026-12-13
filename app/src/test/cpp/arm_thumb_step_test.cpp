#include "arm_thumb_step.h"

#include <array>
#include <cassert>
#include <cstdint>

using namespace cyber3ds;

int main() {
    std::array<std::uint8_t, 8U> bytes{};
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
    result = executeArmThumbFetchedStep(8U, state, memory);
    assert(result.fetchStatus == ArmThumbFetchStatus::kMemoryOutOfRange);
    assert(state.registers[0] == before);
    assert(state.registers[kArmProgramCounter] == 2U);

    // Wrong instruction-set state is rejected without mutation.
    writeArmInstructionSetState(state, ArmInstructionSetState::kA32);
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.fetchStatus == ArmThumbFetchStatus::kWrongInstructionSetState);
    assert(state.registers[kArmProgramCounter] == 2U);
    return 0;
}
