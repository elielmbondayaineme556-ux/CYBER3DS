#pragma once

#include "arm_cpu_state.h"

namespace cyber3ds {

// Storage only. CPU mode switching must explicitly save and restore banks.
struct ArmBankedRegisters {
    std::array<std::uint32_t, 2> userSystem{};
    std::array<std::uint32_t, 2> fiq{};
    std::array<std::uint32_t, 2> irq{};
    std::array<std::uint32_t, 2> supervisor{};
    std::array<std::uint32_t, 2> abort{};
    std::array<std::uint32_t, 2> undefined{};
    std::array<std::uint32_t, 5> fiqR8ToR12{};
};

// Selects the bank for R13/R14. User and System share a bank.
inline std::array<std::uint32_t, 2>* armStackLinkBank(
        ArmBankedRegisters& banks, ArmProcessorMode mode) noexcept {
    switch (mode) {
        case ArmProcessorMode::kUser:
        case ArmProcessorMode::kSystem: return &banks.userSystem;
        case ArmProcessorMode::kFiq: return &banks.fiq;
        case ArmProcessorMode::kIrq: return &banks.irq;
        case ArmProcessorMode::kSupervisor: return &banks.supervisor;
        case ArmProcessorMode::kAbort: return &banks.abort;
        case ArmProcessorMode::kUndefined: return &banks.undefined;
        default: return nullptr;
    }
}

}  // namespace cyber3ds
