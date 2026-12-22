#pragma once
#include "dual_cpu_runner.h"
#include "arm_mixed_program_run.h"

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
} // namespace cyber3ds
