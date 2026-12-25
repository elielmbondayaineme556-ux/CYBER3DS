#pragma once

#include "arm_cpu_state.h"
#include "cpu_module.h"

#include <cstdint>

namespace cyber3ds {

enum class ArmBranchStatus : std::uint8_t {
    kExecuted = 0,
    kConditionFailed = 1,
    kUnsupportedTarget = 2,
    kInvalidEncoding = 3,
    kInvalidCondition = 4,
    kAddressOutOfRange = 5,
    kLinkAddressOutOfRange = 6
};

struct ArmBranchResult {
    ArmBranchStatus status;
    std::uint32_t targetAddress;
};

// Supports immediate A32 B/BL instructions. The caller supplies the
// instruction address; this function never changes PC or runs a loop.
ArmBranchResult executeArmA32Branch(
        std::uint32_t instructionAddress, std::uint32_t instructionWord,
        CpuTarget target, ArmCpuState& state) noexcept;

// Supports A32 BX Rm and switches CPSR.T from the target address bit 0.
// The current PC register contains the address of the BX instruction.
ArmBranchResult executeArmA32BranchExchange(
        std::uint32_t instructionWord, ArmCpuState& state) noexcept;

// Supports A32 BLX Rm on ARMv5T+ targets, saving a Thumb-return address.
ArmBranchResult executeArmA32BranchLinkExchange(
        std::uint32_t instructionAddress, std::uint32_t instructionWord,
        CpuTarget target, ArmCpuState& state) noexcept;

}  // namespace cyber3ds
