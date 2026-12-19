#include "arm_thumb_step.h"
#include "arm_thumb_memory.h"

namespace cyber3ds {

ArmThumbStepResult executeArmThumbFetchedStep(
        std::uint32_t instructionAddress, ArmCpuState& state,
        ArmMemoryBus& memory) noexcept {
    const ArmThumbFetchedInstruction fetched =
            fetchArmThumbInstruction(instructionAddress, state, memory);
    if (fetched.status != ArmThumbFetchStatus::kReady) {
        return {fetched.status, ArmThumbExecuteStatus::kInvalidState,
                instructionAddress, 0U};
    }

    ArmThumbExecuteStatus execution =
            executeArmThumbInstruction(state, fetched.instructionHalfword);
    if (execution == ArmThumbExecuteStatus::kUnsupported) {
        execution = executeArmThumbMemory(state, fetched.instructionHalfword, memory);
    }
    if (execution == ArmThumbExecuteStatus::kExecuted) {
        state.registers[kArmProgramCounter] = instructionAddress + 2U;
    }

    return {ArmThumbFetchStatus::kReady, execution,
            instructionAddress, fetched.instructionHalfword};
}

}  // namespace cyber3ds
