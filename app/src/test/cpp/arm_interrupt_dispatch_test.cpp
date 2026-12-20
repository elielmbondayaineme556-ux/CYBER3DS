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
}
