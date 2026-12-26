#pragma once

#include "arm_cpu_state.h"

namespace cyber3ds {

// Storage only: this does not perform exception entry or bank registers.
struct ArmSavedStatus {
    std::uint32_t fiq{0U};
    std::uint32_t irq{0U};
    std::uint32_t supervisor{0U};
    std::uint32_t abort{0U};
    std::uint32_t undefined{0U};
};

inline bool writeArmSavedStatus(ArmSavedStatus& saved, ArmProcessorMode mode,
                                std::uint32_t value) noexcept {
    switch (mode) {
        case ArmProcessorMode::kFiq: saved.fiq = value; return true;
        case ArmProcessorMode::kIrq: saved.irq = value; return true;
        case ArmProcessorMode::kSupervisor: saved.supervisor = value; return true;
        case ArmProcessorMode::kAbort: saved.abort = value; return true;
        case ArmProcessorMode::kUndefined: saved.undefined = value; return true;
        default: return false;
    }
}

inline bool readArmSavedStatus(const ArmSavedStatus& saved, ArmProcessorMode mode,
                               std::uint32_t& value) noexcept {
    switch (mode) {
        case ArmProcessorMode::kFiq: value = saved.fiq; return true;
        case ArmProcessorMode::kIrq: value = saved.irq; return true;
        case ArmProcessorMode::kSupervisor: value = saved.supervisor; return true;
        case ArmProcessorMode::kAbort: value = saved.abort; return true;
        case ArmProcessorMode::kUndefined: value = saved.undefined; return true;
        default: return false;
    }
}

}  // namespace cyber3ds
