#include "arm_exception_return.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    ArmCpuState cpu{};
    ArmExceptionContext ctx{};
    cpu.cpsr = 0x1FU;
    cpu.registers[8] = 123U;
    cpu.registers[13] = 456U;
    cpu.registers[14] = 789U;
    ctx.fiqR8R12[0] = 42U;
    assert(enterArmException(cpu, ctx, planArmException(ArmExceptionKind::kIrq, 0U, cpu.cpsr, 100U)));
    assert(cpu.registers[8] == 123U);
    const auto irqCpsr = cpu.cpsr;
    assert(enterArmException(cpu, ctx, planArmException(ArmExceptionKind::kFiq, 0U, cpu.cpsr, 200U)));
    assert(cpu.registers[8] == 42U);
    cpu.registers[8] = 99U;
    assert(returnFromArmException(cpu, ctx, 200U));
    assert(cpu.cpsr == irqCpsr && cpu.registers[8] == 123U && cpu.registers[14] == 100U);
    assert(returnFromArmException(cpu, ctx, 100U));
    assert(cpu.cpsr == 0x1FU && cpu.registers[13] == 456U && cpu.registers[14] == 789U);
    assert(ctx.fiqR8R12[0] == 99U);
}
