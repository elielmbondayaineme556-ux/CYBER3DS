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

// Supports only immediate A32 B/BL instructions. The caller supplies the
// instruction address; this function never changes PC or runs a loop.
ArmBranchResult executeArmA32Branch(
        std::uint32_t instructionAddress, std::uint32_t instructionWord,
        CpuTarget target, ArmCpuState& state) noexcept;

}  // namespace cyber3ds
