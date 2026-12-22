#include "arm_exception_return.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    ArmCpuState cpu{};
    ArmExceptionContext ctx{};
    cpu.cpsr = 0x1FU;
    cpu.registers[15] = 0x100U;
    assert(!returnFromArmException(cpu, ctx, 0x200U));
    assert(cpu.cpsr == 0x1FU && cpu.registers[15] == 0x100U);
    auto* irq = exceptionBank(ctx.banks, 0x12U);
    assert(irq);
    cpu.cpsr = 0x12U;
    irq->spsr = 0U; // Invalid destination mode
    assert(!returnFromArmException(cpu, ctx, 0x200U));
    assert(cpu.cpsr == 0x12U && cpu.registers[15] == 0x100U);
    irq->spsr = 0x1FU;
    assert(returnFromArmException(cpu, ctx, 0x203U));
    assert(cpu.cpsr == 0x1FU && cpu.registers[15] == 0x200U);
}
