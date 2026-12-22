#include "arm_exception_return.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    ArmCpuState cpu{};
    ArmExceptionContext ctx{};
    cpu.cpsr = 0x12U;
    cpu.registers[13] = 0x1234U;
    cpu.registers[14] = 0x5678U;
    cpu.registers[15] = 0x100U;
    // A saved status with an invalid mode must not modify CPU state.
    auto* bank = exceptionBank(ctx.banks, 0x12U);
    assert(bank);
    bank->spsr = 0U;
    assert(!returnFromArmException(cpu, ctx, 0x200U));
    assert(cpu.cpsr == 0x12U);
    assert(cpu.registers[13] == 0x1234U);
    assert(cpu.registers[14] == 0x5678U);
    assert(cpu.registers[15] == 0x100U);
    assert(bank->spsr == 0U);
    cpu.cpsr = 0x1FU;
    assert(!returnFromArmException(cpu, ctx, 0x200U));
    assert(cpu.cpsr == 0x1FU && cpu.registers[15] == 0x100U);
}
