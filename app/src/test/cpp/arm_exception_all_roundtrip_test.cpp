#include "arm_exception_return.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    for (auto kind : {ArmExceptionKind::kUndefined, ArmExceptionKind::kSoftwareInterrupt,
                      ArmExceptionKind::kPrefetchAbort, ArmExceptionKind::kDataAbort,
                      ArmExceptionKind::kIrq, ArmExceptionKind::kFiq}) {
        for (unsigned thumb : {0U, 0x20U}) {
            ArmCpuState cpu{};
            ArmExceptionContext ctx{};
            const unsigned saved = 0xA000001FU | thumb;
            cpu.cpsr = saved;
            cpu.registers[8] = 0x88U;
            cpu.registers[13] = 0x1000U;
            cpu.registers[14] = 0x2000U;
            const auto plan = planArmException(kind, 0x8000U, saved, 0x3000U);
            assert(enterArmException(cpu, ctx, plan));
            assert(cpu.registers[15] == plan.vector);
            assert(cpu.registers[14] == 0x3000U);
            assert((cpu.cpsr & 0x20U) == 0U);
            assert(returnFromArmException(cpu, ctx, 0x4003U));
            assert(cpu.cpsr == saved);
            assert(cpu.registers[8] == 0x88U);
            assert(cpu.registers[13] == 0x1000U && cpu.registers[14] == 0x2000U);
            assert(cpu.registers[15] == (thumb ? 0x4002U : 0x4000U));
        }
    }
}
