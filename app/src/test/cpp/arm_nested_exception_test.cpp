#include "arm_exception_return.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    ArmCpuState cpu{};
    ArmExceptionContext ctx{};
    cpu.cpsr = 0x1FU;
    cpu.registers[8] = 123U;
    cpu.registers[9] = 124U;
    cpu.registers[10] = 125U;
    cpu.registers[11] = 126U;
    cpu.registers[12] = 127U;
    cpu.registers[13] = 456U;
    cpu.registers[14] = 789U;
    ctx.fiqR8R12 = {42U, 43U, 44U, 45U, 46U};
    assert(enterArmException(cpu, ctx, planArmException(ArmExceptionKind::kIrq, 0U, cpu.cpsr, 100U)));
    assert(cpu.registers[8] == 123U);
    const auto irqCpsr = cpu.cpsr;
    assert(enterArmException(cpu, ctx, planArmException(ArmExceptionKind::kFiq, 0U, cpu.cpsr, 200U)));
    assert(cpu.registers[8] == 42U && cpu.registers[9] == 43U &&
           cpu.registers[10] == 44U && cpu.registers[11] == 45U &&
           cpu.registers[12] == 46U);
    cpu.registers[8] = 99U;
    cpu.registers[9] = 98U;
    cpu.registers[10] = 97U;
    cpu.registers[11] = 96U;
    cpu.registers[12] = 95U;
    assert(returnFromArmException(cpu, ctx, 200U));
    assert(cpu.cpsr == irqCpsr && cpu.registers[8] == 123U &&
           cpu.registers[9] == 124U && cpu.registers[10] == 125U &&
           cpu.registers[11] == 126U && cpu.registers[12] == 127U &&
           cpu.registers[14] == 100U);
    assert(returnFromArmException(cpu, ctx, 100U));
    assert(cpu.cpsr == 0x1FU && cpu.registers[13] == 456U && cpu.registers[14] == 789U);
    assert(ctx.fiqR8R12 == (std::array<std::uint32_t, 5>{99U, 98U, 97U, 96U, 95U}));
}
