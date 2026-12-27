#pragma once

#include "arm_interrupt_step.h"
#include "arm_svc_request.h"

#include <cstddef>
#include <cstdint>

namespace cyber3ds {

constexpr std::uint32_t kArmMaximumInterruptRunCycles = 4096U;

enum class ArmInterruptRunStatus : std::uint8_t {
    kCycleLimitReached = 0,
    kStoppedOnError = 1,
    kInvalidArguments = 2,
    kSoftwareInterrupt = 3,
    kInvalidSvcContext = 4
};

struct ArmInterruptRunResult {
    ArmInterruptRunStatus status;
    std::uint32_t requestedCycles;
    std::uint32_t completedCycles;
    std::uint32_t executedInstructions;
    std::uint32_t takenExceptions;
    ArmInterruptStepStatus lastStepStatus;
    // Valid when lastStepStatus is kSoftwareInterruptTaken.
    std::uint32_t lastSoftwareInterruptImmediate = 0U;
    ArmSvcRequest lastSvcRequest{};
    ArmSvcCaptureStatus svcCaptureStatus = ArmSvcCaptureStatus::kNotInSupervisorMode;
};

// Bounded integration loop. One interrupt-line sample is consumed per cycle;
// callers update the samples from their interrupt controller. Exception entry
// consumes a cycle but not an instruction. This is not a hardware scheduler.
inline ArmInterruptRunResult runArmWithInterrupts(
        CpuTarget target, ArmCpuState& cpu, ArmMemoryBus& memory,
        ArmExceptionContext& context, const ArmInterruptLines* lineSamples,
        std::size_t lineSampleCount, std::uint32_t maxCycles,
        std::uint32_t vectorBase, bool stopOnSoftwareInterrupt = false,
        const CxiProcessAccessPolicy* policy = nullptr) noexcept {
    ArmInterruptRunResult result{ArmInterruptRunStatus::kInvalidArguments,
            maxCycles, 0U, 0U, 0U, ArmInterruptStepStatus::kStopped};
    if (maxCycles == 0U || maxCycles > kArmMaximumInterruptRunCycles ||
        (lineSampleCount != 0U && lineSamples == nullptr) ||
        lineSampleCount < maxCycles ||
        (target != CpuTarget::kArm9 && target != CpuTarget::kArm11))
        return result;

    result.status = ArmInterruptRunStatus::kCycleLimitReached;
    for (std::uint32_t cycle = 0U; cycle < maxCycles; ++cycle) {
        std::uint32_t interruptReturnAddress = 0U;
        // Only an eligible asynchronous interrupt needs this return address.
        // A quiet or masked line must not prevent normal instruction execution.
        const bool interruptEligible =
                (lineSamples[cycle].fiq && !(cpu.cpsr & 0x40U)) ||
                (lineSamples[cycle].irq && !(cpu.cpsr & 0x80U));
        if (interruptEligible && !checkedArmExceptionReturnAddress(
                cpu.registers[kArmProgramCounter], 4U, interruptReturnAddress)) {
            result.status = ArmInterruptRunStatus::kStoppedOnError;
            result.lastStepStatus = ArmInterruptStepStatus::kStopped;
            return result;
        }
        const ArmInterruptStepResult step = stepArmWithInterrupts(
                target, cpu, memory, context, lineSamples[cycle], vectorBase,
                interruptReturnAddress, policy);
        result.lastStepStatus = step.status;
        result.lastSoftwareInterruptImmediate = step.softwareInterruptImmediate;
        if (step.status == ArmInterruptStepStatus::kSoftwareInterruptTaken) {
            result.svcCaptureStatus = captureArmSvcRequest(
                    cpu, step.softwareInterruptImmediate, result.lastSvcRequest);
            if (result.svcCaptureStatus != ArmSvcCaptureStatus::kOk) {
                result.status = ArmInterruptRunStatus::kInvalidSvcContext;
                return result;
            }
        }
        if (step.status == ArmInterruptStepStatus::kStopped) {
            result.status = ArmInterruptRunStatus::kStoppedOnError;
            return result;
        }
        if (step.status == ArmInterruptStepStatus::kInterruptTaken ||
            step.status == ArmInterruptStepStatus::kSoftwareInterruptTaken ||
            step.status == ArmInterruptStepStatus::kUndefinedInstructionTaken ||
            step.status == ArmInterruptStepStatus::kPrefetchAbortTaken ||
            step.status == ArmInterruptStepStatus::kDataAbortTaken)
            ++result.takenExceptions;
        else if (step.status == ArmInterruptStepStatus::kInstructionExecuted)
            ++result.executedInstructions;
        ++result.completedCycles;
        // Yield before executing the exception vector so the host can inspect SVC.
        if (stopOnSoftwareInterrupt && step.status == ArmInterruptStepStatus::kSoftwareInterruptTaken) {
            result.status = ArmInterruptRunStatus::kSoftwareInterrupt;
            return result;
        }
    }
    return result;
}

} // namespace cyber3ds
