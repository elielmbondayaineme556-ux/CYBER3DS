#pragma once

#include "arm_unified_step.h"

#include <cstdint>

namespace cyber3ds {

enum class ArmInstructionFetchStatus : std::uint8_t {
    kReady = 0,
    kUnalignedAddress = 1,
    kMemoryOutOfRange = 2,
    kExecuteDenied = 3
};

struct ArmFetchedStepResult {
    ArmInstructionFetchStatus fetchStatus;
    std::uint32_t instructionAddress;
    std::uint32_t instructionWord;
    ArmUnifiedStepResult step;
};

// Fetches one aligned A32 word from the caller-provided bounded memory view,
// then dispatches it. Does not change PC or implement a fetch loop/MMU.
ArmFetchedStepResult executeArmA32FetchedStep(
        std::uint32_t instructionAddress, CpuTarget target,
        ArmCpuState& state, ArmMemoryBus& memory) noexcept;

}  // namespace cyber3ds
