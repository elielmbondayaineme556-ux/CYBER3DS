#pragma once
#include "arm_exception_entry.h"

namespace cyber3ds {
// Restore a saved status and register banks. Caller supplies the return PC.
inline bool returnFromArmException(ArmCpuState& cpu, ArmExceptionContext& ctx,
                                   std::uint32_t returnPc) noexcept {
    const auto oldMode = cpu.cpsr & 0x1FU;
    auto* outgoing = exceptionBank(ctx.banks, oldMode);
    if (!outgoing) return false;
    const auto saved = outgoing->spsr;
    const auto newMode = saved & 0x1FU;
    auto* incoming = exceptionBank(ctx.banks, newMode);
    if (!incoming) {
        if (newMode != 0x10U && newMode != 0x1FU) return false;
        incoming = &ctx.userSystem;
    }
    if ((oldMode == 0x11U) != (newMode == 0x11U)) {
        auto& outHigh = oldMode == 0x11U ? ctx.fiqR8R12 : ctx.sharedR8R12;
        const auto& inHigh = newMode == 0x11U ? ctx.fiqR8R12 : ctx.sharedR8R12;
        for (unsigned i = 0; i < 5; ++i) outHigh[i] = cpu.registers[8 + i];
        for (unsigned i = 0; i < 5; ++i) cpu.registers[8 + i] = inHigh[i];
    }
    outgoing->sp = cpu.registers[13];
    outgoing->lr = cpu.registers[14];
    cpu.registers[13] = incoming->sp;
    cpu.registers[14] = incoming->lr;
    // The restored instruction set determines PC alignment.
    cpu.registers[15] = returnPc & ((saved & 0x20U) ? ~1U : ~3U);
    cpu.cpsr = saved;
    return true;
}
} // namespace cyber3ds
