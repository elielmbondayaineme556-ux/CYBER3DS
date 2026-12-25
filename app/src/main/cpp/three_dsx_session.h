#pragma once
#include "three_dsx_arm_memory.h"
#include "three_dsx_arm_entry.h"
#include "arm_interrupt_program_run.h"

namespace cyber3ds {

// Bounded ARM11 execution of an already loaded and relocated 3DSX image.
// Buffers must remain alive and unchanged by other threads during execution.
// This is a prototype, not a 3DS operating system or commercial game loader.
enum class ThreeDsxSessionStatus {
    kInvalidMemory, kInvalidEntry, kExecutionStopped, kBudgetReached, kSoftwareInterrupt
};
struct ThreeDsxSessionResult {
    ThreeDsxSessionStatus status;
    ArmInterruptRunResult execution;
};

// A fresh session. On invalid memory or entry, CPU and exception state are
// unchanged. Execution may modify writable guest data and the CPU state.
inline ThreeDsxSessionResult runThreeDsxSession(
        const ThreeDsxInfo& info, const ThreeDsxSegmentBuffers& buffers,
        const ThreeDsxSegmentBases& bases, std::uint32_t entryOffset,
        ArmInstructionSetState instructionSet, ArmCpuState& cpu,
        ArmExceptionContext& exceptions, const ArmInterruptLines* samples,
        std::size_t sampleCount, std::uint32_t cycles,
        std::uint32_t vectorBase, const ThreeDsxStack* stack = nullptr, bool stopOnSoftwareInterrupt = false) noexcept {
    ThreeDsxSessionResult result{ThreeDsxSessionStatus::kInvalidMemory, {}};
    ThreeDsxArmMemoryView memory(info, buffers, bases, stack);
    if (!memory.valid()) return result;
    ArmCpuState initial{};
    if (initializeThreeDsxArmEntry(info, bases.code, entryOffset,
            instructionSet, initial) != ThreeDsxArmEntryStatus::kReady) {
        result.status = ThreeDsxSessionStatus::kInvalidEntry;
        return result;
    }
    // Validate the run request before committing the fresh CPU state.
    if (!samples || cycles == 0U || cycles > kArmMaximumInterruptRunCycles ||
        sampleCount < cycles) {
        result.status = ThreeDsxSessionStatus::kExecutionStopped;
        result.execution.status = ArmInterruptRunStatus::kInvalidArguments;
        result.execution.requestedCycles = cycles;
        return result;
    }
    initial.cpsr = (initial.cpsr & ~0x1FU) | 0x1FU;
    if (stack != nullptr)
        initial.registers[kArmStackPointer] = stack->base + static_cast<std::uint32_t>(stack->size);
    cpu = initial;
    exceptions = ArmExceptionContext{};
    result.execution = runArmWithInterrupts(CpuTarget::kArm11, cpu,
            memory.bus(), exceptions, samples, sampleCount, cycles, vectorBase, stopOnSoftwareInterrupt);
    result.status = result.execution.status == ArmInterruptRunStatus::kSoftwareInterrupt
            ? ThreeDsxSessionStatus::kSoftwareInterrupt
            : result.execution.status == ArmInterruptRunStatus::kCycleLimitReached
            ? ThreeDsxSessionStatus::kBudgetReached
            : ThreeDsxSessionStatus::kExecutionStopped;
    return result;
}
// Resume a previously initialized CPU against the same loaded image.
// Unlike a fresh session, this preserves CPU registers and exception banks.
inline ThreeDsxSessionResult resumeThreeDsxSession(
        const ThreeDsxInfo& info, const ThreeDsxSegmentBuffers& buffers,
        const ThreeDsxSegmentBases& bases, ArmCpuState& cpu,
        ArmExceptionContext& exceptions, const ArmInterruptLines* samples,
        std::size_t sampleCount, std::uint32_t cycles,
        std::uint32_t vectorBase, const ThreeDsxStack* stack = nullptr, bool stopOnSoftwareInterrupt = false) noexcept {
    ThreeDsxSessionResult result{ThreeDsxSessionStatus::kInvalidMemory, {}};
    ThreeDsxArmMemoryView memory(info, buffers, bases, stack);
    if (!memory.valid()) return result;
    result.execution = runArmWithInterrupts(CpuTarget::kArm11, cpu,
            memory.bus(), exceptions, samples, sampleCount, cycles, vectorBase, stopOnSoftwareInterrupt);
    result.status = result.execution.status == ArmInterruptRunStatus::kSoftwareInterrupt
            ? ThreeDsxSessionStatus::kSoftwareInterrupt
            : result.execution.status == ArmInterruptRunStatus::kCycleLimitReached
            ? ThreeDsxSessionStatus::kBudgetReached
            : ThreeDsxSessionStatus::kExecutionStopped;
    return result;
}
} // namespace cyber3ds
