#include "dual_cpu_step.h"
#include <array>
#include <cassert>
using namespace cyber3ds;
// Each CPU accepts its own interrupt independently.
int main() {
    std::array<std::uint8_t, 128> bytes{};
    ArmMemoryBus memory(bytes.data(), bytes.size());
    DualCpuState state{};
    state.arm9.cpsr = state.arm11.cpsr = 0x1FU;
    state.arm9.registers[15] = 32U;
    state.arm11.registers[15] = 64U;
    auto first = stepDualCpu(CpuId::Arm9, state, memory, {{true,false}, 0U, 36U});
    assert(first.status == ArmInterruptStepStatus::kInterruptTaken);
    assert(state.arm9.registers[15] == 24U);
    assert(state.arm11.registers[15] == 64U && state.arm11.cpsr == 0x1FU);
    auto second = stepDualCpu(CpuId::Arm11, state, memory, {{true,false}, 0U, 68U});
    assert(second.status == ArmInterruptStepStatus::kInterruptTaken);
    assert(state.arm11.registers[15] == 24U && state.arm9.registers[15] == 24U);
    assert(state.arm9.registers[14] == 36U && state.arm11.registers[14] == 68U);

    // Latched IRQ requests are delivered and consumed only by their owner.
    DualCpuState pendingState{};
    pendingState.arm9.cpsr = pendingState.arm11.cpsr = 0x1FU;
    pendingState.arm9.registers[15] = 32U;
    pendingState.arm11.registers[15] = 64U;
    pendingState.pending(CpuId::Arm9).irq = true;
    pendingState.pending(CpuId::Arm11).irq = true;
    auto pendingIrq = stepDualCpu(CpuId::Arm9, pendingState, memory, {});
    assert(pendingIrq.status == ArmInterruptStepStatus::kInterruptTaken);
    assert(!pendingState.pending(CpuId::Arm9).irq);
    assert(pendingState.pending(CpuId::Arm11).irq);
    assert(pendingState.arm11.registers[15] == 64U);

    // FIQ has priority; a pending IRQ remains latched for a later boundary.
    DualCpuState priorityState{};
    priorityState.arm9.cpsr = 0x1FU;
    priorityState.arm9.registers[15] = 32U;
    priorityState.pending(CpuId::Arm9).irq = true;
    priorityState.pending(CpuId::Arm9).fiq = true;
    auto priority = stepDualCpu(CpuId::Arm9, priorityState, memory, {});
    assert(priority.status == ArmInterruptStepStatus::kInterruptTaken);
    assert(!priorityState.pending(CpuId::Arm9).fiq);
    assert(priorityState.pending(CpuId::Arm9).irq);

    // A masked pending FIQ must not block an eligible IRQ; only IRQ is consumed.
    DualCpuState maskedState{};
    maskedState.arm9.cpsr = 0x5FU; // User mode, FIQ masked, IRQ unmasked.
    maskedState.arm9.registers[15] = 32U;
    maskedState.pending(CpuId::Arm9).irq = true;
    maskedState.pending(CpuId::Arm9).fiq = true;
    auto masked = stepDualCpu(CpuId::Arm9, maskedState, memory, {});
    assert(masked.status == ArmInterruptStepStatus::kInterruptTaken);
    assert(!maskedState.pending(CpuId::Arm9).irq);
    assert(maskedState.pending(CpuId::Arm9).fiq);

    // If exception entry is rejected, the latched request must not be lost.
    DualCpuState invalidState{};
    invalidState.arm9.cpsr = 0U; // Invalid processor mode.
    invalidState.arm9.registers[15] = 32U;
    invalidState.pending(CpuId::Arm9).irq = true;
    auto invalid = stepDualCpu(CpuId::Arm9, invalidState, memory, {});
    assert(invalid.status == ArmInterruptStepStatus::kStopped);
    assert(invalidState.pending(CpuId::Arm9).irq);
    assert(invalidState.arm9.registers[15] == 32U);
}
