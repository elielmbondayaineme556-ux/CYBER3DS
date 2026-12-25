#include "arm_thumb_step.h"
#include "arm_program_run.h"
#include "arm_unified_step.h"

#include <array>
#include <cassert>
#include <cstdint>

using namespace cyber3ds;

int main() {
    std::array<std::uint8_t, 64U> bytes{};
    ArmMemoryBus memory(bytes.data(), bytes.size());
    ArmCpuState state{};
    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);

    // Thumb BX r3 targets an aligned A32 instruction at address 28.
    state.registers[3] = 0x0000001EU;
    assert(memory.write16(0U, 0x4718U));
    auto thumb = executeArmThumbFetchedStep(0U, state, memory);
    assert(thumb.fetchStatus == ArmThumbFetchStatus::kReady);
    assert(thumb.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[kArmProgramCounter] == 28U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kA32);

    // The next instruction is accepted by the A32 dispatcher in the new state.
    assert(memory.write32(28U, 0xE3A00007U)); // MOV r0, #7
    const auto arm = executeArmA32UnifiedStep(
            0xE3A00007U, CpuTarget::kArm11, state, memory);
    assert(arm.kind == ArmUnifiedStepKind::kDataProcessing);
    assert(arm.executionStatus == ArmExecutionStatus::kExecuted);
    assert(state.registers[0] == 7U);

    // A32 dispatch must not silently switch the processor back to Thumb.
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kA32);
    // Exercise the public interworking runner across Thumb -> A32 in one run.
    std::array<std::uint8_t, 64U> runBytes{};
    ArmMemoryBus runMemory(runBytes.data(), runBytes.size());
    ArmCpuState runState{};
    writeArmInstructionSetState(runState, ArmInstructionSetState::kThumb);
    runState.registers[3] = 28U; // Even target selects A32.
    assert(runMemory.write16(0U, 0x2007U)); // MOVS r0, #7
    assert(runMemory.write16(2U, 0x4718U)); // BX r3
    assert(runMemory.write32(28U, 0xE3A01009U)); // MOV r1, #9

    const auto run = runArmInterworkingProgram(
            CpuTarget::kArm11, runState, runMemory, 3U);
    assert(run.status == ArmProgramRunStatus::kStepLimitReached);
    assert(run.completedSteps == 3U);
    assert(run.hasLastStep);
    assert(run.lastStep.status == ArmProgramStepStatus::kExecuted);
    assert(runState.registers[0] == 7U);
    assert(runState.registers[1] == 9U);
    assert(runState.registers[kArmProgramCounter] == 32U);
    assert(readArmInstructionSetState(runState) == ArmInstructionSetState::kA32);
    return 0;
}
