#pragma once

#include "arm_instruction_fetch.h"

#include <cstdint>

namespace cyber3ds {

enum class ArmProgramStepStatus : std::uint8_t {
    kExecuted = 0,
    kConditionFailed = 1,
    kFetchUnaligned = 2,
    kFetchOutOfRange = 3,
    kProgramCounterOverflow = 4,
    kUnsupportedInstruction = 5,
    kDataAbort = 6
};

struct ArmProgramStepResult {
    ArmProgramStepStatus status;
    std::uint32_t pcBefore;
    std::uint32_t pcAfter;
    ArmFetchedStepResult fetched;
};

// Bounded Thumb-1 step: MOV immediate, ADD/SUB immediate, and unconditional B.
// Fetches a halfword and advances PC by two on success.
ArmProgramStepStatus executeArmThumbProgramStep(
        CpuTarget target, ArmCpuState& state, ArmMemoryBus& memory) noexcept;

// Executes at most one supported A32 instruction at the current PC.
// Advances PC sequentially by four, or uses the validated branch/BX target.
// A failed condition advances sequentially; rejected instructions leave PC unchanged.
// This is not a continuous CPU loop, full MMU, or game emulator.
ArmProgramStepResult executeArmA32ProgramStep(
        CpuTarget target, ArmCpuState& state, ArmMemoryBus& memory) noexcept;

ArmProgramStepResult executeArmA32ProgramStep(
        CpuTarget target, ArmCpuState& state, ArmMemoryBus& memory,
        const CxiProcessAccessPolicy& policy) noexcept;

}  // namespace cyber3ds
