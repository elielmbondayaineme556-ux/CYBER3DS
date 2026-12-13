#pragma once

#include "arm_cpu_state.h"
#include <cstdint>

namespace cyber3ds {

enum class ArmThumbExecuteStatus : std::uint8_t {
    kExecuted = 0U,
    kUnsupported = 1U,
    kInvalidState = 2U
};

// Executes only the five instruction formats accepted by the limited Thumb decoder.
// It does not advance PC, fetch instructions, or provide a complete Thumb CPU.
ArmThumbExecuteStatus executeArmThumbInstruction(
        ArmCpuState& state, std::uint16_t instruction) noexcept;

}  // namespace cyber3ds
