#include "arm_instruction_fetch.h"

namespace cyber3ds {
namespace {

ArmUnifiedStepResult emptyStep() noexcept {
    return {ArmUnifiedStepKind::kUnsupportedClass,
            ArmDecodeStatus::kUnsupportedEncoding,
            ArmExecutionStatus::kInvalidInstruction,
            ArmMemoryTransferStatus::kUnsupportedEncoding, 0U, 0U};
}

}  // namespace

ArmFetchedStepResult executeArmA32FetchedStep(
        std::uint32_t instructionAddress, CpuTarget target,
        ArmCpuState& state, ArmMemoryBus& memory) noexcept {
    if ((instructionAddress & 0x03U) != 0U) {
        return {ArmInstructionFetchStatus::kUnalignedAddress,
                instructionAddress, 0U, emptyStep()};
    }

    if (!memory.hasFetchBacking(instructionAddress, 4U)) {
        return {ArmInstructionFetchStatus::kMemoryOutOfRange,
                instructionAddress, 0U, emptyStep()};
    }

    // Only the ARM9 target uses this optional protection policy.
    if (target == CpuTarget::kArm9 && !memory.canExecute(instructionAddress, 4U)) {
        return {ArmInstructionFetchStatus::kExecuteDenied,
                instructionAddress, 0U, emptyStep()};
    }

    std::uint32_t instructionWord = 0U;
    if (!memory.read32(instructionAddress, instructionWord)) {
        return {ArmInstructionFetchStatus::kMemoryOutOfRange,
                instructionAddress, 0U, emptyStep()};
    }

    return {ArmInstructionFetchStatus::kReady, instructionAddress,
            instructionWord,
            executeArmA32UnifiedStep(instructionWord, target, state, memory)};
}

}  // namespace cyber3ds
