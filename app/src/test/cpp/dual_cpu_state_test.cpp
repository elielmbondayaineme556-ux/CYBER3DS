#include "dual_cpu_state.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    DualCpuState state{};
    state.cpu(CpuId::Arm9).cpsr = 0x10U;
    state.cpu(CpuId::Arm11).cpsr = 0x30U;
    state.cpu(CpuId::Arm9).registers[13] = 0x100U;
    state.cpu(CpuId::Arm11).registers[13] = 0x200U;
    auto plan = planArmException(ArmExceptionKind::kIrq, 0U,
                                 state.cpu(CpuId::Arm9).cpsr, 0x104U);
    assert(enterArmException(state.cpu(CpuId::Arm9), state.exceptions(CpuId::Arm9), plan));
    assert(state.cpu(CpuId::Arm11).cpsr == 0x30U);
    assert(state.cpu(CpuId::Arm11).registers[13] == 0x200U);
    assert(state.exceptions(CpuId::Arm9).userSystem.sp == 0x100U);
    assert(state.exceptions(CpuId::Arm11).userSystem.sp == 0U);
    auto other = planArmException(ArmExceptionKind::kFiq, 0U,
                                  state.cpu(CpuId::Arm11).cpsr, 0x204U);
    assert(enterArmException(state.cpu(CpuId::Arm11), state.exceptions(CpuId::Arm11), other));
    assert(state.cpu(CpuId::Arm9).registers[14] == 0x104U);
    assert(state.exceptions(CpuId::Arm11).userSystem.sp == 0x200U);

    // Pending interrupt lines are independent: changing one CPU's IRQ/FIQ
    // state must never leak into the other CPU's interrupt state.
    state.pending(CpuId::Arm9).irq = true;
    state.pending(CpuId::Arm9).fiq = false;
    state.pending(CpuId::Arm11).irq = false;
    state.pending(CpuId::Arm11).fiq = true;
    assert(state.pending(CpuId::Arm9).irq);
    assert(!state.pending(CpuId::Arm9).fiq);
    assert(!state.pending(CpuId::Arm11).irq);
    assert(state.pending(CpuId::Arm11).fiq);

    state.pending(CpuId::Arm9).irq = false;
    state.pending(CpuId::Arm11).fiq = false;
    assert(!state.pending(CpuId::Arm9).irq);
    assert(!state.pending(CpuId::Arm11).fiq);
}
