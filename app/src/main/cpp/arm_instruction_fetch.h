#pragma once

#include "arm_unified_step.h"
#include "cxi_process_access_policy.h"
#include "arm_tcm_bus_view.h"

#include <cstdint>

namespace cyber3ds {

enum class ArmInstructionFetchStatus : std::uint8_t {
    kReady = 0,
    kUnalignedAddress = 1,
    kMemoryOutOfRange = 2,
    kAccessDenied = 3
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

// Policy-aware CXI fetch: rejects addresses outside executable regions.
ArmFetchedStepResult executeArmA32FetchedStep(
        std::uint32_t instructionAddress, CpuTarget target,
        ArmCpuState& state, ArmMemoryBus& memory,
        const CxiProcessAccessPolicy& policy) noexcept;

// Experimental fetch-only TCM path. Data transfers during execution still
// use the ordinary bus; this is not a complete TCM CPU integration.
ArmFetchedStepResult executeArmA32TcmFetchedStep(
        std::uint32_t instructionAddress, CpuTarget target,
        ArmCpuState& state, ArmMemoryBus& memory,
        const ArmTcmBusReadView& fetchView) noexcept;

}  // namespace cyber3ds
