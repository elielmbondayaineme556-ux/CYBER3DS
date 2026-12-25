#include "arm_instruction_step.h"

#include "arm_decoder.h"
#include "arm_alu.h"
#include "arm_condition_state.h"

namespace cyber3ds {

ArmInstructionStepResult executeArmA32Instruction(
        std::uint32_t instruction_word,
        CpuTarget target,
        ArmCpuState& state) noexcept {
    // BLX immediate (A32, ARMv5+): unconditional branch to Thumb.
    // R15 holds the current instruction address, not the pipelined PC.
    if ((instruction_word & 0xFE000000U) == 0xFA000000U &&
        (target == CpuTarget::kArm9 || target == CpuTarget::kArm11)) {
        if (readArmInstructionSetState(state) != ArmInstructionSetState::kA32)
            return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
        const std::uint32_t pc = state.registers[kArmProgramCounter];
        std::uint32_t offset = ((instruction_word & 0x00FFFFFFU) << 2U) |
                               ((instruction_word >> 23U) & 2U);
        if ((offset & 0x02000000U) != 0U) offset |= 0xFC000000U;
        const std::uint32_t destination = pc + 8U + offset;
        state.registers[14] = pc + 4U;
        writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);
        state.registers[kArmProgramCounter] = destination;
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kExecuted, destination};
    }

    // BLX Rm (ARMv5+): read the target before updating LR, including Rm == LR.
    if ((instruction_word & 0x0FFFFFF0U) == 0x012FFF30U &&
        (target == CpuTarget::kArm9 || target == CpuTarget::kArm11) &&
        (instruction_word >> 28U) != 0x0FU) {
        const auto rm = static_cast<std::uint8_t>(instruction_word & 0x0FU);
        if (readArmInstructionSetState(state) != ArmInstructionSetState::kA32 ||
            rm == kArmProgramCounter)
            return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
        const auto condition = static_cast<std::uint8_t>(instruction_word >> 28U);
        if (!evaluateArmConditionForState(condition, state))
            return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kConditionFailed, 0U};
        const std::uint32_t address = state.registers[rm];
        const bool thumb = (address & 1U) != 0U;
        if (!thumb && (address & 2U) != 0U)
            return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
        const std::uint32_t destination = address & (thumb ? ~1U : ~3U);
        state.registers[14] = state.registers[kArmProgramCounter] + 4U;
        writeArmInstructionSetState(state, thumb ? ArmInstructionSetState::kThumb : ArmInstructionSetState::kA32);
        state.registers[kArmProgramCounter] = destination;
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kExecuted, destination};
    }

    // BX Rm: exchange instruction set using bit 0 of the target.
    if ((instruction_word & 0x0FFFFFF0U) == 0x012FFF10U &&
        (target == CpuTarget::kArm9 || target == CpuTarget::kArm11) &&
        (instruction_word >> 28U) != 0x0FU) {
        const auto rm = static_cast<std::uint8_t>(instruction_word & 0x0FU);
        if (readArmInstructionSetState(state) != ArmInstructionSetState::kA32 ||
            rm == kArmProgramCounter)
            return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
        const auto condition = static_cast<std::uint8_t>(instruction_word >> 28U);
        if (!evaluateArmConditionForState(condition, state))
            return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kConditionFailed, 0U};
        const std::uint32_t address = state.registers[rm];
        const bool thumb = (address & 1U) != 0U;
        // ARM-state targets with bit 1 set are not supported here.
        if (!thumb && (address & 2U) != 0U)
            return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
        const std::uint32_t destination = address & (thumb ? ~1U : ~3U);
        writeArmInstructionSetState(state, thumb ? ArmInstructionSetState::kThumb : ArmInstructionSetState::kA32);
        state.registers[kArmProgramCounter] = destination;
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kExecuted, destination};
    }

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

// Thumb-1 unconditional B (16-bit encoding). R15 is the current address.
ArmInstructionStepResult executeArmThumbBranch(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state) noexcept {
    if (target != CpuTarget::kArm9 && target != CpuTarget::kArm11)
        return {ArmDecodeStatus::kUnsupportedTarget, ArmExecutionStatus::kInvalidInstruction, 0U};
    if ((instruction & 0xF800U) != 0xE000U)
        return {ArmDecodeStatus::kUnsupportedEncoding, ArmExecutionStatus::kInvalidInstruction, 0U};
    if (readArmInstructionSetState(state) != ArmInstructionSetState::kThumb)
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
    std::uint32_t offset = (instruction & 0x07FFU) << 1U;
    if ((offset & 0x0800U) != 0U) offset |= 0xFFFFF000U;
    const std::uint32_t destination = state.registers[kArmProgramCounter] + 4U + offset;
    state.registers[kArmProgramCounter] = destination;
    return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kExecuted, destination};
}

