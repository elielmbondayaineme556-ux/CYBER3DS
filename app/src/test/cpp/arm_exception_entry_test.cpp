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
}
