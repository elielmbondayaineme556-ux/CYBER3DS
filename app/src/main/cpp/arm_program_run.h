#pragma once

#include "arm_program_step.h"

#include <cstdint>

namespace cyber3ds {

constexpr std::uint32_t kArmMaximumProgramSteps = 4096U;

enum class ArmProgramRunStatus : std::uint8_t {
    kStepLimitReached = 0,
    kStoppedOnError = 1,
    kInvalidStepLimit = 2
};

struct ArmProgramRunResult {
    ArmProgramRunStatus status;
    std::uint32_t requestedSteps;
    std::uint32_t completedSteps;
    bool hasLastStep;
    ArmProgramStepResult lastStep;
};

// Runs a finite number of sequential A32 steps. The limit must be in
// [1, kArmMaximumProgramSteps]. Unsupported instructions and memory errors
// stop the run immediately. This is not a full CPU or game emulator.
ArmProgramRunResult runArmA32Program(
        CpuTarget target, ArmCpuState& state, ArmMemoryBus& memory,
        std::uint32_t maxSteps) noexcept;

// Bounded Thumb execution uses the same step budget as A32.
struct ThumbProgramRunResult {
    ArmProgramRunStatus status;
    std::uint32_t requestedSteps;
    std::uint32_t completedSteps;
    bool hasLastStep;
    ArmProgramStepStatus lastStep;
};

ThumbProgramRunResult runArmThumbProgram(
        CpuTarget target, ArmCpuState& state, ArmMemoryBus& memory,
        std::uint32_t maxSteps) noexcept;

// Dispatch each step using CPSR.T, including interworking transitions.
struct InterworkingRunResult {
    ArmProgramRunStatus status;
    std::uint32_t requestedSteps;
    std::uint32_t completedSteps;
    bool hasLastStep;
    ArmProgramStepStatus lastStep;
};

InterworkingRunResult runArmInterworkingProgram(
        CpuTarget target, ArmCpuState& state, ArmMemoryBus& memory,
        std::uint32_t maxSteps) noexcept;

}  // namespace cyber3ds
