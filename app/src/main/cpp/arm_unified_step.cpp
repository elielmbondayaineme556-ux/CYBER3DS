#include "arm_unified_step.h"

#include "arm_branch.h"
#include "arm_cp15_decoder.h"
#include "arm_condition_state.h"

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
    const DecodedArmCp15Transfer cp15 =
            decodeArmCp15Transfer(word, target);
    if (cp15.status == ArmCp15DecodeStatus::kUnsupportedTarget) {
        return {ArmUnifiedStepKind::kCoprocessorTransfer,
                ArmDecodeStatus::kUnsupportedTarget,
                ArmExecutionStatus::kInvalidInstruction,
                ArmMemoryTransferStatus::kUnsupportedEncoding, 0U, 0U};
    }
    if (cp15.status == ArmCp15DecodeStatus::kDecoded) {
        if (!evaluateArmConditionForState(cp15.condition, state)) {
            return {ArmUnifiedStepKind::kCoprocessorTransfer,
                    ArmDecodeStatus::kDecoded,
                    ArmExecutionStatus::kConditionFailed,
                    ArmMemoryTransferStatus::kUnsupportedEncoding, 0U, 0U};
        }
        // CP15 register semantics are deliberately not guessed. Keep recognized
        // transfers out of data-processing dispatch until the profile-specific
        // register model and privilege exception path are implemented.
        return {ArmUnifiedStepKind::kCoprocessorTransfer,
                ArmDecodeStatus::kDecoded,
                ArmExecutionStatus::kUnsupportedInstruction,
                ArmMemoryTransferStatus::kUnsupportedEncoding, 0U, 0U};
    }

    if ((word & 0x0FFFFFF0U) == 0x012FFF30U) {
        if (target != CpuTarget::kArm9 && target != CpuTarget::kArm11) {
            return {ArmUnifiedStepKind::kBranch,
                    ArmDecodeStatus::kUnsupportedTarget,
                    ArmExecutionStatus::kInvalidInstruction,
                    ArmMemoryTransferStatus::kUnsupportedEncoding,
                    0U, 0U};
        }
        const ArmBranchResult result =
                executeArmA32BranchLinkExchange(state.registers[kArmProgramCounter],
                                                word, target, state);
        const ArmExecutionStatus status =
                result.status == ArmBranchStatus::kExecuted
                ? ArmExecutionStatus::kExecuted
                : ArmExecutionStatus::kInvalidInstruction;
        return {ArmUnifiedStepKind::kBranch,
                result.status == ArmBranchStatus::kExecuted
                        ? ArmDecodeStatus::kDecoded
                        : ArmDecodeStatus::kUnsupportedEncoding,
                status, ArmMemoryTransferStatus::kUnsupportedEncoding,
                0U, result.targetAddress};
    }

    if ((word & 0x0FFFFFF0U) == 0x012FFF10U) {
        if (target != CpuTarget::kArm9 && target != CpuTarget::kArm11) {
            return {ArmUnifiedStepKind::kBranch,
                    ArmDecodeStatus::kUnsupportedTarget,
                    ArmExecutionStatus::kInvalidInstruction,
                    ArmMemoryTransferStatus::kUnsupportedEncoding,
                    0U, 0U};
        }
        const ArmBranchResult result =
                executeArmA32BranchExchange(word, state);
        const ArmExecutionStatus status =
                result.status == ArmBranchStatus::kExecuted
                ? ArmExecutionStatus::kExecuted
                : result.status == ArmBranchStatus::kConditionFailed
                ? ArmExecutionStatus::kConditionFailed
                : ArmExecutionStatus::kInvalidInstruction;
        // The unified step is an execution boundary: commit the branch target
        // to R15 here. The lower-level branch helper only calculates the target
        // so program-step callers can control their own PC advancement.
        if (result.status == ArmBranchStatus::kExecuted)
            state.registers[kArmProgramCounter] = result.targetAddress;
        return {ArmUnifiedStepKind::kBranch,
                result.status == ArmBranchStatus::kInvalidEncoding
                        ? ArmDecodeStatus::kUnsupportedEncoding
                        : ArmDecodeStatus::kDecoded,
                status, ArmMemoryTransferStatus::kUnsupportedEncoding,
                0U, result.targetAddress};
    }

    // BLX immediate uses the unconditional A32 encoding (cond=0xF),
    // so route it before the ordinary B/BL class rejects that condition.
    if ((word & 0xFE000000U) == 0xFA000000U) {
        const ArmInstructionStepResult result =
                executeArmA32Instruction(word, target, state);
        return {ArmUnifiedStepKind::kBranch,
                result.decode_status, result.execution_status,
                ArmMemoryTransferStatus::kUnsupportedEncoding,
                0U, result.value};
    }

    if ((word & 0x0E000000U) == 0x0A000000U) {
        const ArmBranchResult result =
                executeArmA32Branch(state.registers[kArmProgramCounter],
                                    word, target, state);
        const ArmExecutionStatus status =
                result.status == ArmBranchStatus::kExecuted
                ? ArmExecutionStatus::kExecuted
                : result.status == ArmBranchStatus::kConditionFailed
                ? ArmExecutionStatus::kConditionFailed
                : ArmExecutionStatus::kInvalidInstruction;
        // Commit B/BL destinations at the unified execution boundary, while
        // keeping the lower-level branch helper side-effect limited.
        if (result.status == ArmBranchStatus::kExecuted)
            state.registers[kArmProgramCounter] = result.targetAddress;
        return {ArmUnifiedStepKind::kBranch,
                result.status == ArmBranchStatus::kInvalidEncoding
                        ? ArmDecodeStatus::kUnsupportedEncoding
                        : ArmDecodeStatus::kDecoded,
                status, ArmMemoryTransferStatus::kUnsupportedEncoding,
                0U, result.targetAddress};
    }

    // Extra load/store encodings share the data-processing major class.
    if ((word & 0x0E000090U) == 0x00000090U && ((word >> 5U) & 3U) != 0U) {
        const ArmMemoryTransferResult result =
                executeArmA32MemoryTransfer(word, target, state, memory);
        const bool completed = result.status == ArmMemoryTransferStatus::kExecuted ||
                result.status == ArmMemoryTransferStatus::kConditionFailed;
        const ArmDecodeStatus decodeStatus = result.status == ArmMemoryTransferStatus::kUnsupportedTarget
                ? ArmDecodeStatus::kUnsupportedTarget
                : completed ? ArmDecodeStatus::kDecoded : ArmDecodeStatus::kUnsupportedEncoding;
        const ArmExecutionStatus executionStatus = result.status == ArmMemoryTransferStatus::kExecuted
                ? ArmExecutionStatus::kExecuted
                : result.status == ArmMemoryTransferStatus::kConditionFailed
                ? ArmExecutionStatus::kConditionFailed : ArmExecutionStatus::kInvalidInstruction;
        return {ArmUnifiedStepKind::kMemoryTransfer, decodeStatus, executionStatus,
                result.status, result.address, result.value};
    }
    const std::uint32_t instructionClass = (word >> 26U) & 0x03U;
    if (instructionClass == 0x00U) {
        const ArmInstructionStepResult result =
                executeArmA32Instruction(word, target, state);
        return {ArmUnifiedStepKind::kDataProcessing,
                result.decode_status, result.execution_status,
                ArmMemoryTransferStatus::kUnsupportedEncoding, 0U,
                result.value};
    }
    if (instructionClass == 0x01U || (word & 0x0E000000U) == 0x08000000U) {
        const ArmMemoryTransferResult result =
                executeArmA32MemoryTransfer(word, target, state, memory);
        const bool completed =
                result.status == ArmMemoryTransferStatus::kExecuted ||
                result.status == ArmMemoryTransferStatus::kConditionFailed;
        const ArmDecodeStatus decodeStatus =
                result.status == ArmMemoryTransferStatus::kUnsupportedTarget
                ? ArmDecodeStatus::kUnsupportedTarget
                : completed ? ArmDecodeStatus::kDecoded
                            : ArmDecodeStatus::kUnsupportedEncoding;
        const ArmExecutionStatus executionStatus =
                result.status == ArmMemoryTransferStatus::kExecuted
                ? ArmExecutionStatus::kExecuted
                : result.status == ArmMemoryTransferStatus::kConditionFailed
                ? ArmExecutionStatus::kConditionFailed
                : ArmExecutionStatus::kInvalidInstruction;
        return {ArmUnifiedStepKind::kMemoryTransfer,
                decodeStatus, executionStatus,
                result.status, result.address, result.value};
    }
    return unsupported();
}

}  // namespace cyber3ds
