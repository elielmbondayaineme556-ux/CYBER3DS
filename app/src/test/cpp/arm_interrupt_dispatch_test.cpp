#include "arm_interrupt_dispatch.h"
#include "arm_exception_return.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    ArmCpuState cpu{};
    cpu.cpsr = 0x1FU;
    cpu.registers[13] = 0x1000U;
    ArmExceptionContext ctx{};
    assert(!dispatchArmInterrupt(cpu, ctx, {}, 0U, 0x104U));
    assert(dispatchArmInterrupt(cpu, ctx, {true, true}, 0U, 0x104U));
    assert((cpu.cpsr & 31U) == 0x11U && cpu.registers[15] == 28U);
    assert(!dispatchArmInterrupt(cpu, ctx, {true, true}, 0U, 0x108U));
    assert(returnFromArmException(cpu, ctx, 0x100U));
    assert(cpu.cpsr == 0x1FU && cpu.registers[13] == 0x1000U);
    assert(dispatchArmInterrupt(cpu, ctx, {true, false}, 0U, 0x104U));
    assert((cpu.cpsr & 31U) == 0x12U && cpu.registers[15] == 24U);
    assert(dispatchArmInterrupt(cpu, ctx, {false, true}, 0U, 0x1CU));
    assert(returnFromArmException(cpu, ctx, 0x18U));
    assert((cpu.cpsr & 31U) == 0x12U);
    assert(returnFromArmException(cpu, ctx, 0x100U));
    assert(cpu.cpsr == 0x1FU);

    // Exercise all IRQ/FIQ mask and pending-line combinations.
    for (unsigned mask = 0; mask < 4; ++mask) {
        for (unsigned pending = 0; pending < 4; ++pending) {
            ArmCpuState state{};
            ArmExceptionContext banks{};
            state.cpsr = 0x1FU | ((mask & 1U) ? 0x80U : 0U)
                               | ((mask & 2U) ? 0x40U : 0U);
            state.registers[15] = 0x100U;
            const auto before = state;
            const bool fiq = (pending & 2U) && !(mask & 2U);
            const bool irq = (pending & 1U) && !(mask & 1U);
            const bool taken = dispatchArmInterrupt(state, banks,
                {(pending & 1U) != 0U, (pending & 2U) != 0U}, 0x1000U, 0x104U);
            assert(taken == (fiq || irq));
            if (taken) {
                assert((state.cpsr & 31U) == (fiq ? 0x11U : 0x12U));
                assert(state.registers[15] == (fiq ? 0x101CU : 0x1018U));
                assert(state.registers[14] == 0x104U);
                assert(returnFromArmException(state, banks, 0x100U));
            }
            assert(state.cpsr == before.cpsr && state.registers == before.registers);
        }
    }
}
