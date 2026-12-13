#include "arm_thumb_step.h"

namespace cyber3ds {

ArmThumbStepResult executeArmThumbFetchedStep(
        std::uint32_t instructionAddress, ArmCpuState& state,
        const ArmMemoryBus& memory) noexcept {
    const ArmThumbFetchedInstruction fetched =
            fetchArmThumbInstruction(instructionAddress, state, memory);
    if (fetched.status != ArmThumbFetchStatus::kReady) {
        return {fetched.status, ArmThumbExecuteStatus::kInvalidState,
                instructionAddress, 0U};
    }

    const ArmThumbExecuteStatus execution =
            executeArmThumbInstruction(state, fetched.instructionHalfword);
    if (execution == ArmThumbExecuteStatus::kExecuted) {
        state.registers[kArmProgramCounter] = instructionAddress + 2U;
    }

    return {ArmThumbFetchStatus::kReady, execution,
            instructionAddress, fetched.instructionHalfword};
}

}  // namespace cyber3ds
