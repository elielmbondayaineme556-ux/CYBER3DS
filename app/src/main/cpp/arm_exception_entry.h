#pragma once
#include "arm_exception_stage.h"

namespace cyber3ds {
// Exception entry with separate FIQ R8-R12 and shared non-FIQ registers.
struct ArmExceptionContext {
    ArmExceptionBanks banks{};
    ArmExceptionBank userSystem{};
    std::array<std::uint32_t, 5> fiqR8R12{};
    std::array<std::uint32_t, 5> sharedR8R12{};
};
inline bool enterArmException(ArmCpuState& cpu, ArmExceptionContext& context,
                              const ArmExceptionPlan& plan) noexcept {
    const auto oldMode = cpu.cpsr & 0x1FU;
    const auto newMode = plan.newCpsr & 0x1FU;
    if (plan.savedCpsr != cpu.cpsr || !exceptionBank(context.banks, newMode))
        return false;
    ArmExceptionBank* outgoing = exceptionBank(context.banks, oldMode);
    if (!outgoing) {
        if (oldMode != 0x10U && oldMode != 0x1FU) return false;
        outgoing = &context.userSystem;
    }
    if ((oldMode == 0x11U) != (newMode == 0x11U)) {
        auto& outgoingHigh = oldMode == 0x11U ? context.fiqR8R12 : context.sharedR8R12;
        const auto& incomingHigh = newMode == 0x11U ? context.fiqR8R12 : context.sharedR8R12;
        for (unsigned i = 0; i < 5; ++i) outgoingHigh[i] = cpu.registers[8 + i];
        for (unsigned i = 0; i < 5; ++i) cpu.registers[8 + i] = incomingHigh[i];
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
