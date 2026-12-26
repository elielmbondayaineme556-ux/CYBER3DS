#pragma once

#include "arm_banked_registers.h"

namespace cyber3ds {

// Switch banks explicitly; the live registers are authoritative for the
// current mode. This does not perform exception entry or save CPSR to SPSR.
inline bool switchArmRegisterBank(ArmCpuState& state, ArmBankedRegisters& banks,
                                 ArmProcessorMode next) noexcept {
    ArmProcessorMode current{};
    if (!readArmProcessorMode(state, current)) return false;
    auto* from = armStackLinkBank(banks, current);
    auto* to = armStackLinkBank(banks, next);
    if (!from || !to) return false;
    if (current == next) return true;
    if (from != to) {
        (*from)[0] = state.registers[13];
        (*from)[1] = state.registers[14];
        state.registers[13] = (*to)[0];
        state.registers[14] = (*to)[1];
    }
    if ((current == ArmProcessorMode::kFiq) != (next == ArmProcessorMode::kFiq)) {
        for (unsigned i = 0; i < 5; ++i) {
            const auto old = state.registers[8 + i];
            state.registers[8 + i] = banks.fiqR8ToR12[i];
            banks.fiqR8ToR12[i] = old;
        }
    }
    return writeArmProcessorMode(state, next);
}

}  // namespace cyber3ds
