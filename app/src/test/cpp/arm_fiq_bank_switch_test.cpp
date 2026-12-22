#include "arm_exception_return.h"
#include <cassert>
using namespace cyber3ds;

int main() {
    ArmCpuState cpu{};
    ArmExceptionContext context{};
    cpu.cpsr = 0x1FU; // System mode, ARM state.
    for (unsigned i = 0; i < 5; ++i) cpu.registers[8U + i] = 10U + i;
    cpu.registers[13] = 0x1000U;
    cpu.registers[14] = 0x2000U;

    // System -> FIQ: the FIQ bank starts independently from shared R8-R12.
    auto fiq = planArmException(ArmExceptionKind::kFiq, 0U, cpu.cpsr, 0x3000U);
    assert(enterArmException(cpu, context, fiq));
    for (unsigned i = 0; i < 5; ++i) {
        assert(cpu.registers[8U + i] == 0U);
        cpu.registers[8U + i] = 100U + i;
    }

    // FIQ -> IRQ: shared R8-R12 must be restored, not the FIQ bank.
    auto irq = planArmException(ArmExceptionKind::kIrq, 0U, cpu.cpsr, 0x4000U);
    assert(enterArmException(cpu, context, irq));
    for (unsigned i = 0; i < 5; ++i) {
        assert(cpu.registers[8U + i] == 10U + i);
        cpu.registers[8U + i] = 200U + i;
    }

    // IRQ -> FIQ: both banks must survive the nested mode transition.
    assert(returnFromArmException(cpu, context, 0x5000U));
    assert((cpu.cpsr & 0x1FU) == 0x11U);
    for (unsigned i = 0; i < 5; ++i) assert(cpu.registers[8U + i] == 100U + i);

    // FIQ -> System: the modified shared bank is restored on final return.
    assert(returnFromArmException(cpu, context, 0x6000U));
    assert((cpu.cpsr & 0x1FU) == 0x1FU);
    for (unsigned i = 0; i < 5; ++i) assert(cpu.registers[8U + i] == 200U + i);
    for (unsigned i = 0; i < 5; ++i) {
        assert(context.fiqR8R12[i] == 100U + i);
        assert(context.sharedR8R12[i] == 200U + i);
    }
    assert(cpu.registers[13] == 0x1000U && cpu.registers[14] == 0x2000U);
}
