#include "../app/src/main/cpp/arm_exception_entry.h"
#include <cassert>

int main() {
    using namespace cyber3ds;
    ArmCpuState cpu{};
    ArmExceptionContext context{};
    cpu.cpsr = 0x30U; // User, Thumb
    cpu.registers[13] = 0x1000U;
    cpu.registers[14] = 0x2000U;
    auto plan = planArmException(ArmExceptionKind::kDataAbort, 0U, cpu.cpsr, 0x104U);
    assert(enterArmException(cpu, context, plan));
    assert(cpu.cpsr == 0x97U);
    assert(cpu.registers[15] == 0x10U && cpu.registers[14] == 0x104U);
    auto* bank = exceptionBank(context.banks, 0x17U);
    assert(bank && bank->spsr == 0x30U);
    assert(context.userSystem.sp == 0x1000U && context.userSystem.lr == 0x2000U);
    auto stale = plan;
    assert(!enterArmException(cpu, context, stale));
    assert(cpu.registers[15] == 0x10U);
}
