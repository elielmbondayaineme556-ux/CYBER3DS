#include "cpu_module.h"
#include "arm_mixed_program_run.h"

namespace cyber3ds {

ArmMixedProgramRunResult CpuModule::runMixed(
        ArmCpuState& cpu, ArmMemoryBus& memory,
        std::uint32_t maxSteps) const noexcept {
    if (state_ != CpuModuleState::kReadyForBoundedExecution) {
        ArmMixedProgramRunResult result{};
        result.status = ArmMixedProgramRunStatus::kInvalidTarget;
        result.requestedSteps = maxSteps;
        return result;
    }
    return runArmMixedProgram(target_, cpu, memory, maxSteps);
}

}  // namespace cyber3ds
