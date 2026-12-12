#include "arm_instruction_step.h"

#include "arm_decoder.h"

namespace cyber3ds {

ArmInstructionStepResult executeArmA32Instruction(
        std::uint32_t instruction_word,
        CpuTarget target,
        ArmCpuState& state) noexcept {
    const DecodedArmInstruction decoded = decodeArmA32(instruction_word, target);
    if (decoded.status != ArmDecodeStatus::kDecoded) {
        return {
            decoded.status,
            ArmExecutionStatus::kInvalidInstruction,
            0U
        };
    }

    const ArmExecutionResult executed = executeArmDataProcessing(decoded, state);
    return {decoded.status, executed.status, executed.value};
}

}  // namespace cyber3ds
