#pragma once
#include "dual_cpu_runner.h"
#include "arm_mixed_program_run.h"
#include "arm_interrupt_step.h"

namespace cyber3ds {
// Connect the bounded instruction prototype to the alternating CPU scheduler.
// Each CPU has its own caller-provided memory view; no hardware timing is implied.
struct DualProgramRunResult {
    DualCpuRunResult scheduler;
    ArmMixedProgramRunResult lastProgram;
    bool hasProgramResult;
};
inline DualProgramRunResult runDualPrograms(
        DualCpuRunner& runner, DualCpuState& state,
        ArmMemoryBus& arm9Memory, ArmMemoryBus& arm11Memory,
        std::uint32_t maxSlices) {
    DualProgramRunResult result{};
    result.scheduler = runner.run(state, maxSlices,
        [&](CpuSlice slice, ArmCpuState& cpu, ArmExceptionContext&) {
            const bool arm9 = slice.cpu == CpuId::Arm9;
            const auto steps = slice.ticks > kArmMaximumMixedProgramSteps
                    ? kArmMaximumMixedProgramSteps : slice.ticks;
            result.lastProgram = runArmMixedProgram(
                    arm9 ? CpuTarget::kArm9 : CpuTarget::kArm11,
                    cpu, arm9 ? arm9Memory : arm11Memory, steps);
            result.hasProgramResult = true;
            return result.lastProgram.status == ArmMixedProgramRunStatus::kStepLimitReached;
        });
    return result;
}
// Deliver an externally pending interrupt to one CPU only. The caller retains
// pending state when delivery is masked; this is not an interrupt controller.
inline ArmInterruptDelivery deliverDualInterrupt(DualCpuState& state, CpuId id,
        ArmExceptionKind kind, std::uint32_t vectorBase,
        std::uint32_t returnAddress) noexcept {
    return deliverArmInterrupt(state.cpu(id), state.exceptions(id), kind,
                               vectorBase, returnAddress);
}
// Queue interrupt lines independently for each CPU. Masked or invalid
// delivery remains pending; only successful exception entry consumes it.
inline void requestDualInterrupt(DualCpuState& state, CpuId id,
                                 ArmExceptionKind kind) noexcept {
    auto& pending = state.pending(id);
    if (kind == ArmExceptionKind::kIrq) pending.irq = true;
    if (kind == ArmExceptionKind::kFiq) pending.fiq = true;
}
inline ArmInterruptDelivery deliverPendingDualInterrupt(
        DualCpuState& state, CpuId id, std::uint32_t vectorBase,
        std::uint32_t returnAddress) noexcept {
    auto& pending = state.pending(id);
    if (pending.fiq && !(state.cpu(id).cpsr & 0x40U)) {
        const auto result = deliverDualInterrupt(state, id, ArmExceptionKind::kFiq,
                                                 vectorBase, returnAddress);
        if (result == ArmInterruptDelivery::kDelivered) pending.fiq = false;
        return result;
    }
    if (pending.irq) {
        const auto result = deliverDualInterrupt(state, id, ArmExceptionKind::kIrq,
                                                 vectorBase, returnAddress);
        if (result == ArmInterruptDelivery::kDelivered) pending.irq = false;
        return result;
    }
    return ArmInterruptDelivery::kMasked;
}

enum class DualCpuStepStatus { kInterruptDelivered, kInstructionCompleted, kStopped };
struct DualCpuStepResult {
    DualCpuStepStatus status;
    ArmInterruptDelivery interrupt;
    ArmInterruptStepResult instruction;
};
// Sample queued IRQ/FIQ at every instruction boundary for the selected CPU.
// The caller-provided vector base and PC+4 return address are used by this
// bounded ARM prototype; no hardware interrupt-controller timing is implied.
inline DualCpuStepResult stepDualCpuWithPendingInterrupt(
        DualCpuState& state, CpuId id, ArmMemoryBus& memory,
        std::uint32_t vectorBase) noexcept {
    auto& cpu = state.cpu(id);
    const auto pc = cpu.registers[kArmProgramCounter];
    // Keep the prototype's caller-visible PC+4 convention, but never let
    // unsigned wraparound turn an invalid return address into low memory.
    if (pc > (~std::uint32_t{0} - 4U)) {
        ArmInterruptStepResult stopped{};
        stopped.status = ArmInterruptStepStatus::kStopped;
        stopped.instruction.status = ArmMixedProgramRunStatus::kStoppedOnError;
        stopped.instruction.requestedSteps = 1U;
        stopped.instruction.pcBefore = stopped.instruction.pcAfter = pc;
        return {DualCpuStepStatus::kStopped,
                ArmInterruptDelivery::kInvalidState, stopped};
    }
    const auto returnAddress = pc + 4U;
    const auto delivery = deliverPendingDualInterrupt(
            state, id, vectorBase, returnAddress);
    if (delivery == ArmInterruptDelivery::kDelivered)
        return {DualCpuStepStatus::kInterruptDelivered, delivery, {}};
    if (delivery == ArmInterruptDelivery::kInvalidKind ||
        delivery == ArmInterruptDelivery::kInvalidState) {
        ArmInterruptStepResult stopped{};
        stopped.status = ArmInterruptStepStatus::kStopped;
        stopped.instruction.status = ArmMixedProgramRunStatus::kStoppedOnError;
        stopped.instruction.requestedSteps = 1U;
        stopped.instruction.pcBefore = stopped.instruction.pcAfter = pc;
        return {DualCpuStepStatus::kStopped, delivery, stopped};
    }
    const auto step = stepArmWithInterrupts(
            id == CpuId::Arm9 ? CpuTarget::kArm9 : CpuTarget::kArm11,
            cpu, memory, state.exceptions(id), {}, vectorBase, returnAddress);
    if (step.status == ArmInterruptStepStatus::kStopped)
        return {DualCpuStepStatus::kStopped, delivery, step};
    return {DualCpuStepStatus::kInstructionCompleted, delivery, step};
}
// Interrupt-aware scheduler path. Each abstract tick samples that CPU's
// pending lines before executing an instruction; exception entry consumes a
// tick without executing the interrupted instruction.
inline DualProgramRunResult runDualProgramsWithInterrupts(
        DualCpuRunner& runner, DualCpuState& state,
        ArmMemoryBus& arm9Memory, ArmMemoryBus& arm11Memory,
        std::uint32_t maxSlices, std::uint32_t vectorBase) {
    DualProgramRunResult result{};
    result.scheduler = runner.run(state, maxSlices,
        [&](CpuSlice slice, ArmCpuState&, ArmExceptionContext&) {
            const auto steps = slice.ticks > kArmMaximumMixedProgramSteps
                    ? kArmMaximumMixedProgramSteps : slice.ticks;
            auto& memory = slice.cpu == CpuId::Arm9 ? arm9Memory : arm11Memory;
            for (std::uint32_t i = 0U; i < steps; ++i) {
                const auto step = stepDualCpuWithPendingInterrupt(
                        state, slice.cpu, memory, vectorBase);
                if (step.status == DualCpuStepStatus::kStopped) {
                    result.lastProgram = step.instruction.instruction;
                    result.hasProgramResult = true;
                    return false;
                }
                if (step.status == DualCpuStepStatus::kInstructionCompleted) {
                    result.lastProgram = step.instruction.instruction;
                    result.hasProgramResult = true;
                }
            }
            return true;
        });
    return result;
}
} // namespace cyber3ds
