#pragma once
#include "arm_exception_entry.h"

namespace cyber3ds {
// Interrupt lines are sampled at an instruction boundary. The caller supplies
// the architecture-appropriate return address for that boundary.
struct ArmInterruptLines {
    bool irq{false};
    bool fiq{false};
};
inline bool dispatchArmInterrupt(ArmCpuState& cpu, ArmExceptionContext& context,
        const ArmInterruptLines& lines, std::uint32_t vectorBase,
        std::uint32_t returnAddress) noexcept {
    ArmExceptionKind kind;
    if (lines.fiq && !(cpu.cpsr & 0x40U)) kind = ArmExceptionKind::kFiq;
    else if (lines.irq && !(cpu.cpsr & 0x80U)) kind = ArmExceptionKind::kIrq;
    else return false;
    return enterArmException(cpu, context,
            planArmException(kind, vectorBase, cpu.cpsr, returnAddress));
}
} // namespace cyber3ds
