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
    for (unsigned i = 0; i < 5; ++i) {
        cpu.registers[8U + i] = 0x800U + i;
        ctx.fiqR8R12[i] = 0xF000U + i;
        ctx.sharedR8R12[i] = 0xA000U + i;
    }
    auto* bank = exceptionBank(ctx.banks, 0x12U);
    assert(bank);
    bank->spsr = 0U; // Invalid saved mode
    assert(!returnFromArmException(cpu, ctx, 0x123U));
    assert(cpu.cpsr == 0x12U && cpu.registers[13] == 0x100U);
    assert(cpu.registers[14] == 0x200U && cpu.registers[15] == 0x300U);
    assert(bank->sp == 0U && bank->lr == 0U);
    for (unsigned i = 0; i < 5; ++i) {
        assert(cpu.registers[8U + i] == 0x800U + i);
        assert(ctx.fiqR8R12[i] == 0xF000U + i);
        assert(ctx.sharedR8R12[i] == 0xA000U + i);
    }
    assert(ctx.userSystem.sp == 0U && ctx.userSystem.lr == 0U);
    bank->spsr = 0x3FU; // System, Thumb
    ctx.userSystem.sp = 0x400U;
    ctx.userSystem.lr = 0x500U;
    assert(returnFromArmException(cpu, ctx, 0x123U));
    assert(cpu.cpsr == 0x3FU && cpu.registers[15] == 0x122U);
    assert(cpu.registers[13] == 0x400U && cpu.registers[14] == 0x500U);
    assert(bank->sp == 0x100U && bank->lr == 0x200U);
    // Return from a privileged exception mode to User. User/System
    // share the same physical R13/R14 bank.
    cpu.cpsr = 0x12U; // Resume from IRQ mode, where SPSR_irq is available.
    cpu.registers[13] = 0x180U;
    cpu.registers[14] = 0x280U;
    bank->spsr = 0x10U;
    ctx.userSystem.sp = 0x600U;
    ctx.userSystem.lr = 0x700U;
    assert(returnFromArmException(cpu, ctx, 0x800U));
    assert((cpu.cpsr & 0x1FU) == 0x10U);
    assert(cpu.registers[13] == 0x600U && cpu.registers[14] == 0x700U);

}
