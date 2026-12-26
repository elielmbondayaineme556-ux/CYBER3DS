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
    const std::int64_t signedImmediate =
            (immediate & 0x00800000U) != 0U
            ? static_cast<std::int64_t>(immediate) - 0x01000000LL
            : static_cast<std::int64_t>(immediate);
    const std::int64_t offset = signedImmediate * 4LL;
    const std::int64_t targetAddress =
            static_cast<std::int64_t>(instructionAddress) + 8LL + offset;
    if (targetAddress < 0LL || targetAddress > 0xFFFFFFFFLL ||
        (targetAddress & 0x03LL) != 0LL)
        return {ArmBranchStatus::kAddressOutOfRange, 0U};

    const bool link = ((word >> 24U) & 1U) != 0U;
    if (link) {
        if (instructionAddress > 0xFFFFFFFBU)
            return {ArmBranchStatus::kLinkAddressOutOfRange, 0U};
        if (!writeArmRegister(state, 14U, instructionAddress + 4U))
            return {ArmBranchStatus::kLinkAddressOutOfRange, 0U};
    }

    return {ArmBranchStatus::kExecuted,
            static_cast<std::uint32_t>(targetAddress)};
}

ArmBranchResult executeArmA32BranchExchange(
        std::uint32_t word, ArmCpuState& state) noexcept {
    if ((word & 0x0FFFFFF0U) != 0x012FFF10U)
        return {ArmBranchStatus::kInvalidEncoding, 0U};

    const std::uint8_t condition =
            static_cast<std::uint8_t>((word >> 28U) & 0x0FU);
    if (condition == 0x0FU)
        return {ArmBranchStatus::kInvalidCondition, 0U};
    if (!evaluateArmConditionForState(condition, state))
        return {ArmBranchStatus::kConditionFailed, 0U};

    const unsigned rm = word & 0x0FU;
    const std::uint32_t pc = state.registers[kArmProgramCounter];
    if (rm == kArmProgramCounter && pc > 0xFFFFFFF7U)
        return {ArmBranchStatus::kAddressOutOfRange, 0U};

    // Reading R15 in A32 observes the instruction address plus eight bytes.
    const std::uint32_t target = rm == kArmProgramCounter
            ? pc + 8U : state.registers[rm];
    const bool targetThumb = (target & 1U) != 0U;
    const std::uint32_t alignedTarget = targetThumb
            ? (target & ~1U) : (target & ~3U);

    state.registers[kArmProgramCounter] = alignedTarget;
    writeArmInstructionSetState(state, targetThumb
            ? ArmInstructionSetState::kThumb : ArmInstructionSetState::kA32);
    return {ArmBranchStatus::kExecuted, alignedTarget};
}


ArmBranchResult executeArmA32BranchLinkExchange(
        std::uint32_t instructionAddress, std::uint32_t word,
        CpuTarget target, ArmCpuState& state) noexcept {
    if (target != CpuTarget::kArm9 && target != CpuTarget::kArm11)
        return {ArmBranchStatus::kUnsupportedTarget, 0U};
    if ((word & 0x0FFFFFF0U) != 0x012FFF30U)
        return {ArmBranchStatus::kInvalidEncoding, 0U};
    const auto condition = static_cast<std::uint8_t>(word >> 28U);
    if (condition == 0x0FU)
        return {ArmBranchStatus::kInvalidCondition, 0U};
    if (!evaluateArmConditionForState(condition, state))
        return {ArmBranchStatus::kConditionFailed, 0U};
    if (instructionAddress > 0xFFFFFFFBU)
        return {ArmBranchStatus::kLinkAddressOutOfRange, 0U};

    const unsigned rm = word & 0x0FU;
    // R15 is architecturally unpredictable as BLX register operand.
    if (rm == kArmProgramCounter)
        return {ArmBranchStatus::kInvalidEncoding, 0U};
    const std::uint32_t targetValue = state.registers[rm];
    const bool targetThumb = (targetValue & 1U) != 0U;
    const std::uint32_t alignedTarget = targetThumb
            ? (targetValue & ~1U) : (targetValue & ~3U);
    // A32 BLX returns to A32 regardless of the destination instruction set.
    const std::uint32_t linkAddress = instructionAddress + 4U;
    if (!writeArmRegister(state, 14U, linkAddress))
        return {ArmBranchStatus::kLinkAddressOutOfRange, 0U};
    state.registers[kArmProgramCounter] = alignedTarget;
    writeArmInstructionSetState(state, targetThumb
            ? ArmInstructionSetState::kThumb : ArmInstructionSetState::kA32);
    return {ArmBranchStatus::kExecuted, alignedTarget};
}

}  // namespace cyber3ds
