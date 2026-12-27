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

    std::uint32_t instructionWord = 0U;
    if (!memory.fetch32(instructionAddress, instructionWord)) {
        return {ArmInstructionFetchStatus::kMemoryOutOfRange,
                instructionAddress, 0U, emptyStep()};
    }

    return {ArmInstructionFetchStatus::kReady, instructionAddress,
            instructionWord,
            executeArmA32UnifiedStep(instructionWord, target, state, memory)};
}

ArmFetchedStepResult executeArmA32FetchedStep(
        std::uint32_t instructionAddress, CpuTarget target,
        ArmCpuState& state, ArmMemoryBus& memory,
        const CxiProcessAccessPolicy& policy) noexcept {
    if ((instructionAddress & 0x03U) != 0U) {
        return {ArmInstructionFetchStatus::kUnalignedAddress,
                instructionAddress, 0U, emptyStep()};
    }
    if (!policy.allows(instructionAddress, sizeof(std::uint32_t),
                       CxiGuestAccess::kExecute)) {
        return {ArmInstructionFetchStatus::kAccessDenied,
                instructionAddress, 0U, emptyStep()};
    }
    std::uint32_t instructionWord = 0U;
    if (!memory.fetch32(instructionAddress, instructionWord)) {
        return {ArmInstructionFetchStatus::kMemoryOutOfRange,
                instructionAddress, 0U, emptyStep()};
    }
    return {ArmInstructionFetchStatus::kReady, instructionAddress,
            instructionWord,
            executeArmA32UnifiedStep(instructionWord, target, state, memory, policy)};
}

ArmFetchedStepResult executeArmA32TcmFetchedStep(
        std::uint32_t instructionAddress, CpuTarget target,
        ArmCpuState& state, ArmMemoryBus& memory,
        const ArmTcmBusReadView& fetchView) noexcept {
    if ((instructionAddress & 3U) != 0U) {
        return {ArmInstructionFetchStatus::kUnalignedAddress,
                instructionAddress, 0U, emptyStep()};
    }
    std::uint32_t instructionWord = 0U;
    if (!fetchView.fetchA32(instructionAddress, instructionWord)) {
        return {ArmInstructionFetchStatus::kMemoryOutOfRange,
                instructionAddress, 0U, emptyStep()};
    }
    return {ArmInstructionFetchStatus::kReady, instructionAddress,
            instructionWord,
            executeArmA32UnifiedStep(instructionWord, target, state, memory)};
}

}  // namespace cyber3ds
