#pragma once

#include "arm_cp15_decoder.h"
#include "arm_cp15_state.h"
#include "arm_cpu_state.h"

namespace cyber3ds {

enum class ArmCp15ExecutionStatus : std::uint8_t {
    kExecuted = 0,
    kConditionFailed = 1,
    kPrivilegeViolation = 2,
    kUnsupportedRegister = 3,
    kUnsupportedDirection = 4,
    kUnconfiguredIdentity = 5,
    kInvalidTransfer = 6,
};

struct ArmCp15ExecutionResult {
    ArmCp15ExecutionStatus status;
    std::uint32_t value;
};

// Configure only the read-only processor ID register. The caller must supply
// the exact implementation ID; this function does not guess silicon revisions.
void configureArmCp15Identity(ArmCp15State& cp15, CpuTarget target,
                              std::uint32_t idCode) noexcept;

// Executes the narrow, documented CP15 ID-code read path. All other CP15
// operations remain explicitly unsupported until their target semantics exist.
ArmCp15ExecutionResult executeArmCp15Transfer(
        const DecodedArmCp15Transfer& transfer, CpuTarget target,
        ArmCpuState& cpu, const ArmCp15State& cp15) noexcept;

} // namespace cyber3ds
