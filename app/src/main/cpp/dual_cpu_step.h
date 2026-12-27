#pragma once
#include "dual_cpu_runner.h"
#include "arm_interrupt_step.h"

namespace cyber3ds {
// Execute one instruction boundary per slice. Tick budgets are not yet
// hardware cycles. External lines and latched per-CPU requests are combined.
struct DualCpuBoundary {
    ArmInterruptLines lines{};
    std::uint32_t vectorBase{0};
    std::uint32_t returnAddress{0};
};
inline ArmInterruptStepResult stepDualCpu(CpuId id, DualCpuState& state,
        ArmMemoryBus& memory, const DualCpuBoundary& boundary) noexcept {
    auto& cpu = state.cpu(id);
    auto& pending = state.pending(id);
    ArmInterruptLines lines{
        boundary.lines.irq || pending.irq || pending.interCpuIrq,
        boundary.lines.fiq || pending.fiq
    };
    const bool takeFiq = lines.fiq && !(cpu.cpsr & 0x40U);
    const bool takeIrq = !takeFiq && lines.irq && !(cpu.cpsr & 0x80U);
    const auto target = id == CpuId::Arm9 ? CpuTarget::kArm9 : CpuTarget::kArm11;
    auto result = stepArmWithInterrupts(target, cpu, memory,
        state.exceptions(id), lines, boundary.vectorBase,
        boundary.returnAddress);
    // Pending requests are latched events owned by this CPU. Consume only the
    // request actually accepted; externally driven lines remain caller-owned.
    if (result.status == ArmInterruptStepStatus::kInterruptTaken) {
        if (takeFiq && pending.fiq) pending.fiq = false;
        else if (takeIrq && pending.irq) pending.irq = false;
    }
    return result;
}
} // namespace cyber3ds
