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

    // Invalid saved mode must not partially restore registers or banks.
    cpu.cpsr = 0x11U;
    cpu.registers[8] = 0xABU;
    cpu.registers[13] = 0xCDU;
    cpu.registers[14] = 0xEFU;
    exceptionBank(ctx.banks, 0x11U)->spsr = 0U;
    const auto before = cpu;
    const auto banksBefore = ctx;
    assert(!returnFromArmException(cpu, ctx, 0x900U));
    assert(cpu.cpsr == before.cpsr && cpu.registers == before.registers);
    assert(ctx.fiqR8R12 == banksBefore.fiqR8R12);
    assert(ctx.sharedR8R12 == banksBefore.sharedR8R12);
    for (unsigned n = 0; n < ctx.banks.banks.size(); ++n) {
        assert(ctx.banks.banks[n].sp == banksBefore.banks.banks[n].sp);
        assert(ctx.banks.banks[n].lr == banksBefore.banks.banks[n].lr);
        assert(ctx.banks.banks[n].spsr == banksBefore.banks.banks[n].spsr);
    }
    // A same-mode return keeps the active SP and LR.
    exceptionBank(ctx.banks, 0x11U)->spsr = 0x11U;
    assert(returnFromArmException(cpu, ctx, 0x904U));
    assert(cpu.registers[8] == 0xABU && cpu.registers[13] == 0xCDU);
    assert(cpu.registers[14] == 0xEFU && cpu.registers[15] == 0x904U);

    // Restore Thumb and ARM PCs with the appropriate alignment.
    exceptionBank(ctx.banks, 0x11U)->spsr = 0x30U;
    assert(returnFromArmException(cpu, ctx, 0x907U));
    assert(cpu.registers[15] == 0x906U && (cpu.cpsr & 0x20U));
    cpu.cpsr = 0x11U;
    exceptionBank(ctx.banks, 0x11U)->spsr = 0x1FU;
    assert(returnFromArmException(cpu, ctx, 0x90BU));
    assert(cpu.registers[15] == 0x908U && !(cpu.cpsr & 0x20U));

    // User and system modes have no SPSR and cannot perform exception return.
    for (const auto mode : {0x10U, 0x1FU}) {
        cpu.cpsr = mode;
        const auto active = cpu;
        const auto context = ctx;
        assert(!returnFromArmException(cpu, ctx, 0x123U));
        assert(cpu.cpsr == active.cpsr && cpu.registers == active.registers);
        assert(ctx.userSystem.sp == context.userSystem.sp);
        assert(ctx.userSystem.lr == context.userSystem.lr);
        assert(ctx.fiqR8R12 == context.fiqR8R12);
        assert(ctx.sharedR8R12 == context.sharedR8R12);
        for (unsigned n = 0; n < ctx.banks.banks.size(); ++n) {
            assert(ctx.banks.banks[n].sp == context.banks.banks[n].sp);
            assert(ctx.banks.banks[n].lr == context.banks.banks[n].lr);
            assert(ctx.banks.banks[n].spsr == context.banks.banks[n].spsr);
        }
    }
}
