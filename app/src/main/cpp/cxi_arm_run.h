#pragma once
#include "cxi_arm_entry.h"
#include "arm_mixed_program_run.h"
#include "arm_stack_init.h"
#include "arm_interrupt_program_run.h"

namespace cyber3ds {
// Bounded prototype only: no kernel or full game launch.
enum class CxiArmProcessContextStatus : std::uint8_t {
    kReady = 0,
    kEntryRejected = 1,
    kStackNotProvided = 2,
    kStackRejected = 3
};

// Groups the validated CPU entry state and stack state. It is not an OS
// process object: no handles, address space, scheduler state or kernel exist.
struct CxiArmProcessContext {
    ArmCpuState cpu{};
    CxiArmEntryStatus entryStatus{CxiArmEntryStatus::kInvalidImage};
    ArmStackInitStatus stackStatus{ArmStackInitStatus::kNotProvided};
    bool ready{false};
};

inline CxiArmProcessContextStatus initializeCxiArmProcessContext(
        const CxiLoadedProcessImage& image, CxiArmMemoryView& memory,
        std::uint32_t entry, ArmInstructionSetState set,
        CxiArmProcessContext& out) noexcept {
    CxiArmProcessContext candidate{};
    candidate.entryStatus =
        initializeCxiArmEntry(image, memory, entry, set, candidate.cpu);
    if (candidate.entryStatus != CxiArmEntryStatus::kReady) {
        out = candidate;
        return CxiArmProcessContextStatus::kEntryRejected;
    }
    if (!memory.hasStack()) {
        out = candidate;
        return CxiArmProcessContextStatus::kStackNotProvided;
    }
    candidate.stackStatus =
        initializeArmStack(candidate.cpu, memory.bus(), memory.stackTop());
    if (candidate.stackStatus != ArmStackInitStatus::kReady) {
        out = candidate;
        return CxiArmProcessContextStatus::kStackRejected;
    }
    candidate.ready = true;
    out = candidate;
    return CxiArmProcessContextStatus::kReady;
}

struct CxiArmRunResult {
    CxiArmEntryStatus entryStatus;
    CxiArmProcessContextStatus contextStatus;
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
    CxiArmProcessContext context{};
    result.contextStatus = initializeCxiArmProcessContext(
        image, memory, entry, set, context);
    result.entryStatus = context.entryStatus;
    result.stackStatus = context.stackStatus;
    if (result.contextStatus != CxiArmProcessContextStatus::kReady)
        return result;

    state = context.cpu;
    result.stackInitialized = true;
    result.execution = runArmMixedProgram(
        CpuTarget::kArm11, state, memory.bus(), maxSteps);
    result.ran = true;
    return result;
}
} // namespace cyber3ds
