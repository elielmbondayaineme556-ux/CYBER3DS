#pragma once

#include "arm_thumb_executor.h"
#include "arm_thumb_fetch.h"

#include <cstdint>

namespace cyber3ds {

struct ArmThumbStepResult {
    ArmThumbFetchStatus fetchStatus;
    ArmThumbExecuteStatus executeStatus;
    std::uint32_t instructionAddress;
    std::uint16_t instructionHalfword;
};

// Fetches and executes one supported Thumb instruction from bounded memory.
// Advances PC by two bytes only when execution succeeds. This is not a full
// Thumb CPU, does not implement branches, and is not a 3DS memory map.
ArmThumbStepResult executeArmThumbFetchedStep(
        std::uint32_t instructionAddress, ArmCpuState& state,
        const ArmMemoryBus& memory) noexcept;

}  // namespace cyber3ds
