#include "arm_exception_return.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    ArmCpuState cpu{};
    ArmExceptionContext ctx{};
    cpu.cpsr = 0x1FU;
    cpu.registers[8] = 123U;
    cpu.registers[9] = 124U;
    cpu.registers[10] = 125U;
    cpu.registers[11] = 126U;
    cpu.registers[12] = 127U;
    cpu.registers[13] = 456U;
    cpu.registers[14] = 789U;
    ctx.fiqR8R12 = {42U, 43U, 44U, 45U, 46U};
    assert(enterArmException(cpu, ctx, planArmException(ArmExceptionKind::kIrq, 0U, cpu.cpsr, 100U)));
    assert(cpu.registers[8] == 123U);
    const auto irqCpsr = cpu.cpsr;
    assert(enterArmException(cpu, ctx, planArmException(ArmExceptionKind::kFiq, 0U, cpu.cpsr, 200U)));
    assert(cpu.registers[8] == 42U && cpu.registers[9] == 43U &&
           cpu.registers[10] == 44U && cpu.registers[11] == 45U &&
           cpu.registers[12] == 46U);
    cpu.registers[8] = 99U;
    cpu.registers[9] = 98U;
    cpu.registers[10] = 97U;
    cpu.registers[11] = 96U;
    cpu.registers[12] = 95U;
    assert(returnFromArmException(cpu, ctx, 200U));
    assert(cpu.cpsr == irqCpsr && cpu.registers[8] == 123U &&
           cpu.registers[9] == 124U && cpu.registers[10] == 125U &&
           cpu.registers[11] == 126U && cpu.registers[12] == 127U &&
           cpu.registers[14] == 100U);
    assert(returnFromArmException(cpu, ctx, 100U));
    assert(cpu.cpsr == 0x1FU && cpu.registers[13] == 456U && cpu.registers[14] == 789U);
    assert(ctx.fiqR8R12 == (std::array<std::uint32_t, 5>{99U, 98U, 97U, 96U, 95U}));

    // A corrupt SPSR mode must be rejected before exception-return state changes.
    ArmCpuState invalidCpu{};
    ArmExceptionContext invalidCtx{};
    invalidCpu.cpsr = 0x12U; // IRQ mode
    invalidCpu.registers[8] = 0xA8U;
    invalidCpu.registers[13] = 0xD00DU;
    invalidCpu.registers[14] = 0xE00EU;
    auto* irqBank = exceptionBank(invalidCtx.banks, 0x12U);
    assert(irqBank != nullptr);
    irqBank->sp = 0x1111U;
    irqBank->lr = 0x2222U;
    irqBank->spsr = 0x00U; // Invalid processor mode.
    const auto invalidCpsrBefore = invalidCpu.cpsr;
    const auto invalidR8Before = invalidCpu.registers[8];
    const auto invalidSpBefore = invalidCpu.registers[13];
    const auto invalidLrBefore = invalidCpu.registers[14];
    assert(!returnFromArmException(invalidCpu, invalidCtx, 0x3456U));
    assert(invalidCpu.cpsr == invalidCpsrBefore);
    assert(invalidCpu.registers[8] == invalidR8Before);
    assert(invalidCpu.registers[13] == invalidSpBefore);
    assert(invalidCpu.registers[14] == invalidLrBefore);
    assert(irqBank->sp == 0x1111U && irqBank->lr == 0x2222U);
}

    // Exception return aligns the restored PC to the restored instruction set.
    ArmCpuState armReturnCpu{};
    ArmExceptionContext armReturnCtx{};
    armReturnCpu.cpsr = 0x12U; // IRQ mode
    auto* armIrqBank = exceptionBank(armReturnCtx.banks, 0x12U);
    assert(armIrqBank != nullptr);
    armIrqBank->spsr = 0x1FU; // System mode, ARM state
    assert(returnFromArmException(armReturnCpu, armReturnCtx, 0x1237U));
    assert(armReturnCpu.registers[15] == 0x1234U);
    assert(armReturnCpu.cpsr == 0x1FU);

    ArmCpuState thumbReturnCpu{};
    ArmExceptionContext thumbReturnCtx{};
    thumbReturnCpu.cpsr = 0x12U; // IRQ mode
    auto* thumbIrqBank = exceptionBank(thumbReturnCtx.banks, 0x12U);
    assert(thumbIrqBank != nullptr);
    thumbIrqBank->spsr = 0x3FU; // System mode, Thumb state
    assert(returnFromArmException(thumbReturnCpu, thumbReturnCtx, 0x1237U));
    assert(thumbReturnCpu.registers[15] == 0x1236U);
    assert(thumbReturnCpu.cpsr == 0x3FU);

}
