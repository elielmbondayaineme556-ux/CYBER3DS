#pragma once
#include "arm_exception_stage.h"

namespace cyber3ds {
// Partial exception entry: FIQ banked R8-R12 are not implemented.
// Reject FIQ transitions until those registers are supported.
struct ArmExceptionContext {
    ArmExceptionBanks banks{};
    ArmExceptionBank userSystem{};
};
inline bool enterArmException(ArmCpuState& cpu, ArmExceptionContext& context,
                              const ArmExceptionPlan& plan) noexcept {
    const auto oldMode = cpu.cpsr & 0x1FU;
    const auto newMode = plan.newCpsr & 0x1FU;
    if (oldMode == 0x11U || newMode == 0x11U ||
        plan.savedCpsr != cpu.cpsr || !exceptionBank(context.banks, newMode))
        return false;
    ArmExceptionBank* outgoing = exceptionBank(context.banks, oldMode);
    if (!outgoing) {
        if (oldMode != 0x10U && oldMode != 0x1FU) return false;
        outgoing = &context.userSystem;
    }
    outgoing->sp = cpu.registers[13];
    outgoing->lr = cpu.registers[14];
    if (!stageExceptionBank(context.banks, plan)) return false;
    const auto* incoming = exceptionBank(context.banks, newMode);
    cpu.registers[13] = incoming->sp;
    cpu.registers[14] = incoming->lr;
    cpu.registers[15] = plan.vector;
    cpu.cpsr = plan.newCpsr;
    return true;
}
} // namespace cyber3ds
