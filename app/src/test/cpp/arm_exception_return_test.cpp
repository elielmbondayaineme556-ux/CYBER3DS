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
}
