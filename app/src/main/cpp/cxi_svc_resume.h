#pragma once

#include "cxi_process_lifecycle.h"
#include "arm_exception_return.h"

namespace cyber3ds {

// Host-side prototype: the caller must implement the service and supply its
// result. This helper does not implement any 3DS kernel service.
enum class CxiSvcResumeStatus : std::uint8_t {
    kOk, kInvalidState, kInvalidRequest, kInvalidExceptionContext
};

inline CxiSvcResumeStatus completeCxiSvc(
        CxiProcessControlBlock& process, ArmExceptionContext& exceptions,
        const ArmSvcRequest& request, std::uint32_t resultR0) noexcept {
    if (!process.context.ready ||
        process.lifecycle.state != CxiProcessLifecycleState::kYieldedForSvc ||
        process.lifecycle.dispatchedServices == UINT32_MAX)
        return CxiSvcResumeStatus::kInvalidState;
    auto& cpu = process.context.cpu;
    if (cpu.registers[14U] != request.returnAddress ||
        (request.returnAddress & 1U) != 0U)
        return CxiSvcResumeStatus::kInvalidRequest;
    if ((cpu.cpsr & kArmCpsrModeMask) !=
        static_cast<std::uint32_t>(ArmProcessorMode::kSupervisor))
        return CxiSvcResumeStatus::kInvalidExceptionContext;
    // ARM returns require word alignment; Thumb returns require halfword
    // alignment. Reject rather than silently rounding the requested address.
    const auto bank = exceptionBankIndex(cpu.cpsr & kArmCpsrModeMask);
    if (bank < 0) return CxiSvcResumeStatus::kInvalidExceptionContext;
    const auto savedStatus = exceptions.banks.banks[static_cast<unsigned>(bank)].spsr;
    if ((savedStatus & 0x20U) == 0U && (request.returnAddress & 3U) != 0U)
        return CxiSvcResumeStatus::kInvalidRequest;
    // Validate and restore on copies so a failed return leaves the process
    // and exception banks unchanged.
    auto candidateCpu = cpu;
    auto candidateExceptions = exceptions;
    if (!returnFromArmException(candidateCpu, candidateExceptions,
                                request.returnAddress))
        return CxiSvcResumeStatus::kInvalidExceptionContext;
    candidateCpu.registers[0U] = resultR0;
    cpu = candidateCpu;
    exceptions = candidateExceptions;
    resumeCxiProcessAfterSvc(process);
    return CxiSvcResumeStatus::kOk;
}

} // namespace cyber3ds
