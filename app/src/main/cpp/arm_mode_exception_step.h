#pragma once
#include "arm_thumb_exception_step.h"

namespace cyber3ds {
struct ArmModeExceptionStepResult {
    ArmExceptionStepStatus status;
    ArmProgramStepStatus step;
};
// One bounded instruction, not a continuous CPU loop. The caller supplies
// the correct abort return address for the current instruction and fault.
inline ArmModeExceptionStepResult executeArmModeStepWithAbort(
        CpuTarget target, ArmCpuState& cpu, ArmMemoryBus& memory,
        ArmExceptionContext& context, std::uint32_t vectorBase,
        std::uint32_t abortReturnAddress) noexcept {
    if (readArmInstructionSetState(cpu) == ArmInstructionSetState::kThumb) {
        const auto result = executeArmThumbProgramStepWithAbort(
                target, cpu, memory, context, vectorBase, abortReturnAddress);
        return {result.status, result.step};
    }
    const auto result = executeArmA32ProgramStepWithAbort(
            target, cpu, memory, context, vectorBase, abortReturnAddress);
    return {result.status, result.step.status};
}
} // namespace cyber3ds
