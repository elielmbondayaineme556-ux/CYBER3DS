#include "arm_interrupt_dispatch.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    ArmCpuState cpu{};
    ArmExceptionContext ctx{};
    cpu.cpsr = 0x1FU | 0xC0U;
    cpu.registers[15] = 100U;
    assert(!dispatchArmInterrupt(cpu, ctx, {true,true}, 0U, 104U));
    assert(cpu.registers[15] == 100U && cpu.cpsr == 0xDFU);
    cpu.cpsr = 0x1FU | 0x40U;
    assert(dispatchArmInterrupt(cpu, ctx, {true,true}, 0U, 104U));
    assert(cpu.registers[15] == 24U && (cpu.cpsr & 31U) == 0x12U);
    cpu.cpsr = 0x00U;
    cpu.registers[15] = 100U;
    assert(!dispatchArmInterrupt(cpu, ctx, {true,false}, 0U, 104U));
    assert(cpu.cpsr == 0U && cpu.registers[15] == 100U);
}
