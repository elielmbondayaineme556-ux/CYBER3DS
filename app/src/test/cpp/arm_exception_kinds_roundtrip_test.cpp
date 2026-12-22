#include "arm_exception_return.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    for (auto kind : {ArmExceptionKind::kUndefined, ArmExceptionKind::kSoftwareInterrupt,
                      ArmExceptionKind::kPrefetchAbort, ArmExceptionKind::kDataAbort,
                      ArmExceptionKind::kIrq, ArmExceptionKind::kFiq}) {
        ArmCpuState cpu{};
        ArmExceptionContext ctx{};
        cpu.cpsr = 0xA000003FU;
        cpu.registers[13] = 0x1000U;
        cpu.registers[14] = 0x2000U;
        const auto saved = cpu.cpsr;
        const auto plan = planArmException(kind, 0xFFFF0000U, saved, 0x3000U);
        assert(enterArmException(cpu, ctx, plan));
        assert(cpu.registers[15] == plan.vector);
        assert((cpu.cpsr & 0x20U) == 0U);
        assert(returnFromArmException(cpu, ctx, 0x3003U));
        assert(cpu.cpsr == saved);
        assert(cpu.registers[15] == 0x3002U);
        assert(cpu.registers[13] == 0x1000U && cpu.registers[14] == 0x2000U);
    }
}
