#pragma once

#include "cxi_svc_dispatch.h"

namespace cyber3ds {

// Host-side integration prototype. One bounded execution slice and at most
// one service dispatch; never spins or silently retries an unhandled service.
struct CxiProcessStepResult {
    CxiProcessRunResult run{};
    bool dispatchAttempted{false};
    CxiSvcDispatchStatus dispatch{CxiSvcDispatchStatus::kInvalidRun};
};

inline CxiProcessStepResult stepCxiProcess(
        CxiProcessControlBlock& process, CxiArmMemoryView& memory,
        ArmExceptionContext& exceptions, const ArmInterruptLines* lines,
        std::size_t lineCount, std::uint32_t maxCycles,
        std::uint32_t vectorBase, CxiSvcHandler handler,
        void* userData) noexcept {
    CxiProcessStepResult result{};
    result.run = runCxiProcessSlice(process, memory, exceptions, lines,
                                    lineCount, maxCycles, vectorBase);
    if (result.run.status != CxiProcessRunStatus::kYieldedForSvc)
        return result;
    result.dispatchAttempted = true;
    result.dispatch = dispatchCxiSvc(process, exceptions, result.run,
                                     handler, userData);
    return result;
}

} // namespace cyber3ds
