#pragma once

#include "arm_cpu_state.h"
#include <cstdint>

namespace cyber3ds {

enum class ArmThumbExecuteStatus : std::uint8_t {
    kExecuted = 0U,
    kUnsupported = 1U,
    kInvalidState = 2U,
    kDataAbort = 3U
};

// Executes only the supported immediate shift and immediate data-processing
// forms. It does not advance PC, fetch instructions, or provide a complete CPU.
ArmThumbExecuteStatus executeArmThumbInstruction(
        ArmCpuState& state, std::uint16_t instruction) noexcept;

}  // namespace cyber3ds
