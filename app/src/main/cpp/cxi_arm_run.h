#pragma once
#include "cxi_arm_entry.h"
#include "arm_mixed_program_run.h"
#include "arm_stack_init.h"

namespace cyber3ds {
// Bounded prototype only: no kernel or full game launch.
struct CxiArmRunResult {
    CxiArmEntryStatus entryStatus;
    bool ran;
    bool stackInitialized;
    ArmStackInitStatus stackStatus;
    ArmMixedProgramRunResult execution;
};
inline CxiArmRunResult runCxiArmEntry(
        const CxiLoadedProcessImage& image, CxiArmMemoryView& memory,
        std::uint32_t entry, ArmInstructionSetState set, ArmCpuState& state,
        std::uint32_t maxSteps) noexcept {
    CxiArmRunResult result{};
    result.stackStatus = ArmStackInitStatus::kNotProvided;
    result.entryStatus = initializeCxiArmEntry(image, memory, entry, set, state);
    if (result.entryStatus != CxiArmEntryStatus::kReady) return result;
    if (!memory.hasStack()) return result;
    result.stackStatus = initializeArmStack(state, memory.bus(), memory.stackTop());
    if (result.stackStatus != ArmStackInitStatus::kReady) return result;
    result.stackInitialized = true;
    result.execution = runArmMixedProgram(CpuTarget::kArm11, state, memory.bus(), maxSteps);
    result.ran = true;
    return result;
}
} // namespace cyber3ds
