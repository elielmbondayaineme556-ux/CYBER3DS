#pragma once
#include "dual_cpu_runner.h"
#include "arm_interrupt_step.h"

namespace cyber3ds {
// Execute one instruction boundary per slice. Tick budgets are not yet
// hardware cycles. The caller supplies interrupt lines and return addresses.
struct DualCpuBoundary {
    ArmInterruptLines lines{};
    std::uint32_t vectorBase{0};
    std::uint32_t returnAddress{0};
};
inline ArmInterruptStepResult stepDualCpu(CpuId id, DualCpuState& state,
        ArmMemoryBus& memory, const DualCpuBoundary& boundary) noexcept {
    const auto target = id == CpuId::Arm9 ? CpuTarget::kArm9 : CpuTarget::kArm11;
    return stepArmWithInterrupts(target, state.cpu(id), memory,
        state.exceptions(id), boundary.lines, boundary.vectorBase,
        boundary.returnAddress);
}
} // namespace cyber3ds
