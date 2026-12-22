#include "arm_exception_return.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    ArmCpuState cpu{};
    ArmExceptionContext ctx{};
    cpu.cpsr = 0x1FU;
    assert(enterArmException(cpu, ctx, planArmException(ArmExceptionKind::kIrq, 0U, cpu.cpsr, 100U)));
    const auto irqStatus = cpu.cpsr;
    cpu.registers[13] = 0x200U;
    cpu.registers[14] = 0x300U;
    assert(enterArmException(cpu, ctx, planArmException(ArmExceptionKind::kIrq, 0U, cpu.cpsr, 400U)));
    assert(cpu.registers[13] == 0x200U && cpu.registers[14] == 400U);
    assert(returnFromArmException(cpu, ctx, 403U));
    assert(cpu.cpsr == irqStatus && cpu.registers[15] == 400U);
}
