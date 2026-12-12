#include "arm_unified_step.h"

namespace cyber3ds {
namespace {
ArmUnifiedStepResult unsupported() noexcept {
    return {ArmUnifiedStepKind::kUnsupportedClass,
            ArmDecodeStatus::kUnsupportedEncoding,
            ArmExecutionStatus::kInvalidInstruction,
            ArmMemoryTransferStatus::kUnsupportedEncoding, 0U, 0U};
}
}

ArmUnifiedStepResult executeArmA32UnifiedStep(
        std::uint32_t word, CpuTarget target, ArmCpuState& state,
        ArmMemoryBus& memory) noexcept {
    const std::uint32_t instructionClass = (word >> 26U) & 0x03U;
    if (instructionClass == 0x00U) {
        const ArmInstructionStepResult result =
                executeArmA32Instruction(word, target, state);
        return {ArmUnifiedStepKind::kDataProcessing,
                result.decode_status, result.execution_status,
                ArmMemoryTransferStatus::kUnsupportedEncoding, 0U,
                result.value};
    }
    if (instructionClass == 0x01U) {
        const ArmMemoryTransferResult result =
                executeArmA32MemoryTransfer(word, target, state, memory);
        return {ArmUnifiedStepKind::kMemoryTransfer,
                ArmDecodeStatus::kUnsupportedEncoding,
                ArmExecutionStatus::kInvalidInstruction,
                result.status, result.address, result.value};
    }
    return unsupported();
}

}  // namespace cyber3ds
