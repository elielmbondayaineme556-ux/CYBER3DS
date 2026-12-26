#pragma once
#include "arm_program_step.h"
#include "arm_program_exception_step.h"

namespace cyber3ds {
struct ArmThumbExceptionStepResult {
    ArmExceptionStepStatus status;
    ArmProgramStepStatus step;
};
// Preflight the fetch because the bounded Thumb program step does not
// itself enforce execute permissions. The caller supplies the exception LR.
inline ArmThumbExceptionStepResult executeArmThumbProgramStepWithAbort(
        CpuTarget target, ArmCpuState& cpu, ArmMemoryBus& memory,
        ArmExceptionContext& context, std::uint32_t vectorBase,
        std::uint32_t abortReturnAddress) noexcept {
    if ((target != CpuTarget::kArm9 && target != CpuTarget::kArm11) ||
        readArmInstructionSetState(cpu) != ArmInstructionSetState::kThumb)
        return {ArmExceptionStepStatus::kNormal, ArmProgramStepStatus::kUnsupportedInstruction};
    const auto fetched = fetchArmThumbInstruction(cpu.registers[15], cpu, memory);
    if (fetched.status == ArmThumbFetchStatus::kMemoryOutOfRange ||
        fetched.status == ArmThumbFetchStatus::kExecuteDenied) {
        const bool entered = enterArmFetchAbort(fetched.status, vectorBase,
                                                abortReturnAddress, cpu, context);
        return {entered ? ArmExceptionStepStatus::kExceptionEntered :
                          ArmExceptionStepStatus::kExceptionRejected,
                ArmProgramStepStatus::kFetchOutOfRange};
    }
    if (fetched.status == ArmThumbFetchStatus::kUnalignedAddress)
        return {ArmExceptionStepStatus::kNormal, ArmProgramStepStatus::kFetchUnaligned};
    if (fetched.status != ArmThumbFetchStatus::kReady)
        return {ArmExceptionStepStatus::kNormal, ArmProgramStepStatus::kUnsupportedInstruction};
    return {ArmExceptionStepStatus::kNormal, executeArmThumbProgramStep(target, cpu, memory)};
}
} // namespace cyber3ds
