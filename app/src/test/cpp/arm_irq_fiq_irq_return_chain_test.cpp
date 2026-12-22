#include "arm_interrupt_dispatch.h"
#include "arm_exception_return.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    ArmCpuState cpu{};
    ArmExceptionContext ctx{};
    cpu.cpsr = 0x1FU;
    cpu.registers[8] = 8U;
    cpu.registers[13] = 13U;
    assert(dispatchArmInterrupt(cpu, ctx, {true,false}, 0U, 0x100U));
    const auto irqStatus = cpu.cpsr;
    cpu.registers[8] = 80U;
    cpu.registers[13] = 130U;
    assert(dispatchArmInterrupt(cpu, ctx, {true,true}, 0U, 0x200U));
    assert((cpu.cpsr & 0x1FU) == 0x11U);
    cpu.registers[8] = 800U;
    assert(returnFromArmException(cpu, ctx, 0x200U));
    assert(cpu.cpsr == irqStatus && cpu.registers[8] == 80U && cpu.registers[13] == 130U);
    assert(returnFromArmException(cpu, ctx, 0x100U));
    assert(cpu.cpsr == 0x1FU && cpu.registers[8] == 80U && cpu.registers[13] == 13U);
    assert(ctx.fiqR8R12[0] == 800U);
}
