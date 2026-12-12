#pragma once

#include "arm_cpu_state.h"
#include "arm_decoder.h"

#include <cstdint>

namespace cyber3ds {

enum class ArmExecutionStatus : std::uint8_t {
    kExecuted = 0,
    kConditionFailed = 1,
    kInvalidInstruction = 2,
    kUnsupportedInstruction = 3
};

struct ArmExecutionResult {
    ArmExecutionStatus status;
    std::uint32_t value;
};

// Executes only the decoded, supported A32 data-processing subset.
// PC operands/destinations and shifted register operands are deliberately rejected.
ArmExecutionResult executeArmDataProcessing(
        const DecodedArmInstruction& instruction,
        ArmCpuState& state) noexcept;

}  // namespace cyber3ds
