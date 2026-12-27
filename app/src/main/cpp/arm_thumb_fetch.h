#pragma once

#include "arm_cpu_state.h"
#include "cxi_process_access_policy.h"
#include "arm_memory_bus.h"
#include "arm_tcm_bus_view.h"

#include <cstdint>

namespace cyber3ds {

enum class ArmThumbFetchStatus : std::uint8_t {
    kReady = 0,
    kWrongInstructionSetState = 1,
    kUnalignedAddress = 2,
    kMemoryOutOfRange = 3,
    kAccessDenied = 4
};

struct ArmThumbFetchedInstruction {
    ArmThumbFetchStatus status;
    std::uint32_t instructionAddress;
    std::uint16_t instructionHalfword;
};

// Reads exactly one 16-bit Thumb instruction from a bounded test-memory view.
// Requires CPSR.T=1 and a halfword-aligned address. Does not decode or execute it.
ArmThumbFetchedInstruction fetchArmThumbInstruction(
        std::uint32_t instructionAddress, const ArmCpuState& state,
        const ArmMemoryBus& memory) noexcept;

// Policy-aware CXI fetch: rejects addresses outside executable regions.
ArmThumbFetchedInstruction fetchArmThumbInstruction(
        std::uint32_t instructionAddress, const ArmCpuState& state,
        const ArmMemoryBus& memory,
        const CxiProcessAccessPolicy& policy) noexcept;

// Experimental TCM instruction fetch; does not change data accesses or CPU state.
ArmThumbFetchedInstruction fetchArmThumbTcmInstruction(
        std::uint32_t instructionAddress, const ArmCpuState& state,
        const ArmTcmBusReadView& memory) noexcept;

}  // namespace cyber3ds
