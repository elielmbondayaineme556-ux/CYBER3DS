#pragma once

#include "arm_instruction_step.h"
#include "arm_memory_transfer.h"

#include <cstdint>

namespace cyber3ds {

enum class ArmUnifiedStepKind : std::uint8_t {
    kDataProcessing = 0,
    kMemoryTransfer = 1,
    kUnsupportedClass = 2
};

struct ArmUnifiedStepResult {
    ArmUnifiedStepKind kind;
    ArmDecodeStatus decodeStatus;
    ArmExecutionStatus executionStatus;
    ArmMemoryTransferStatus memoryStatus;
    std::uint32_t address;
    std::uint32_t value;
};

// Dispatches exactly one supported A32 data-processing or immediate word
// LDR/STR operation. No fetch loop, MMU, exceptions, or game emulation.
ArmUnifiedStepResult executeArmA32UnifiedStep(
        std::uint32_t instructionWord, CpuTarget target,
        ArmCpuState& state, ArmMemoryBus& memory) noexcept;

}  // namespace cyber3ds
