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
// Advances PC by two bytes for sequential instructions and preserves branch
// targets for the implemented B, B<cond>, and BX subset. This is not a full
// Thumb CPU and does not model a Nintendo 3DS memory map.
ArmThumbStepResult executeArmThumbFetchedStep(
        std::uint32_t instructionAddress, ArmCpuState& state,
        ArmMemoryBus& memory) noexcept;

// CXI variant: checks executable fetch and every Thumb data transfer.
ArmThumbStepResult executeArmThumbFetchedStep(
        std::uint32_t instructionAddress, ArmCpuState& state,
        ArmMemoryBus& memory, const CxiProcessAccessPolicy& policy) noexcept;

// Experimental step using TCM instruction and data routing.
ArmThumbStepResult executeArmThumbTcmFetchedStep(
        std::uint32_t address, ArmCpuState& state,
        ArmTcmBusReadView& reads, ArmTcmBusWriteView& writes) noexcept;

}  // namespace cyber3ds
