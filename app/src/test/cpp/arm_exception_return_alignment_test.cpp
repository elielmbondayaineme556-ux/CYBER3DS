#include "arm_exception_return.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    for (unsigned thumb = 0; thumb < 2; ++thumb) {
        ArmCpuState cpu{};
        ArmExceptionContext ctx{};
        const unsigned saved = 0x1FU | (thumb ? 0x20U : 0U);
        cpu.cpsr = saved;
        assert(enterArmException(cpu, ctx, planArmException(ArmExceptionKind::kIrq, 0U, saved, 100U)));
        assert(returnFromArmException(cpu, ctx, 0x103U));
        assert(cpu.cpsr == saved);
        assert(cpu.registers[15] == (thumb ? 0x102U : 0x100U));
    }
}
