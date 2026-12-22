#include "arm_exception_return.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    ArmCpuState cpu{};
    ArmExceptionContext ctx{};
    cpu.cpsr = 0x12U; // IRQ
    cpu.registers[13] = 0x100U;
    cpu.registers[14] = 0x200U;
    cpu.registers[15] = 0x300U;
    auto* bank = exceptionBank(ctx.banks, 0x12U);
    assert(bank);
    bank->spsr = 0U; // Invalid saved mode
    assert(!returnFromArmException(cpu, ctx, 0x123U));
    assert(cpu.cpsr == 0x12U && cpu.registers[13] == 0x100U);
    assert(cpu.registers[14] == 0x200U && cpu.registers[15] == 0x300U);
    assert(bank->sp == 0U && bank->lr == 0U);
    bank->spsr = 0x3FU; // System, Thumb
    ctx.userSystem.sp = 0x400U;
    ctx.userSystem.lr = 0x500U;
    assert(returnFromArmException(cpu, ctx, 0x123U));
    assert(cpu.cpsr == 0x3FU && cpu.registers[15] == 0x122U);
    assert(cpu.registers[13] == 0x400U && cpu.registers[14] == 0x500U);
    assert(bank->sp == 0x100U && bank->lr == 0x200U);
}
