#include "arm_interrupt_dispatch.h"
#include "arm_exception_return.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    ArmCpuState cpu{};
    ArmExceptionContext ctx{};
    cpu.cpsr = 0x3FU; // System mode, Thumb
    cpu.registers[8] = 123U;
    cpu.registers[13] = 0x100U;
    cpu.registers[14] = 0x200U;
    assert(dispatchArmInterrupt(cpu, ctx, {false,true}, 0U, 0x42U));
    assert((cpu.cpsr & 0x1FU) == 0x11U);
    cpu.registers[8] = 456U;
    cpu.registers[13] = 0x300U;
    assert(returnFromArmException(cpu, ctx, 0x43U));
    assert(cpu.cpsr == 0x3FU);
    assert(cpu.registers[8] == 123U);
    assert(cpu.registers[13] == 0x100U && cpu.registers[14] == 0x200U);
    assert(cpu.registers[15] == 0x42U);
    assert(ctx.fiqR8R12[0] == 456U);
}
