#pragma once

#include "arm_program_step.h"
#include "arm_thumb_step.h"

#include <cstdint>

namespace cyber3ds {

enum class ArmMixedProgramRunStatus : std::uint8_t {
    kStepLimitReached = 0,
    kStoppedOnError = 1,
    kInvalidStepLimit = 2,
    kInvalidTarget = 3
};

constexpr std::uint32_t kArmMaximumMixedProgramSteps = 4096U;

struct ArmMixedProgramRunResult {
    ArmMixedProgramRunStatus status;
    std::uint32_t requestedSteps;
    std::uint32_t completedSteps;
    bool hasLastStep;
    ArmInstructionSetState lastInstructionSet;
    std::uint32_t pcBefore;
    std::uint32_t pcAfter;
    ArmProgramStepStatus a32Status;
    ArmThumbFetchStatus thumbFetchStatus;
    ArmThumbExecuteStatus thumbExecuteStatus;
};

// Runs a finite sequence of supported A32 and Thumb instructions, switching
// execution path when BX changes CPSR.T. This is a bounded CPU prototype,
// not a complete ARM core, MMU, or Nintendo 3DS emulator.
ArmMixedProgramRunResult runArmMixedProgram(
        CpuTarget target, ArmCpuState& state, ArmMemoryBus& memory,
        std::uint32_t maxSteps) noexcept;

// CXI process runner: enforces A32 fetch/data permissions. Thumb execution
// is rejected until its data-transfer path also accepts the process policy.
ArmMixedProgramRunResult runArmMixedProgram(
        CpuTarget target, ArmCpuState& state, ArmMemoryBus& memory,
        std::uint32_t maxSteps,
        const CxiProcessAccessPolicy& policy) noexcept;

}  // namespace cyber3ds
