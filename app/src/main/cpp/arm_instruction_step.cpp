#include "arm_instruction_step.h"

#include "arm_decoder.h"
#include "arm_condition_state.h"

namespace cyber3ds {

ArmInstructionStepResult executeArmA32Instruction(
        std::uint32_t instruction_word,
        CpuTarget target,
        ArmCpuState& state) noexcept {
    // B/BL immediate: R15 holds the address of the current instruction here.
    // This is a single-step interface, not a fetch loop.
    if ((instruction_word & 0x0E000000U) == 0x0A000000U &&
        (target == CpuTarget::kArm9 || target == CpuTarget::kArm11) &&
        (instruction_word >> 28U) != 0x0FU) {
        if (readArmInstructionSetState(state) != ArmInstructionSetState::kA32)
            return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
        const auto condition = static_cast<std::uint8_t>(instruction_word >> 28U);
        if (!evaluateArmConditionForState(condition, state))
            return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kConditionFailed, 0U};
        const std::uint32_t pc = state.registers[kArmProgramCounter];
        std::uint32_t offset = (instruction_word & 0x00FFFFFFU) << 2U;
        if ((offset & 0x02000000U) != 0U) offset |= 0xFC000000U;
        const std::uint32_t destination = pc + 8U + offset;
        if ((instruction_word & 0x01000000U) != 0U) state.registers[14] = pc + 4U;
        state.registers[kArmProgramCounter] = destination;
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kExecuted, destination};
    }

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
