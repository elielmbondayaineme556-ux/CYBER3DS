#include "arm_branch.h"

#include "arm_condition_state.h"

#include <cstdint>

namespace cyber3ds {

ArmBranchResult executeArmA32Branch(
        std::uint32_t instructionAddress, std::uint32_t word,
        CpuTarget target, ArmCpuState& state) noexcept {
    if (target != CpuTarget::kArm9 && target != CpuTarget::kArm11)
        return {ArmBranchStatus::kUnsupportedTarget, 0U};

    if ((word & 0x0E000000U) != 0x0A000000U)
        return {ArmBranchStatus::kInvalidEncoding, 0U};

    const std::uint8_t condition =
            static_cast<std::uint8_t>((word >> 28U) & 0x0FU);
    if (condition == 0x0FU)
        return {ArmBranchStatus::kInvalidCondition, 0U};

    if (!evaluateArmConditionForState(condition, state))
        return {ArmBranchStatus::kConditionFailed, 0U};

    const std::uint32_t immediate = word & 0x00FFFFFFU;
    const std::int32_t signedImmediate =
            (immediate & 0x00800000U) != 0U
            ? static_cast<std::int32_t>(immediate | 0xFF000000U)
            : static_cast<std::int32_t>(immediate);
    const std::int64_t offset =
            static_cast<std::int64_t>(signedImmediate) * 4LL;
    const std::int64_t target =
            static_cast<std::int64_t>(instructionAddress) + 8LL + offset;
    if (target < 0LL || target > 0xFFFFFFFFLL ||
        (target & 0x03LL) != 0LL)
        return {ArmBranchStatus::kAddressOutOfRange, 0U};

    const bool link = ((word >> 24U) & 1U) != 0U;
    if (link) {
        if (instructionAddress > 0xFFFFFFFBU)
            return {ArmBranchStatus::kLinkAddressOutOfRange, 0U};
        if (!writeArmRegister(state, 14U, instructionAddress + 4U))
            return {ArmBranchStatus::kLinkAddressOutOfRange, 0U};
    }

    return {ArmBranchStatus::kExecuted,
            static_cast<std::uint32_t>(target)};
}

}  // namespace cyber3ds
