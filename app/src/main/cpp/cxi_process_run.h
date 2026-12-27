#pragma once

#include "cxi_svc_resume.h"

namespace cyber3ds {

enum class CxiProcessRunStatus : std::uint8_t {
    kYieldedForSvc, kBudgetReached, kInvalidState, kInvalidArguments,
    kExecutionFault
};

struct CxiProcessRunResult {
    CxiProcessRunStatus status{CxiProcessRunStatus::kInvalidState};
    ArmInterruptRunResult execution{};
};

// Runs an already initialized process. The caller owns memory and exception
// banks across calls. No kernel service is implemented by this prototype.
inline CxiProcessRunResult runCxiProcessSlice(
        CxiProcessControlBlock& process, CxiArmMemoryView& memory,
        ArmExceptionContext& exceptions, const ArmInterruptLines* lines,
        std::size_t lineCount, std::uint32_t maxCycles,
        std::uint32_t vectorBase) noexcept {
    CxiProcessRunResult result{};
    if (!process.context.ready ||
        process.lifecycle.state != CxiProcessLifecycleState::kRunning)
        return result;
    if (!memory.accessPolicy().valid() || !lines || maxCycles == 0U ||
        maxCycles > kArmMaximumInterruptRunCycles || lineCount < maxCycles ||
        maxCycles > UINT32_MAX - process.lifecycle.completedCycles) {
        result.status = CxiProcessRunStatus::kInvalidArguments;
        return result;
    }
    result.execution = runArmWithInterrupts(CpuTarget::kArm11,
        process.context.cpu, memory.bus(), exceptions, lines, lineCount,
        maxCycles, vectorBase, true, &memory.accessPolicy());
    const auto& run = result.execution;
    if (run.status == ArmInterruptRunStatus::kSoftwareInterrupt) {
        if (yieldCxiProcessForSvc(process, run.completedCycles) ==
            CxiProcessLifecycleResult::kOk) {
            result.status = CxiProcessRunStatus::kYieldedForSvc;
            return result;
        }
    } else if (run.status == ArmInterruptRunStatus::kCycleLimitReached) {
        process.lifecycle.completedCycles += run.completedCycles;
        result.status = CxiProcessRunStatus::kBudgetReached;
        return result;
    }
    faultCxiProcess(process);
    result.status = CxiProcessRunStatus::kExecutionFault;
    return result;
}

} // namespace cyber3ds
