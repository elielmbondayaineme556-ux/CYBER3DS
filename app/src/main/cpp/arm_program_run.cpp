#include "arm_program_run.h"
#include "arm_thumb_step.h"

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
    if (target != CpuTarget::kArm9 && target != CpuTarget::kArm11) {
        result.status = ArmProgramRunStatus::kStoppedOnError;
        return result;
    }

    result.status = ArmProgramRunStatus::kStepLimitReached;
    for (std::uint32_t i = 0U; i < maxSteps; ++i) {
        if (readArmInstructionSetState(state) == ArmInstructionSetState::kThumb) {
            const std::uint32_t pc = state.registers[kArmProgramCounter];
            const ArmThumbStepResult step = executeArmThumbFetchedStep(pc, state, memory);
            if (step.fetchStatus != ArmThumbFetchStatus::kReady) {
                result.lastStep = step.fetchStatus == ArmThumbFetchStatus::kUnalignedAddress
                        ? ArmProgramStepStatus::kFetchUnaligned
                        : step.fetchStatus == ArmThumbFetchStatus::kMemoryOutOfRange
                        ? ArmProgramStepStatus::kFetchOutOfRange
                        : ArmProgramStepStatus::kUnsupportedInstruction;
            } else if (step.executeStatus == ArmThumbExecuteStatus::kExecuted) {
                result.lastStep = ArmProgramStepStatus::kExecuted;
            } else if (step.executeStatus == ArmThumbExecuteStatus::kDataAbort) {
                result.lastStep = ArmProgramStepStatus::kDataAbort;
            } else {
                result.lastStep = ArmProgramStepStatus::kUnsupportedInstruction;
            }
        } else {
            result.lastStep = executeArmA32ProgramStep(target, state, memory).status;
        }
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
