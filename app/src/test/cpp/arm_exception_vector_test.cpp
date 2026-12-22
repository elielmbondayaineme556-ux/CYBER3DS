#include "arm_exception_entry.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    const ArmExceptionKind kinds[] = {
        ArmExceptionKind::kUndefined, ArmExceptionKind::kSoftwareInterrupt,
        ArmExceptionKind::kPrefetchAbort, ArmExceptionKind::kDataAbort,
        ArmExceptionKind::kIrq, ArmExceptionKind::kFiq
    };
    const unsigned offsets[] = {4, 8, 12, 16, 24, 28};
    const unsigned modes[] = {0x1B, 0x13, 0x17, 0x17, 0x12, 0x11};
    for (unsigned i = 0; i < 6; ++i) {
        ArmCpuState cpu{};
        ArmExceptionContext ctx{};
        cpu.cpsr = 0xA000003FU;
        auto plan = planArmException(kinds[i], 0xFFFF0000U, cpu.cpsr, 0x1234U);
        assert(enterArmException(cpu, ctx, plan));
        assert(cpu.registers[15] == 0xFFFF0000U + offsets[i]);
        assert((cpu.cpsr & 31U) == modes[i]);
        assert((cpu.cpsr & 0xA0U) == 0x80U);
        assert((cpu.cpsr & 0xF0000000U) == 0xA0000000U);
        assert(cpu.registers[14] == 0x1234U);
        auto* bank = exceptionBank(ctx.banks, modes[i]);
        assert(bank && bank->spsr == 0xA000003FU);
    }
}