// Thumb-1 conditional B: conditions 0..13 only; 14/15 are other encodings.
ArmInstructionStepResult executeArmThumbConditionalBranch(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state) noexcept {
    if (target != CpuTarget::kArm9 && target != CpuTarget::kArm11)
        return {ArmDecodeStatus::kUnsupportedTarget, ArmExecutionStatus::kInvalidInstruction, 0U};
    const auto condition = static_cast<std::uint8_t>((instruction >> 8U) & 0x0FU);
    if ((instruction & 0xF000U) != 0xD000U || condition >= 0x0EU)
        return {ArmDecodeStatus::kUnsupportedEncoding, ArmExecutionStatus::kInvalidInstruction, 0U};
    if (readArmInstructionSetState(state) != ArmInstructionSetState::kThumb)
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
    if (!evaluateArmConditionForState(condition, state))
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kConditionFailed, 0U};
    std::uint32_t offset = (instruction & 0xFFU) << 1U;
    if ((offset & 0x100U) != 0U) offset |= 0xFFFFFE00U;
    const std::uint32_t destination = state.registers[kArmProgramCounter] + 4U + offset;
    state.registers[kArmProgramCounter] = destination;
    return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kExecuted, destination};
}


 // Thumb-1 BX/BLX register. R15 is the current instruction address.
ArmInstructionStepResult executeArmThumbExchange(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state) noexcept {
    if (target != CpuTarget::kArm9 && target != CpuTarget::kArm11)
        return {ArmDecodeStatus::kUnsupportedTarget, ArmExecutionStatus::kInvalidInstruction, 0U};
    if ((instruction & 0xFF07U) != 0x4700U)
        return {ArmDecodeStatus::kUnsupportedEncoding, ArmExecutionStatus::kInvalidInstruction, 0U};
    const auto rm = static_cast<std::uint8_t>((instruction >> 3U) & 0x0FU);
    if (readArmInstructionSetState(state) != ArmInstructionSetState::kThumb ||
        rm == kArmProgramCounter)
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
    const std::uint32_t address = state.registers[rm];
    const bool thumb = (address & 1U) != 0U;
    if (!thumb && (address & 2U) != 0U)
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
    const std::uint32_t destination = address & (thumb ? ~1U : ~3U);
    if ((instruction & 0x0080U) != 0U)
        state.registers[14] = (state.registers[kArmProgramCounter] + 2U) | 1U;
    writeArmInstructionSetState(state, thumb ? ArmInstructionSetState::kThumb : ArmInstructionSetState::kA32);
    state.registers[kArmProgramCounter] = destination;
    return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kExecuted, destination};
}


ArmInstructionStepResult executeArmThumbImmediate(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state) noexcept {
    if (target != CpuTarget::kArm9 && target != CpuTarget::kArm11)
        return {ArmDecodeStatus::kUnsupportedTarget, ArmExecutionStatus::kInvalidInstruction, 0U};
    if ((instruction & 0xE000U) != 0x2000U)
        return {ArmDecodeStatus::kUnsupportedEncoding, ArmExecutionStatus::kInvalidInstruction, 0U};
    if (readArmInstructionSetState(state) != ArmInstructionSetState::kThumb)
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
    const unsigned op = (instruction >> 11U) & 3U;
    const unsigned rd = (instruction >> 8U) & 7U;
    const std::uint32_t imm = instruction & 0xFFU;
    ArmAluResult result{};
    if (op == 0U) {
        result.value = imm; // MOVS preserves C and V.
    } else if (op == 2U) {
        result = armAddWithCarry(state.registers[rd], imm, false);
    } else {
        result = armSubtractWithCarry(state.registers[rd], imm, true);
    }
    if (op != 1U) state.registers[rd] = result.value; // CMP does not write Rd.
    writeArmStatusFlag(state, ArmStatusFlag::Negative, (result.value & 0x80000000U) != 0U);
    writeArmStatusFlag(state, ArmStatusFlag::Zero, result.value == 0U);
    if (op != 0U) {
        writeArmStatusFlag(state, ArmStatusFlag::Carry, result.carry);
        writeArmStatusFlag(state, ArmStatusFlag::Overflow, result.overflow);
    }
    return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kExecuted, result.value};
}

}  // namespace cyber3ds
