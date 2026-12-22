#include "arm_interrupt_dispatch.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    ArmCpuState cpu{};
    ArmExceptionContext context{};
    cpu.cpsr = 0x1FU;
    assert(dispatchArmInterrupt(cpu, context, {true,true}, 0U, 0x44U));
    assert((cpu.cpsr & 0x1FU) == 0x11U);
    assert(cpu.registers[15] == 0x1CU);
    assert((cpu.cpsr & 0xC0U) == 0xC0U);
    ArmCpuState masked{};
    ArmExceptionContext maskedContext{};
    masked.cpsr = 0x5FU; // FIQ masked, IRQ enabled
    assert(dispatchArmInterrupt(masked, maskedContext, {true,true}, 0U, 0x44U));
    assert((masked.cpsr & 0x1FU) == 0x12U);
    assert(masked.registers[15] == 0x18U);
    ArmCpuState blocked{};
    ArmExceptionContext blockedContext{};
    blocked.cpsr = 0xDFU;
    assert(!dispatchArmInterrupt(blocked, blockedContext, {true,true}, 0U, 0x44U));
    assert(blocked.cpsr == 0xDFU);
}
