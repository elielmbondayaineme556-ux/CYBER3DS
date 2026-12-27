#pragma once

#include "arm_instruction_step.h"
#include "arm_memory_transfer.h"

#include <cstdint>

namespace cyber3ds {

enum class ArmUnifiedStepKind : std::uint8_t {
    kDataProcessing = 0,
    kMemoryTransfer = 1,
    kBranch = 2,
    kCoprocessorTransfer = 3,
    kUnsupportedClass = 4
};

struct ArmUnifiedStepResult {
    ArmUnifiedStepKind kind;
    ArmDecodeStatus decodeStatus;
    ArmExecutionStatus executionStatus;
    ArmMemoryTransferStatus memoryStatus;
    std::uint32_t address;
    std::uint32_t value;
};

// Dispatches one supported A32 data-processing, immediate word LDR/STR,
// or immediate B/BL operation. No fetch loop, MMU, or game emulation.
ArmUnifiedStepResult executeArmA32UnifiedStep(
        std::uint32_t instructionWord, CpuTarget target,
        ArmCpuState& state, ArmMemoryBus& memory) noexcept;

// CXI policy-enforced variant; all decoded A32 memory transfers use policy.
ArmUnifiedStepResult executeArmA32UnifiedStep(
        std::uint32_t instructionWord, CpuTarget target,
        ArmCpuState& state, ArmMemoryBus& memory,
        const CxiProcessAccessPolicy& policy) noexcept;

}  // namespace cyber3ds
