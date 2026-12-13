#include "arm_program_step.h"

namespace cyber3ds {
namespace {

ArmFetchedStepResult emptyFetch(std::uint32_t address) noexcept {
    return {ArmInstructionFetchStatus::kMemoryOutOfRange, address, 0U,
            {ArmUnifiedStepKind::kUnsupportedClass,
             ArmDecodeStatus::kUnsupportedEncoding,
             ArmExecutionStatus::kInvalidInstruction,
             ArmMemoryTransferStatus::kUnsupportedEncoding, 0U, 0U}};
}

bool instructionCompleted(const ArmFetchedStepResult& fetched,
                          bool& conditionFailed) noexcept {
    conditionFailed = false;
    if (fetched.step.kind == ArmUnifiedStepKind::kDataProcessing ||
        fetched.step.kind == ArmUnifiedStepKind::kBranch) {
        if (fetched.step.executionStatus == ArmExecutionStatus::kExecuted)
            return true;
        if (fetched.step.executionStatus == ArmExecutionStatus::kConditionFailed) {
            conditionFailed = true;
            return true;
        }
        return false;
    }
    if (fetched.step.kind == ArmUnifiedStepKind::kMemoryTransfer) {
        if (fetched.step.memoryStatus == ArmMemoryTransferStatus::kExecuted)
            return true;
        if (fetched.step.memoryStatus == ArmMemoryTransferStatus::kConditionFailed) {
            conditionFailed = true;
            return true;
        }
    }
    return false;
}

}  // namespace

ArmProgramStepResult executeArmA32ProgramStep(
        CpuTarget target, ArmCpuState& state, ArmMemoryBus& memory) noexcept {
    std::uint32_t pc = 0U;
    if (!readArmRegister(state, kArmProgramCounter, pc)) {
        const auto fetched = emptyFetch(0U);
        return {ArmProgramStepStatus::kUnsupportedInstruction, 0U, 0U, fetched};
    }

    if ((pc & 0x03U) != 0U) {
        const auto fetched = emptyFetch(pc);
        return {ArmProgramStepStatus::kFetchUnaligned, pc, pc, fetched};
    }

    if (pc > 0xFFFFFFFBU) {
        const auto fetched = emptyFetch(pc);
        return {ArmProgramStepStatus::kProgramCounterOverflow, pc, pc, fetched};
    }

    const ArmFetchedStepResult fetched =
            executeArmA32FetchedStep(pc, target, state, memory);
    if (fetched.fetchStatus == ArmInstructionFetchStatus::kUnalignedAddress)
        return {ArmProgramStepStatus::kFetchUnaligned, pc, pc, fetched};
    if (fetched.fetchStatus == ArmInstructionFetchStatus::kMemoryOutOfRange)
        return {ArmProgramStepStatus::kFetchOutOfRange, pc, pc, fetched};

    bool conditionFailed = false;
    if (!instructionCompleted(fetched, conditionFailed))
        return {ArmProgramStepStatus::kUnsupportedInstruction, pc, pc, fetched};

    const std::uint32_t nextPc =
            fetched.step.kind == ArmUnifiedStepKind::kBranch && !conditionFailed
            ? fetched.step.value : pc + 4U;
    if (!writeArmRegister(state, kArmProgramCounter, nextPc))
        return {ArmProgramStepStatus::kUnsupportedInstruction, pc, pc, fetched};

    return {conditionFailed ? ArmProgramStepStatus::kConditionFailed
                            : ArmProgramStepStatus::kExecuted,
            pc, nextPc, fetched};
}

}  // namespace cyber3ds
