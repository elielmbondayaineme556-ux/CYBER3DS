#include "cpu_module.h"

#include "arm_interrupt_program_run.h"

namespace cyber3ds {

ArmInterruptRunResult CpuModule::runInterruptAware(
        ArmCpuState& cpu, ArmMemoryBus& memory, ArmExceptionContext& context,
        const ArmInterruptLines* lineSamples, std::uint32_t lineSampleCount,
        std::uint32_t maxCycles, std::uint32_t vectorBase) const noexcept {
    if (state_ != CpuModuleState::kReadyForBoundedExecution) {
        return {ArmInterruptRunStatus::kInvalidArguments, maxCycles, 0U,
                0U, 0U, ArmInterruptStepStatus::kStopped};
    }
    return runArmWithInterrupts(target_, cpu, memory, context, lineSamples,
            lineSampleCount, maxCycles, vectorBase);
}

}  // namespace cyber3ds
