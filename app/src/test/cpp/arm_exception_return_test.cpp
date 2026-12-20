#include "arm_exception_return.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    ArmCpuState cpu{};
    ArmExceptionContext ctx{};
    cpu.cpsr = 0x30U;
    cpu.registers[8] = 8U; cpu.registers[13] = 13U; cpu.registers[14] = 14U;
    ctx.fiqR8R12[0] = 88U;
    auto plan = planArmException(ArmExceptionKind::kFiq, 0U, cpu.cpsr, 0x100U);
    assert(enterArmException(cpu, ctx, plan));
    assert(cpu.registers[8] == 88U);
    cpu.registers[13] = 99U;
    assert(returnFromArmException(cpu, ctx, 0x104U));
    assert(cpu.cpsr == 0x30U && cpu.registers[8] == 8U);
    assert(cpu.registers[13] == 13U && cpu.registers[14] == 14U && cpu.registers[15] == 0x104U);
    assert(exceptionBank(ctx.banks, 0x11U)->sp == 99U);
    assert(!returnFromArmException(cpu, ctx, 0U));

    // Nested IRQ -> FIQ -> IRQ -> user.
    cpu.cpsr = 0x30U;
    cpu.registers[13] = 0x100U;
    cpu.registers[14] = 0x200U;
    auto irq = planArmException(ArmExceptionKind::kIrq, 0U, cpu.cpsr, 0x304U);
    assert(enterArmException(cpu, ctx, irq));
    cpu.registers[13] = 0x400U;
    cpu.registers[8] = 0x888U;
    auto nested = planArmException(ArmExceptionKind::kFiq, 0U, cpu.cpsr, 0x504U);
    assert(enterArmException(cpu, ctx, nested));
    assert(returnFromArmException(cpu, ctx, 0x508U));
    assert(cpu.cpsr == irq.newCpsr && cpu.registers[13] == 0x400U);
    assert(cpu.registers[8] == 0x888U && cpu.registers[14] == 0x304U);
    assert(returnFromArmException(cpu, ctx, 0x308U));
    assert(cpu.cpsr == 0x30U && cpu.registers[13] == 0x100U);
    assert(cpu.registers[14] == 0x200U && cpu.registers[15] == 0x308U);
}
