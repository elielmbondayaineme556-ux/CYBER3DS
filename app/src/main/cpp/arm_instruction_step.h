#pragma once

#include "arm_data_processing.h"

#include <cstdint>

namespace cyber3ds {

struct ArmInstructionStepResult {
    ArmDecodeStatus decode_status;
    ArmExecutionStatus execution_status;
    std::uint32_t value;
};

// Decodes and executes exactly one supported A32 data-processing instruction.
// This is not a fetch loop, full CPU, or game emulator.
ArmInstructionStepResult executeArmA32Instruction(
        std::uint32_t instruction_word,
        CpuTarget target,
        ArmCpuState& state) noexcept;

}  // namespace cyber3ds
