#include "arm_interrupt_dispatch.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    ArmCpuState cpu{};
    ArmExceptionContext ctx{};
    cpu.cpsr = 0x1FU;
    for (unsigned i = 0; i < 16; ++i) cpu.registers[i] = 0x100U + i;
    ctx.userSystem.sp = 0x555U;
    ctx.fiqR8R12[0] = 0x777U;
    ctx.banks.banks[0].spsr = 0x888U;
    const auto before = cpu;
    assert(!dispatchArmInterrupt(cpu, ctx, {false,false}, 0U, 0x400U));
    assert(cpu.cpsr == before.cpsr);
    for (unsigned i = 0; i < 16; ++i) assert(cpu.registers[i] == before.registers[i]);
    assert(ctx.userSystem.sp == 0x555U && ctx.fiqR8R12[0] == 0x777U);
    assert(ctx.banks.banks[0].spsr == 0x888U);
}
