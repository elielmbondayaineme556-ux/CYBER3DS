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

    if (!memory.hasFetchBacking(instructionAddress, 2U)) {
        return {ArmThumbFetchStatus::kMemoryOutOfRange,
                instructionAddress, 0U};
    }

    // The optional bus policy is enabled only by an ARM9 caller.
    if (!memory.canExecute(instructionAddress, 2U)) {
        return {ArmThumbFetchStatus::kExecuteDenied,
                instructionAddress, 0U};
    }

    std::uint16_t instructionHalfword = 0U;
    if (!memory.read16(instructionAddress, instructionHalfword)) {
        return {ArmThumbFetchStatus::kMemoryOutOfRange,
                instructionAddress, 0U};
    }

    return {ArmThumbFetchStatus::kReady, instructionAddress,
            instructionHalfword};
}

}  // namespace cyber3ds
