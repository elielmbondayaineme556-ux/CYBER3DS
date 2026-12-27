#include "arm_thumb_fetch.h"

namespace cyber3ds {

ArmThumbFetchedInstruction fetchArmThumbInstruction(
        std::uint32_t instructionAddress, const ArmCpuState& state,
        const ArmMemoryBus& memory) noexcept {
    if (readArmInstructionSetState(state) != ArmInstructionSetState::kThumb) {
        return {ArmThumbFetchStatus::kWrongInstructionSetState,
                instructionAddress, 0U};
    }

    if ((instructionAddress & 0x01U) != 0U) {
        return {ArmThumbFetchStatus::kUnalignedAddress,
                instructionAddress, 0U};
    }

    std::uint16_t instructionHalfword = 0U;
    if (!memory.fetch16(instructionAddress, instructionHalfword)) {
        return {ArmThumbFetchStatus::kMemoryOutOfRange,
                instructionAddress, 0U};
    }

    return {ArmThumbFetchStatus::kReady, instructionAddress,
            instructionHalfword};
}

ArmThumbFetchedInstruction fetchArmThumbInstruction(
        std::uint32_t instructionAddress, const ArmCpuState& state,
        const ArmMemoryBus& memory,
        const CxiProcessAccessPolicy& policy) noexcept {
    if (readArmInstructionSetState(state) != ArmInstructionSetState::kThumb)
        return {ArmThumbFetchStatus::kWrongInstructionSetState, instructionAddress, 0U};
    if ((instructionAddress & 1U) != 0U)
        return {ArmThumbFetchStatus::kUnalignedAddress, instructionAddress, 0U};
    if (!policy.allows(instructionAddress, sizeof(std::uint16_t),
                       CxiGuestAccess::kExecute))
        return {ArmThumbFetchStatus::kAccessDenied, instructionAddress, 0U};
    std::uint16_t halfword = 0U;
    if (!memory.fetch16(instructionAddress, halfword))
        return {ArmThumbFetchStatus::kMemoryOutOfRange, instructionAddress, 0U};
    return {ArmThumbFetchStatus::kReady, instructionAddress, halfword};
}

ArmThumbFetchedInstruction fetchArmThumbTcmInstruction(
        std::uint32_t instructionAddress, const ArmCpuState& state,
        const ArmTcmBusReadView& memory) noexcept {
    if (readArmInstructionSetState(state) != ArmInstructionSetState::kThumb)
        return {ArmThumbFetchStatus::kWrongInstructionSetState, instructionAddress, 0U};
    if ((instructionAddress & 1U) != 0U)
        return {ArmThumbFetchStatus::kUnalignedAddress, instructionAddress, 0U};
    std::uint16_t halfword = 0U;
    if (!memory.fetchThumb(instructionAddress, halfword))
        return {ArmThumbFetchStatus::kMemoryOutOfRange, instructionAddress, 0U};
    return {ArmThumbFetchStatus::kReady, instructionAddress, halfword};
}

}  // namespace cyber3ds
