#pragma once
#include "three_dsx_arm_memory.h"
#include "cpu_service_request.h"
#include "three_dsx_session.h"
#include "arm_exception_return.h"

namespace cyber3ds {
// Host-invoked prototype only; not the 3DS kernel IPC ABI.
// Rebuild the validated guest memory view for each request. Invalid mappings
// must not reach a service handler.
template <std::size_t Capacity, std::size_t MaxPayloadBytes>
ServiceDispatchStatus submitThreeDsxServiceRequest(
        const ThreeDsxInfo& info, const ThreeDsxSegmentBuffers& buffers,
        const ThreeDsxSegmentBases& bases, const ThreeDsxStack* stack,
        const ArmCpuState& cpu,
        const GuestServiceAdapter<Capacity, MaxPayloadBytes>& adapter) noexcept {
    ThreeDsxArmMemoryView memory(info, buffers, bases, stack);
    if (!memory.valid()) return ServiceDispatchStatus::kInvalidPayload;
    return submitCpuServiceRequest(cpu, memory.bus(), adapter);
}
// Reserved synthetic SVC number; not a Nintendo kernel service number.
constexpr std::uint32_t kPrototypeServiceImmediate = 0x2AU;
// ExitProcess terminates the prototype without resuming guest execution.
constexpr std::uint32_t kPrototypeExitProcessImmediate = 0x03U;
// Host-only prototype: handle a yielded SVC using the existing synthetic
// r0/r1/r2 convention. This is not the Nintendo 3DS kernel SVC/IPC ABI.
// Validate exception return before invoking a potentially stateful handler.
// On rejection, leave the CPU in the exception state for the host to inspect.
template <std::size_t Capacity, std::size_t MaxPayloadBytes>
ServiceDispatchStatus handlePrototypeThreeDsxInterrupt(
        const ThreeDsxSessionResult& session, const ThreeDsxInfo& info,
        const ThreeDsxSegmentBuffers& buffers, const ThreeDsxSegmentBases& bases,
        const ThreeDsxStack* stack, ArmCpuState& cpu, ArmExceptionContext& exceptions,
        const GuestServiceAdapter<Capacity, MaxPayloadBytes>& adapter) noexcept {
    if (session.status != ThreeDsxSessionStatus::kSoftwareInterrupt ||
        session.execution.lastStepStatus != ArmInterruptStepStatus::kSoftwareInterruptTaken ||
        session.execution.lastSoftwareInterruptImmediate != kPrototypeServiceImmediate ||
        (cpu.cpsr & 0x1FU) != 0x13U)
        return ServiceDispatchStatus::kInvalidPayload;
    ArmCpuState returned = cpu;
    ArmExceptionContext restored = exceptions;
    if (!returnFromArmException(returned, restored, cpu.registers[14]))
        return ServiceDispatchStatus::kInvalidPayload;
    const auto status = submitThreeDsxServiceRequest(info, buffers, bases, stack, cpu, adapter);
    if (status == ServiceDispatchStatus::kDispatched) {
        cpu = returned;
        exceptions = restored;
    }
    return status;
}
// Resume an initialized prototype with one shared cycle budget.
enum class PrototypeServiceRunStatus { kBudgetReached, kSessionStopped, kServiceRejected, kInvalidArguments, kProcessExited, kUnhandledSvc };
struct PrototypeServiceRunResult {
    PrototypeServiceRunStatus status;
    std::uint32_t completedCycles;
    std::uint32_t dispatchedServices;
    ThreeDsxSessionResult lastSession;
    ServiceDispatchStatus lastDispatch;
    // Totals across all resumptions, including the final stopped session.
    std::uint32_t executedInstructions = 0U;
    std::uint32_t takenExceptions = 0U;
};
template <std::size_t Capacity, std::size_t MaxPayloadBytes>
PrototypeServiceRunResult resumePrototypeThreeDsxWithServices(
        const ThreeDsxInfo& info, const ThreeDsxSegmentBuffers& buffers,
        const ThreeDsxSegmentBases& bases, const ThreeDsxStack* stack,
        ArmCpuState& cpu, ArmExceptionContext& exceptions,
        const ArmInterruptLines* samples, std::size_t sampleCount,
        std::uint32_t cycles, std::uint32_t vectorBase,
        const GuestServiceAdapter<Capacity, MaxPayloadBytes>& adapter) noexcept {
    PrototypeServiceRunResult out{PrototypeServiceRunStatus::kInvalidArguments,
        0U, 0U, {ThreeDsxSessionStatus::kExecutionStopped, {}}, ServiceDispatchStatus::kInvalidPayload};
    if (!samples || cycles == 0U || cycles > kArmMaximumInterruptRunCycles || sampleCount < cycles) return out;
    while (out.completedCycles < cycles) {
        const auto remaining = cycles - out.completedCycles;
        out.lastSession = resumeThreeDsxSession(info, buffers, bases, cpu, exceptions,
            samples + out.completedCycles, sampleCount - out.completedCycles, remaining, vectorBase, stack, true);
        out.completedCycles += out.lastSession.execution.completedCycles;
        out.executedInstructions += out.lastSession.execution.executedInstructions;
        out.takenExceptions += out.lastSession.execution.takenExceptions;
        // A yielded session must consume budget before another iteration.
        // Never dispatch a potentially stateful service on a zero-progress yield.
        if (out.lastSession.status == ThreeDsxSessionStatus::kSoftwareInterrupt &&
            out.lastSession.execution.completedCycles == 0U) {
            out.status = PrototypeServiceRunStatus::kSessionStopped;
            return out;
        }
        if (out.lastSession.status == ThreeDsxSessionStatus::kBudgetReached) {
            out.status = PrototypeServiceRunStatus::kBudgetReached;
            return out;
        }
        if (out.lastSession.status != ThreeDsxSessionStatus::kSoftwareInterrupt) {
            out.status = PrototypeServiceRunStatus::kSessionStopped;
            return out;
        }
        if (out.lastSession.execution.lastSoftwareInterruptImmediate == kPrototypeExitProcessImmediate &&
            out.lastSession.execution.lastStepStatus == ArmInterruptStepStatus::kSoftwareInterruptTaken &&
            (cpu.cpsr & 0x1FU) == 0x13U) {
            out.status = PrototypeServiceRunStatus::kProcessExited;
            return out;
        }
        if (out.lastSession.execution.lastSoftwareInterruptImmediate != kPrototypeServiceImmediate) {
            out.status = PrototypeServiceRunStatus::kUnhandledSvc;
            return out;
        }
        out.lastDispatch = handlePrototypeThreeDsxInterrupt(out.lastSession,
            info, buffers, bases, stack, cpu, exceptions, adapter);
        if (out.lastDispatch != ServiceDispatchStatus::kDispatched) {
            out.status = PrototypeServiceRunStatus::kServiceRejected;
            return out;
        }
        ++out.dispatchedServices;
    }
    out.status = PrototypeServiceRunStatus::kBudgetReached;
    return out;
}
// Start a fresh prototype session and handle synthetic services within one budget.
// Invalid memory, entry or run arguments leave the caller's CPU and banks unchanged.
template <std::size_t Capacity, std::size_t MaxPayloadBytes>
PrototypeServiceRunResult runPrototypeThreeDsxWithServices(
        const ThreeDsxInfo& info, const ThreeDsxSegmentBuffers& buffers,
        const ThreeDsxSegmentBases& bases, const ThreeDsxStack* stack,
        std::uint32_t entryOffset, ArmInstructionSetState instructionSet,
        ArmCpuState& cpu, ArmExceptionContext& exceptions,
        const ArmInterruptLines* samples, std::size_t sampleCount,
        std::uint32_t cycles, std::uint32_t vectorBase,
        const GuestServiceAdapter<Capacity, MaxPayloadBytes>& adapter) noexcept {
    PrototypeServiceRunResult out{PrototypeServiceRunStatus::kInvalidArguments,
        0U, 0U, {ThreeDsxSessionStatus::kInvalidMemory, {}}, ServiceDispatchStatus::kInvalidPayload};
    ThreeDsxArmMemoryView memory(info, buffers, bases, stack);
    if (!memory.valid()) return out;
    ArmCpuState initial{};
    if (initializeThreeDsxArmEntry(info, bases.code, entryOffset, instructionSet, initial) !=
            ThreeDsxArmEntryStatus::kReady) {
        out.lastSession.status = ThreeDsxSessionStatus::kInvalidEntry;
        return out;
    }
    if (!samples || cycles == 0U || cycles > kArmMaximumInterruptRunCycles || sampleCount < cycles)
        return out;
    initial.cpsr = (initial.cpsr & ~0x1FU) | 0x1FU;
    if (stack != nullptr)
        initial.registers[kArmStackPointer] = stack->base + static_cast<std::uint32_t>(stack->size);
    cpu = initial;
    exceptions = ArmExceptionContext{};
    return resumePrototypeThreeDsxWithServices(info, buffers, bases, stack, cpu,
            exceptions, samples, sampleCount, cycles, vectorBase, adapter);
}
} // namespace cyber3ds
