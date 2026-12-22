#include "arm_exception_return.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    for (unsigned mode : {0x10U, 0x1FU}) {
        ArmCpuState cpu{};
        ArmExceptionContext ctx{};
        cpu.cpsr = mode;
        cpu.registers[13] = 0x1000U;
        cpu.registers[14] = 0x2000U;
        assert(enterArmException(cpu, ctx, planArmException(ArmExceptionKind::kIrq, 0U, cpu.cpsr, 0x3000U)));
        cpu.registers[13] = 0x4000U;
        cpu.registers[14] = 0x5000U;
        assert(returnFromArmException(cpu, ctx, 0x6000U));
        assert(cpu.cpsr == mode);
        assert(cpu.registers[13] == 0x1000U && cpu.registers[14] == 0x2000U);
        const auto* bank = exceptionBank(ctx.banks, 0x12U);
        assert(bank && bank->sp == 0x4000U && bank->lr == 0x5000U);
    }
}
