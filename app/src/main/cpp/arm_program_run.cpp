#include "arm_program_run.h"

namespace cyber3ds {

ArmProgramRunResult runArmA32Program(
        CpuTarget target, ArmCpuState& state, ArmMemoryBus& memory,
        std::uint32_t maxSteps) noexcept {
    ArmProgramRunResult result{
        ArmProgramRunStatus::kInvalidStepLimit,
        maxSteps,
        0U,
        false,
        {}
    };

    if (maxSteps == 0U || maxSteps > kArmMaximumProgramSteps)
        return result;

    result.status = ArmProgramRunStatus::kStepLimitReached;
    for (std::uint32_t index = 0U; index < maxSteps; ++index) {
        result.lastStep = executeArmA32ProgramStep(target, state, memory);
        result.hasLastStep = true;

        if (result.lastStep.status != ArmProgramStepStatus::kExecuted &&
            result.lastStep.status != ArmProgramStepStatus::kConditionFailed) {
            result.status = ArmProgramRunStatus::kStoppedOnError;
            return result;
        }

        ++result.completedSteps;
    }

    return result;
}

ThumbProgramRunResult runArmThumbProgram(
        CpuTarget target, ArmCpuState& state, ArmMemoryBus& memory,
        std::uint32_t maxSteps) noexcept {
    ThumbProgramRunResult result{
        ArmProgramRunStatus::kInvalidStepLimit, maxSteps, 0U, false, {}
    };
    if (maxSteps == 0U || maxSteps > kArmMaximumProgramSteps)
        return result;
    result.status = ArmProgramRunStatus::kStepLimitReached;
    for (std::uint32_t i = 0U; i < maxSteps; ++i) {
        result.lastStep = executeArmThumbProgramStep(target, state, memory);
        result.hasLastStep = true;
        if (result.lastStep != ArmProgramStepStatus::kExecuted &&
            result.lastStep != ArmProgramStepStatus::kConditionFailed) {
            result.status = ArmProgramRunStatus::kStoppedOnError;
            return result;
        }
        ++result.completedSteps;
    }
    return result;
}

InterworkingRunResult runArmInterworkingProgram(
        CpuTarget target, ArmCpuState& state, ArmMemoryBus& memory,
        std::uint32_t maxSteps) noexcept {
    InterworkingRunResult result{
        ArmProgramRunStatus::kInvalidStepLimit, maxSteps, 0U, false, {}
    };
    if (maxSteps == 0U || maxSteps > kArmMaximumProgramSteps)
        return result;
    result.status = ArmProgramRunStatus::kStepLimitReached;
    for (std::uint32_t i = 0U; i < maxSteps; ++i) {
        result.lastStep = (state.cpsr & 0x20U)
            ? executeArmThumbProgramStep(target, state, memory)
            : executeArmA32ProgramStep(target, state, memory).status;
        result.hasLastStep = true;
        if (result.lastStep != ArmProgramStepStatus::kExecuted &&
            result.lastStep != ArmProgramStepStatus::kConditionFailed) {
            result.status = ArmProgramRunStatus::kStoppedOnError;
            return result;
        }
        ++result.completedSteps;
    }
    return result;
}

}  // namespace cyber3ds
