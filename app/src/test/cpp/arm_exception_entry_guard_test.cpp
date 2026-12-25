#include "arm_exception_entry.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    ArmCpuState cpu{};
    ArmExceptionContext ctx{};
    cpu.cpsr = 0x1FU;
    cpu.registers[8] = 0x88U;
    cpu.registers[13] = 0x100U;
    cpu.registers[14] = 0x200U;
    cpu.registers[15] = 0x300U;
    auto plan = planArmException(ArmExceptionKind::kIrq, 0, cpu.cpsr, 0x304U);
    plan.savedCpsr ^= 1U;
    assert(!enterArmException(cpu, ctx, plan));
    assert(cpu.cpsr == 0x1FU && cpu.registers[8] == 0x88U);
    assert(cpu.registers[13] == 0x100U && cpu.registers[14] == 0x200U);
    assert(cpu.registers[15] == 0x300U && ctx.userSystem.sp == 0);
    plan.savedCpsr = cpu.cpsr;
    plan.newCpsr = 0x10U; // No exception bank
    assert(!enterArmException(cpu, ctx, plan));
    assert(cpu.cpsr == 0x1FU && ctx.userSystem.sp == 0);
    // Exception entry must preserve the interrupted condition flags and
    // all CPSR control bits except mode, T, and the required interrupt masks.
    cpu.cpsr = 0xA000001FU; // N and C set, System mode
    plan = planArmException(ArmExceptionKind::kIrq, 0U, cpu.cpsr, 0x304U);
    plan.newCpsr ^= 0x80000000U; // Corrupt N flag in the proposed exception CPSR.
    const auto beforeCorruptPlan = cpu.registers;
    assert(!enterArmException(cpu, ctx, plan));
    assert(cpu.cpsr == 0xA000001FU && cpu.registers == beforeCorruptPlan);
    assert(ctx.userSystem.sp == 0U);

    // A rejected transition into FIQ must not partially exchange R8-R12.
    for (unsigned i = 0; i < 5; ++i) {
        cpu.registers[8U + i] = 0x100U + i;
        ctx.fiqR8R12[i] = 0x200U + i;
        ctx.sharedR8R12[i] = 0x300U + i;
    }
    auto rejectedFiq = planArmException(
            ArmExceptionKind::kFiq, 0U, cpu.cpsr, 0x304U);
    rejectedFiq.newCpsr ^= 0x80000000U;
    assert(!enterArmException(cpu, ctx, rejectedFiq));
    for (unsigned i = 0; i < 5; ++i) {
        assert(cpu.registers[8U + i] == 0x100U + i);
        assert(ctx.fiqR8R12[i] == 0x200U + i);
        assert(ctx.sharedR8R12[i] == 0x300U + i);
    }

    plan = planArmException(ArmExceptionKind::kIrq, 0, cpu.cpsr, 0x304U);
    cpu.cpsr = 0U; // Invalid outgoing mode
    plan.savedCpsr = 0U;
    assert(!enterArmException(cpu, ctx, plan));
    assert(cpu.cpsr == 0U && cpu.registers[15] == 0x300U);
    // Masked IRQ delivery must leave CPU state and exception banks untouched.
    cpu.cpsr = 0xDFU; // System mode, IRQ and FIQ masked.
    cpu.registers[13] = 0x444U;
    cpu.registers[14] = 0x555U;
    cpu.registers[15] = 0x666U;
    const auto beforeRegisters = cpu.registers;
    const auto beforeCpsr = cpu.cpsr;
    const auto maskedIrq = deliverArmInterrupt(
            cpu, ctx, ArmExceptionKind::kIrq, 0U, 0x668U);
    assert(maskedIrq == ArmInterruptDelivery::kMasked);
    assert(cpu.registers == beforeRegisters && cpu.cpsr == beforeCpsr);
    const auto maskedFiq = deliverArmInterrupt(
            cpu, ctx, ArmExceptionKind::kFiq, 0U, 0x668U);
    assert(maskedFiq == ArmInterruptDelivery::kMasked);
    assert(cpu.registers == beforeRegisters && cpu.cpsr == beforeCpsr);

    auto* bank = exceptionBank(ctx.banks, 0x12U);
    assert(bank && bank->lr == 0U && bank->spsr == 0U);
}
