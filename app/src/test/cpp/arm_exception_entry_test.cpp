#include "arm_exception_entry.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    ArmCpuState cpu{};
    ArmExceptionContext ctx{};
    cpu.cpsr = 0x30U;
    cpu.registers[13] = 0x100U;
    cpu.registers[14] = 0x200U;
    auto* irq = exceptionBank(ctx.banks, 0x12U);
    irq->sp = 0x300U;
    const auto plan = planArmException(ArmExceptionKind::kIrq, 0U, cpu.cpsr, 0x404U);
    assert(enterArmException(cpu, ctx, plan));
    assert(ctx.userSystem.sp == 0x100U && ctx.userSystem.lr == 0x200U);
    assert(cpu.registers[13] == 0x300U && cpu.registers[14] == 0x404U);
    assert(cpu.registers[15] == 24U && cpu.cpsr == plan.newCpsr);
    assert(irq->spsr == 0x30U);
    const auto fiq = planArmException(ArmExceptionKind::kFiq, 0U, cpu.cpsr, 0U);
    cpu.registers[8] = 0x888U;
    ctx.fiqR8R12[0] = 0x999U;
    assert(enterArmException(cpu, ctx, fiq));
    assert(cpu.registers[8] == 0x999U && ctx.sharedR8R12[0] == 0x888U);
    assert(!enterArmException(cpu, ctx, plan)); // stale plan
    const auto back = planArmException(ArmExceptionKind::kSoftwareInterrupt, 0U, cpu.cpsr, 0x500U);
    assert(enterArmException(cpu, ctx, back));
    assert(cpu.registers[8] == 0x888U && ctx.fiqR8R12[0] == 0x999U);
    // Re-entering the same exception mode overwrites its single SPSR/LR bank.
    cpu.cpsr = 0x13U;
    cpu.registers[13] = 0x900U;
    cpu.registers[14] = 0x111U;
    auto nested = planArmException(ArmExceptionKind::kSoftwareInterrupt, 0U, cpu.cpsr, 0x222U);
    assert(enterArmException(cpu, ctx, nested));
    auto* svc = exceptionBank(ctx.banks, 0x13U);
    assert(svc && svc->spsr == 0x13U && svc->lr == 0x222U);
    assert(cpu.registers[13] == 0x900U && cpu.registers[14] == 0x222U);
    // A stale plan must not modify either the CPU or the banked context.
    const auto stale = planArmException(ArmExceptionKind::kIrq, 0U, cpu.cpsr ^ 0x80U, 0x444U);
    const auto cpuBefore = cpu;
    const auto ctxBefore = ctx;
    assert(!enterArmException(cpu, ctx, stale));
    assert(cpu.cpsr == cpuBefore.cpsr && cpu.registers == cpuBefore.registers);
    assert(ctx.userSystem.sp == ctxBefore.userSystem.sp);
    assert(ctx.fiqR8R12 == ctxBefore.fiqR8R12);
    assert(ctx.sharedR8R12 == ctxBefore.sharedR8R12);
    for (unsigned i = 0; i < ctx.banks.banks.size(); ++i) {
        assert(ctx.banks.banks[i].sp == ctxBefore.banks.banks[i].sp);
        assert(ctx.banks.banks[i].lr == ctxBefore.banks.banks[i].lr);
        assert(ctx.banks.banks[i].spsr == ctxBefore.banks.banks[i].spsr);
    }

    // An invalid destination mode must leave all active and banked state intact.
    auto invalid = planArmException(ArmExceptionKind::kIrq, 0U, cpu.cpsr, 0x888U);
    invalid.newCpsr = (invalid.newCpsr & ~0x1FU) | 0x10U;
    const auto beforeInvalidCpu = cpu;
    const auto beforeInvalidCtx = ctx;
    assert(!enterArmException(cpu, ctx, invalid));
    assert(cpu.cpsr == beforeInvalidCpu.cpsr && cpu.registers == beforeInvalidCpu.registers);
    assert(ctx.userSystem.sp == beforeInvalidCtx.userSystem.sp);
    assert(ctx.userSystem.lr == beforeInvalidCtx.userSystem.lr);
    assert(ctx.fiqR8R12 == beforeInvalidCtx.fiqR8R12);
    assert(ctx.sharedR8R12 == beforeInvalidCtx.sharedR8R12);
    for (unsigned i = 0; i < ctx.banks.banks.size(); ++i) {
        assert(ctx.banks.banks[i].sp == beforeInvalidCtx.banks.banks[i].sp);
        assert(ctx.banks.banks[i].lr == beforeInvalidCtx.banks.banks[i].lr);
        assert(ctx.banks.banks[i].spsr == beforeInvalidCtx.banks.banks[i].spsr);
    }
    // Masked interrupts must not modify the active or banked state.
    ArmCpuState interruptCpu{};
    ArmExceptionContext interruptCtx{};
    interruptCpu.cpsr = 0xD0U; // user mode, IRQ and FIQ masked
    interruptCpu.registers[15] = 0x100U;
    assert(deliverArmInterrupt(interruptCpu, interruptCtx, ArmExceptionKind::kIrq, 0U, 0x104U)
            == ArmInterruptDelivery::kMasked);
    assert(deliverArmInterrupt(interruptCpu, interruptCtx, ArmExceptionKind::kFiq, 0U, 0x104U)
            == ArmInterruptDelivery::kMasked);
    assert(interruptCpu.cpsr == 0xD0U && interruptCpu.registers[15] == 0x100U);
    interruptCpu.cpsr = 0x50U; // IRQ enabled, FIQ masked
    assert(deliverArmInterrupt(interruptCpu, interruptCtx, ArmExceptionKind::kIrq, 0U, 0x104U)
            == ArmInterruptDelivery::kDelivered);
    assert(interruptCpu.registers[15] == 24U && interruptCpu.registers[14] == 0x104U);
    assert(exceptionBank(interruptCtx.banks, 0x12U)->spsr == 0x50U);
    assert(deliverArmInterrupt(interruptCpu, interruptCtx, ArmExceptionKind::kSoftwareInterrupt, 0U, 0U)
            == ArmInterruptDelivery::kInvalidKind);
    // The IRQ above preserved the FIQ mask. Enable FIQ explicitly for this case.
    interruptCpu.cpsr &= ~0x40U;
    interruptCpu.registers[8] = 0x123U;
    interruptCtx.fiqR8R12[0] = 0x456U;
    assert(deliverArmInterrupt(interruptCpu, interruptCtx, ArmExceptionKind::kFiq, 0U, 0x1CU)
            == ArmInterruptDelivery::kDelivered);
    assert(interruptCpu.registers[8] == 0x456U);
    assert(interruptCtx.sharedR8R12[0] == 0x123U);
    assert((interruptCpu.cpsr & 0xC0U) == 0xC0U);
    const auto fiqBefore = interruptCpu;
    assert(deliverArmInterrupt(interruptCpu, interruptCtx, ArmExceptionKind::kIrq, 0U, 0U)
            == ArmInterruptDelivery::kMasked);
    assert(interruptCpu.cpsr == fiqBefore.cpsr && interruptCpu.registers == fiqBefore.registers);
}
