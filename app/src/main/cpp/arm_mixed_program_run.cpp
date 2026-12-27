#include "arm_mixed_program_run.h"

namespace cyber3ds {

static ArmMixedProgramRunResult runArmMixedProgramImpl(
        CpuTarget target, ArmCpuState& state, ArmMemoryBus& memory,
        std::uint32_t maxSteps, const CxiProcessAccessPolicy* policy) noexcept {
    ArmMixedProgramRunResult result{
        ArmMixedProgramRunStatus::kInvalidStepLimit,
        maxSteps,
        0U,
        false,
        readArmInstructionSetState(state),
        0U,
        0U,
        ArmProgramStepStatus::kUnsupportedInstruction,
        ArmThumbFetchStatus::kWrongInstructionSetState,
        ArmThumbExecuteStatus::kInvalidState
    };

    if (maxSteps == 0U || maxSteps > kArmMaximumMixedProgramSteps)
        return result;

    if (target != CpuTarget::kArm9 && target != CpuTarget::kArm11) {
        result.status = ArmMixedProgramRunStatus::kInvalidTarget;
        return result;
    }

    result.status = ArmMixedProgramRunStatus::kStepLimitReached;
    for (std::uint32_t index = 0U; index < maxSteps; ++index) {
        std::uint32_t pc = 0U;
        if (!readArmRegister(state, kArmProgramCounter, pc)) {
            result.status = ArmMixedProgramRunStatus::kStoppedOnError;
            return result;
        }

        result.hasLastStep = true;
        result.lastInstructionSet = readArmInstructionSetState(state);
        result.pcBefore = pc;
        // A failed fetch must not report the previous step's PC.
        result.pcAfter = pc;

        if (result.lastInstructionSet == ArmInstructionSetState::kA32) {
            const ArmProgramStepResult step = policy
                    ? executeArmA32ProgramStep(target, state, memory, *policy)
                    : executeArmA32ProgramStep(target, state, memory);
            result.a32Status = step.status;
            result.pcAfter = step.pcAfter;
            if (step.status != ArmProgramStepStatus::kExecuted &&
                step.status != ArmProgramStepStatus::kConditionFailed) {
                result.status = ArmMixedProgramRunStatus::kStoppedOnError;
                return result;
            }
        } else {
            // Fail closed: Thumb's instruction fetch can be policy-checked,
            // but its current load/store and PUSH/POP execution path cannot.
            if (policy != nullptr) {
                result.status = ArmMixedProgramRunStatus::kStoppedOnError;
                return result;
            }
            const ArmThumbStepResult step =
                    executeArmThumbFetchedStep(pc, state, memory);
            result.thumbFetchStatus = step.fetchStatus;
            result.thumbExecuteStatus = step.executeStatus;
            if (step.fetchStatus != ArmThumbFetchStatus::kReady ||
                step.executeStatus != ArmThumbExecuteStatus::kExecuted) {
                result.status = ArmMixedProgramRunStatus::kStoppedOnError;
                return result;
            }
            if (!readArmRegister(state, kArmProgramCounter, result.pcAfter)) {
                result.status = ArmMixedProgramRunStatus::kStoppedOnError;
                return result;
            }
        }

        ++result.completedSteps;
    }

    return result;
}

ArmMixedProgramRunResult runArmMixedProgram(
        CpuTarget target, ArmCpuState& state, ArmMemoryBus& memory,
        std::uint32_t maxSteps) noexcept {
    return runArmMixedProgramImpl(target, state, memory, maxSteps, nullptr);
}

ArmMixedProgramRunResult runArmMixedProgram(
        CpuTarget target, ArmCpuState& state, ArmMemoryBus& memory,
        std::uint32_t maxSteps, const CxiProcessAccessPolicy& policy) noexcept {
    return runArmMixedProgramImpl(target, state, memory, maxSteps, &policy);
}

}  // namespace cyber3ds
