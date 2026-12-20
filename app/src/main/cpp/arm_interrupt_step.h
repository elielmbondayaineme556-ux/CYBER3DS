#pragma once
#include "arm_interrupt_dispatch.h"
#include "arm_mixed_program_run.h"

namespace cyber3ds {
enum class ArmInterruptStepStatus { kInterruptTaken, kInstructionExecuted, kStopped };
struct ArmInterruptStepResult {
    ArmInterruptStepStatus status;
    ArmMixedProgramRunResult instruction;
};
// Caller supplies the return address appropriate to the interrupt boundary.
// An accepted interrupt consumes a boundary, not an instruction.
inline ArmInterruptStepResult stepArmWithInterrupts(CpuTarget target,
        ArmCpuState& cpu, ArmMemoryBus& memory, ArmExceptionContext& context,
        const ArmInterruptLines& lines, std::uint32_t vectorBase,
        std::uint32_t returnAddress) noexcept {
    if (dispatchArmInterrupt(cpu, context, lines, vectorBase, returnAddress))
        return {ArmInterruptStepStatus::kInterruptTaken, {}};
    auto result = runArmMixedProgram(target, cpu, memory, 1U);
    return {result.status == ArmMixedProgramRunStatus::kStepLimitReached
            ? ArmInterruptStepStatus::kInstructionExecuted
            : ArmInterruptStepStatus::kStopped, result};
}
} // namespace cyber3ds
