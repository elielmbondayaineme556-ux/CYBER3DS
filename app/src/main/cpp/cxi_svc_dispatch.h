#pragma once

#include "cxi_process_run.h"

namespace cyber3ds {

// Host callback returns true only for a service it actually handled.
// No kernel services are implemented by this adapter.
using CxiSvcHandler = bool (*)(const ArmSvcRequest&, std::uint32_t&, void*);

enum class CxiSvcDispatchStatus : std::uint8_t {
    kOk, kInvalidRun, kInvalidState, kInvalidRequest,
    kNoHandler, kUnhandled, kResumeFailed
};

inline CxiSvcDispatchStatus dispatchCxiExitProcess(
        CxiProcessControlBlock& process, ArmExceptionContext& exceptions,
        const CxiProcessRunResult& run) noexcept;

// Validate the yielded boundary before invoking a host service. The callback
// must not mutate the process or exception context through its user data.
inline CxiSvcDispatchStatus dispatchCxiSvc(
        CxiProcessControlBlock& process, ArmExceptionContext& exceptions,
        const CxiProcessRunResult& run, CxiSvcHandler handler,
        void* userData) noexcept {
    if (run.status != CxiProcessRunStatus::kYieldedForSvc ||
        run.execution.status != ArmInterruptRunStatus::kSoftwareInterrupt ||
        run.execution.svcCaptureStatus != ArmSvcCaptureStatus::kOk)
        return CxiSvcDispatchStatus::kInvalidRun;
    if (!process.context.ready ||
        process.lifecycle.state != CxiProcessLifecycleState::kYieldedForSvc ||
        process.lifecycle.dispatchedServices == UINT32_MAX)
        return CxiSvcDispatchStatus::kInvalidState;
    const auto& request = run.execution.lastSvcRequest;
    if (request.immediate == 0x03U)
        return dispatchCxiExitProcess(process, exceptions, run);
    ArmSvcRequest current{};
    if (captureArmSvcRequest(process.context.cpu, request.immediate, current) !=
            ArmSvcCaptureStatus::kOk ||
        current.returnAddress != request.returnAddress ||
        current.arguments != request.arguments)
        return CxiSvcDispatchStatus::kInvalidRequest;
    // Check exception return on copies before calling a potentially
    // side-effecting handler.
    auto candidateProcess = process;
    auto candidateExceptions = exceptions;
    if (completeCxiSvc(candidateProcess, candidateExceptions, request, 0U) !=
            CxiSvcResumeStatus::kOk)
        return CxiSvcDispatchStatus::kInvalidRequest;
    if (!handler) return CxiSvcDispatchStatus::kNoHandler;
    std::uint32_t result = 0U;
    if (!handler(request, result, userData))
        return CxiSvcDispatchStatus::kUnhandled;
    if (completeCxiSvc(process, exceptions, request, result) !=
            CxiSvcResumeStatus::kOk)
        return CxiSvcDispatchStatus::kResumeFailed;
    return CxiSvcDispatchStatus::kOk;
}

// ExitProcess (SVC 0x03) terminates the guest rather than returning to it.
// Keep this separate from ordinary returning services.
inline CxiSvcDispatchStatus dispatchCxiExitProcess(
        CxiProcessControlBlock& process, ArmExceptionContext& exceptions,
        const CxiProcessRunResult& run) noexcept {
    if (run.status != CxiProcessRunStatus::kYieldedForSvc ||
        run.execution.status != ArmInterruptRunStatus::kSoftwareInterrupt ||
        run.execution.svcCaptureStatus != ArmSvcCaptureStatus::kOk)
        return CxiSvcDispatchStatus::kInvalidRun;
    if (!process.context.ready ||
        process.lifecycle.state != CxiProcessLifecycleState::kYieldedForSvc ||
        process.lifecycle.dispatchedServices == UINT32_MAX)
        return CxiSvcDispatchStatus::kInvalidState;
    const auto& request = run.execution.lastSvcRequest;
    ArmSvcRequest current{};
    if (request.immediate != 0x03U ||
        captureArmSvcRequest(process.context.cpu, request.immediate, current) !=
            ArmSvcCaptureStatus::kOk ||
        current.returnAddress != request.returnAddress ||
        current.arguments != request.arguments)
        return CxiSvcDispatchStatus::kInvalidRequest;
    // Validate the boundary without committing a return to guest execution.
    auto candidate = process;
    auto candidateExceptions = exceptions;
    if (completeCxiSvc(candidate, candidateExceptions, request, 0U) !=
            CxiSvcResumeStatus::kOk)
        return CxiSvcDispatchStatus::kInvalidRequest;
    if (exitCxiProcess(process) != CxiProcessLifecycleResult::kOk)
        return CxiSvcDispatchStatus::kInvalidState;
    ++process.lifecycle.dispatchedServices;
    return CxiSvcDispatchStatus::kOk;
}

} // namespace cyber3ds
