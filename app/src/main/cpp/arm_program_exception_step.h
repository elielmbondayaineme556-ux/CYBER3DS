#pragma once
#include "arm_program_step.h"
#include "arm_fetch_abort_entry.h"

namespace cyber3ds {
enum class ArmExceptionStepStatus { kNormal, kExceptionEntered, kExceptionRejected };
struct ArmExceptionStepResult {
    ArmExceptionStepStatus status;
    ArmProgramStepResult step;
};

// Opt-in adapter for the bounded A32 step. The caller supplies the vector
// base and architecture-specific LR; this is not a full MMU or CPU loop.
inline ArmExceptionStepResult executeArmA32ProgramStepWithAbort(
        CpuTarget target, ArmCpuState& cpu, ArmMemoryBus& memory,
        ArmExceptionContext& context, std::uint32_t vectorBase,
        std::uint32_t abortReturnAddress) noexcept {
    const auto step = executeArmA32ProgramStep(target, cpu, memory);
    const auto fetch = step.fetched.fetchStatus;
    const bool fetchFault = step.status == ArmProgramStepStatus::kFetchOutOfRange ||
        (step.status == ArmProgramStepStatus::kUnsupportedInstruction &&
         fetch == ArmInstructionFetchStatus::kExecuteDenied);
    const bool dataFault = step.status == ArmProgramStepStatus::kDataAbort;
    if (!fetchFault && !dataFault) return {ArmExceptionStepStatus::kNormal, step};
    bool entered = false;
    if (fetchFault) {
        entered = enterArmFetchAbort(fetch, vectorBase, abortReturnAddress, cpu, context);
    } else {
        const auto plan = planArmException(ArmExceptionKind::kDataAbort,
                vectorBase, cpu.cpsr, abortReturnAddress);
        entered = enterArmException(cpu, context, plan);
    }
    return {entered ? ArmExceptionStepStatus::kExceptionEntered :
                      ArmExceptionStepStatus::kExceptionRejected, step};
}
} // namespace cyber3ds
