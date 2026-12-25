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
        state.registers[14] = (pc + 4U) | 1U;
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
        state.registers[14] = (state.registers[kArmProgramCounter] + 4U) | (thumb ? 1U : 0U);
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

    // A32 long multiply family: UMULL/UMLAL/SMULL/SMLAL.
    // These encodings are supported by both selected ARM9/ARM11 profiles.
    if ((instruction_word & 0x0F8000F0U) == 0x00800090U) {
        if (target != CpuTarget::kArm9 && target != CpuTarget::kArm11)
            return {ArmDecodeStatus::kUnsupportedTarget, ArmExecutionStatus::kInvalidInstruction, 0U};
        const auto condition = static_cast<std::uint8_t>(instruction_word >> 28U);
        if (condition == 0x0FU)
            return {ArmDecodeStatus::kInvalidCondition, ArmExecutionStatus::kInvalidInstruction, 0U};
        const bool isSigned = ((instruction_word >> 22U) & 1U) != 0U;
        const bool accumulate = ((instruction_word >> 21U) & 1U) != 0U;
        const bool setFlags = ((instruction_word >> 20U) & 1U) != 0U;
        const auto rdHi = static_cast<std::uint8_t>((instruction_word >> 16U) & 0x0FU);
        const auto rdLo = static_cast<std::uint8_t>((instruction_word >> 12U) & 0x0FU);
        const auto rs = static_cast<std::uint8_t>((instruction_word >> 8U) & 0x0FU);
        const auto rm = static_cast<std::uint8_t>(instruction_word & 0x0FU);
        if (readArmInstructionSetState(state) != ArmInstructionSetState::kA32 ||
            rdHi == kArmProgramCounter || rdLo == kArmProgramCounter ||
            rs == kArmProgramCounter || rm == kArmProgramCounter ||
            rdHi == rdLo || rdHi == rm || rdLo == rm)
            return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
        if (!evaluateArmConditionForState(condition, state))
            return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kConditionFailed, 0U};

        std::uint64_t product = 0U;
        if (isSigned) {
            const auto lhs = static_cast<std::int64_t>(static_cast<std::int32_t>(state.registers[rm]));
            const auto rhs = static_cast<std::int64_t>(static_cast<std::int32_t>(state.registers[rs]));
            product = static_cast<std::uint64_t>(lhs * rhs);
        } else {
            product = static_cast<std::uint64_t>(state.registers[rm]) *
                    static_cast<std::uint64_t>(state.registers[rs]);
        }
        if (accumulate) {
            const std::uint64_t previous =
                    (static_cast<std::uint64_t>(state.registers[rdHi]) << 32U) |
                    state.registers[rdLo];
            product += previous;
        }
        const auto low = static_cast<std::uint32_t>(product);
        const auto high = static_cast<std::uint32_t>(product >> 32U);
        state.registers[rdLo] = low;
        state.registers[rdHi] = high;
        if (setFlags) {
            writeArmStatusFlag(state, ArmStatusFlag::Negative, (high & 0x80000000U) != 0U);
            writeArmStatusFlag(state, ArmStatusFlag::Zero, product == 0U);
            // Long multiply updates N/Z only; C and V are preserved.
        }
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kExecuted, low};
    }

    // A32 MUL/MLA (ARMv5TE and ARMv6K): 32-bit result, optional N/Z update.
    // Keep this ahead of the data-processing decoder because multiply occupies
    // the register-operand encoding space but is not a data-processing opcode.
    if ((instruction_word & 0x0FC000F0U) == 0x00000090U) {
        if (target != CpuTarget::kArm9 && target != CpuTarget::kArm11)
            return {ArmDecodeStatus::kUnsupportedTarget, ArmExecutionStatus::kInvalidInstruction, 0U};
        const auto condition = static_cast<std::uint8_t>(instruction_word >> 28U);
        if (condition == 0x0FU)
            return {ArmDecodeStatus::kInvalidCondition, ArmExecutionStatus::kInvalidInstruction, 0U};
        const bool accumulate = ((instruction_word >> 21U) & 1U) != 0U;
        const bool setFlags = ((instruction_word >> 20U) & 1U) != 0U;
        const auto rd = static_cast<std::uint8_t>((instruction_word >> 16U) & 0x0FU);
        const auto rn = static_cast<std::uint8_t>((instruction_word >> 12U) & 0x0FU);
        const auto rs = static_cast<std::uint8_t>((instruction_word >> 8U) & 0x0FU);
        const auto rm = static_cast<std::uint8_t>(instruction_word & 0x0FU);
        if (readArmInstructionSetState(state) != ArmInstructionSetState::kA32 ||
            rd == kArmProgramCounter || rs == kArmProgramCounter ||
            rm == kArmProgramCounter || (accumulate && rn == kArmProgramCounter) ||
            (!accumulate && rn != 0U) || rd == rm)
            return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
        if (!evaluateArmConditionForState(condition, state))
            return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kConditionFailed, 0U};

        std::uint32_t result = state.registers[rm] * state.registers[rs];
        if (accumulate) result += state.registers[rn];
        state.registers[rd] = result;
        if (setFlags) {
            writeArmStatusFlag(state, ArmStatusFlag::Negative, (result & 0x80000000U) != 0U);
            writeArmStatusFlag(state, ArmStatusFlag::Zero, result == 0U);
            // ARM MUL/MLA leave C and V unchanged.
        }
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kExecuted, result};
    }

    ArmCpuProfile profile{};
    if (!armCpuProfileForTarget(target, &profile)) {
        return {ArmDecodeStatus::kUnsupportedTarget,
                ArmExecutionStatus::kInvalidInstruction, 0U};
    }
    const DecodedArmInstruction decoded = decodeArmA32(instruction_word, profile);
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


ArmInstructionStepResult executeArmThumbAlu(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state) noexcept {
    if (target != CpuTarget::kArm9 && target != CpuTarget::kArm11)
        return {ArmDecodeStatus::kUnsupportedTarget, ArmExecutionStatus::kInvalidInstruction, 0U};
    if ((instruction & 0xFC00U) != 0x4000U)
        return {ArmDecodeStatus::kUnsupportedEncoding, ArmExecutionStatus::kInvalidInstruction, 0U};
    if (readArmInstructionSetState(state) != ArmInstructionSetState::kThumb)
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
    const unsigned op = (instruction >> 6U) & 15U;
    const unsigned rs = (instruction >> 3U) & 7U;
    const unsigned rd = instruction & 7U;
    const std::uint32_t a = state.registers[rd], b = state.registers[rs];
    const bool carry = readArmStatusFlag(state, ArmStatusFlag::Carry);
    std::uint32_t value = 0U;
    ArmAluResult arithmetic{};
    bool updateCV = false, updateC = false, write = true;
    switch (op) {
        case 0: value = a & b; break; // AND
        case 1: value = a ^ b; break; // EOR
        case 5: arithmetic = armAddWithCarry(a, b, carry); updateCV = true; break;
        case 6: arithmetic = armSubtractWithCarry(a, b, carry); updateCV = true; break;
        case 8: value = a & b; write = false; break; // TST
        case 9: arithmetic = armSubtractWithCarry(0U, b, true); updateCV = true; break;
        case 10: arithmetic = armSubtractWithCarry(a, b, true); updateCV = true; write = false; break;
        case 11: arithmetic = armAddWithCarry(a, b, false); updateCV = true; write = false; break;
        case 12: value = a | b; break;
        case 13: value = a * b; break; // MUL: preserve C/V
        case 14: value = a & ~b; break;
        case 15: value = ~b; break;
        default: // register shifts
        {
            const unsigned n = b & 255U;
            bool c = carry;
            value = a;
            if (n != 0U) {
                updateC = true;
                if (op == 2U) {
                    c = n <= 32U && ((a >> (32U - n)) & 1U);
                    value = n < 32U ? a << n : 0U;
                } else if (op == 3U) {
                    c = n <= 32U && ((a >> (n - 1U)) & 1U);
                    value = n < 32U ? a >> n : 0U;
                } else if (op == 4U) {
                    const bool sign = (a & 0x80000000U) != 0U;
                    c = n >= 32U ? sign : ((a >> (n - 1U)) & 1U);
                    value = n >= 32U ? (sign ? 0xFFFFFFFFU : 0U) : a >> n;
                    if (sign && n < 32U) value |= 0xFFFFFFFFU << (32U - n);
                } else {
                    const unsigned r = n & 31U;
                    value = r ? (a >> r) | (a << (32U - r)) : a;
                    c = (value >> 31U) != 0U;
                }
            }
            if (updateC) writeArmStatusFlag(state, ArmStatusFlag::Carry, c);
            break;
        }
    }
    if (updateCV) {
        value = arithmetic.value;
        writeArmStatusFlag(state, ArmStatusFlag::Carry, arithmetic.carry);
        writeArmStatusFlag(state, ArmStatusFlag::Overflow, arithmetic.overflow);
    }
    if (write) state.registers[rd] = value;
    writeArmStatusFlag(state, ArmStatusFlag::Negative, (value >> 31U) != 0U);
    writeArmStatusFlag(state, ArmStatusFlag::Zero, value == 0U);
    return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kExecuted, value};
}


ArmInstructionStepResult executeArmThumbShiftImmediate(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state) noexcept {
    if (target != CpuTarget::kArm9 && target != CpuTarget::kArm11)
        return {ArmDecodeStatus::kUnsupportedTarget, ArmExecutionStatus::kInvalidInstruction, 0U};
    const unsigned op = (instruction >> 11U) & 3U;
    if ((instruction & 0xE000U) != 0U || op == 3U)
        return {ArmDecodeStatus::kUnsupportedEncoding, ArmExecutionStatus::kInvalidInstruction, 0U};
    if (readArmInstructionSetState(state) != ArmInstructionSetState::kThumb)
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
    const unsigned amount = (instruction >> 6U) & 31U;
    const unsigned rs = (instruction >> 3U) & 7U, rd = instruction & 7U;
    const std::uint32_t source = state.registers[rs];
    std::uint32_t value = source;
    bool carry = readArmStatusFlag(state, ArmStatusFlag::Carry);
    if (op == 0U) {
        if (amount != 0U) {
            carry = ((source >> (32U - amount)) & 1U) != 0U;
            value = source << amount;
        }
    } else {
        const unsigned n = amount == 0U ? 32U : amount;
        carry = ((source >> (n - 1U)) & 1U) != 0U;
        const bool negative = (source & 0x80000000U) != 0U;
        if (n == 32U) value = op == 2U && negative ? 0xFFFFFFFFU : 0U;
        else {
            value = source >> n;
            if (op == 2U && negative) value |= 0xFFFFFFFFU << (32U - n);
        }
    }
    state.registers[rd] = value;
    writeArmStatusFlag(state, ArmStatusFlag::Negative, (value >> 31U) != 0U);
    writeArmStatusFlag(state, ArmStatusFlag::Zero, value == 0U);
    writeArmStatusFlag(state, ArmStatusFlag::Carry, carry);
    return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kExecuted, value};
}


ArmInstructionStepResult executeArmThumbAddSubtract(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state) noexcept {
    if (target != CpuTarget::kArm9 && target != CpuTarget::kArm11)
        return {ArmDecodeStatus::kUnsupportedTarget, ArmExecutionStatus::kInvalidInstruction, 0U};
    if ((instruction & 0xF800U) != 0x1800U)
        return {ArmDecodeStatus::kUnsupportedEncoding, ArmExecutionStatus::kInvalidInstruction, 0U};
    if (readArmInstructionSetState(state) != ArmInstructionSetState::kThumb)
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
    const bool immediate = (instruction & 0x0400U) != 0U;
    const bool subtract = (instruction & 0x0200U) != 0U;
    const unsigned operand = (instruction >> 6U) & 7U;
    const unsigned rn = (instruction >> 3U) & 7U, rd = instruction & 7U;
    const std::uint32_t a = state.registers[rn];
    const std::uint32_t b = immediate ? operand : state.registers[operand];
    const ArmAluResult result = subtract ? armSubtractWithCarry(a, b, true)
                                         : armAddWithCarry(a, b, false);
    state.registers[rd] = result.value;
    writeArmStatusFlag(state, ArmStatusFlag::Negative, (result.value & 0x80000000U) != 0U);
    writeArmStatusFlag(state, ArmStatusFlag::Zero, result.value == 0U);
    writeArmStatusFlag(state, ArmStatusFlag::Carry, result.carry);
    writeArmStatusFlag(state, ArmStatusFlag::Overflow, result.overflow);
    return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kExecuted, result.value};
}


ArmInstructionStepResult executeArmThumbHighRegister(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state) noexcept {
    if (target != CpuTarget::kArm9 && target != CpuTarget::kArm11)
        return {ArmDecodeStatus::kUnsupportedTarget, ArmExecutionStatus::kInvalidInstruction, 0U};
    if ((instruction & 0xFC00U) != 0x4400U || ((instruction >> 8U) & 3U) == 3U)
        return {ArmDecodeStatus::kUnsupportedEncoding, ArmExecutionStatus::kInvalidInstruction, 0U};
    if (readArmInstructionSetState(state) != ArmInstructionSetState::kThumb)
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
    const unsigned op = (instruction >> 8U) & 3U;
    const unsigned rd = (instruction & 7U) | ((instruction >> 4U) & 8U);
    const unsigned rs = (instruction >> 3U) & 15U;
    const auto read = [&state](unsigned r) -> std::uint32_t {
        return r == 15U ? state.registers[15] + 4U : state.registers[r];
    };
    const std::uint32_t a = read(rd), b = read(rs);
    std::uint32_t value = b;
    if (op == 1U) {
        const ArmAluResult result = armSubtractWithCarry(a, b, true);
        value = result.value;
        writeArmStatusFlag(state, ArmStatusFlag::Negative, (value & 0x80000000U) != 0U);
        writeArmStatusFlag(state, ArmStatusFlag::Zero, value == 0U);
        writeArmStatusFlag(state, ArmStatusFlag::Carry, result.carry);
        writeArmStatusFlag(state, ArmStatusFlag::Overflow, result.overflow);
    } else {
        if (op == 0U) value = a + b;
        if (rd == 15U) value &= ~1U;
        state.registers[rd] = value;
    }
    return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kExecuted, value};
}


ArmInstructionStepResult executeArmThumbLiteralLoad(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state,
        ArmReadWord read_word, void* context) noexcept {
    if (target != CpuTarget::kArm9 && target != CpuTarget::kArm11)
        return {ArmDecodeStatus::kUnsupportedTarget, ArmExecutionStatus::kInvalidInstruction, 0U};
    if ((instruction & 0xF800U) != 0x4800U)
        return {ArmDecodeStatus::kUnsupportedEncoding, ArmExecutionStatus::kInvalidInstruction, 0U};
    if (readArmInstructionSetState(state) != ArmInstructionSetState::kThumb || !read_word)
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
    const unsigned rd = (instruction >> 8U) & 7U;
    const std::uint32_t address = ((state.registers[15] + 4U) & ~3U) +
                                  ((instruction & 255U) << 2U);
    std::uint32_t value = 0U;
    if (!read_word(context, address, value))
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
    state.registers[rd] = value;
    return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kExecuted, value};
}


ArmInstructionStepResult executeArmThumbWordTransfer(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state,
        ArmReadWord read_word, ArmWriteWord write_word, void* context) noexcept {
    if (target != CpuTarget::kArm9 && target != CpuTarget::kArm11)
        return {ArmDecodeStatus::kUnsupportedTarget, ArmExecutionStatus::kInvalidInstruction, 0U};
    if ((instruction & 0xF000U) != 0x6000U)
        return {ArmDecodeStatus::kUnsupportedEncoding, ArmExecutionStatus::kInvalidInstruction, 0U};
    if (readArmInstructionSetState(state) != ArmInstructionSetState::kThumb)
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
    const bool load = (instruction & 0x0800U) != 0U;
    const unsigned rn = (instruction >> 3U) & 7U, rd = instruction & 7U;
    const std::uint32_t address = state.registers[rn] + (((instruction >> 6U) & 31U) << 2U);
    // Unaligned ARM9/ARM11 accesses require separate architectural handling.
    if ((address & 3U) != 0U)
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
    std::uint32_t value = state.registers[rd];
    if (load) {
        if (!read_word || !read_word(context, address, value))
            return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
        state.registers[rd] = value;
    } else if (!write_word || !write_word(context, address, value)) {
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
    }
    return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kExecuted, value};
}


ArmInstructionStepResult executeArmThumbByteTransfer(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state,
        ArmReadByte read_byte, ArmWriteByte write_byte, void* context) noexcept {
    if (target != CpuTarget::kArm9 && target != CpuTarget::kArm11)
        return {ArmDecodeStatus::kUnsupportedTarget, ArmExecutionStatus::kInvalidInstruction, 0U};
    if ((instruction & 0xF000U) != 0x7000U)
        return {ArmDecodeStatus::kUnsupportedEncoding, ArmExecutionStatus::kInvalidInstruction, 0U};
    if (readArmInstructionSetState(state) != ArmInstructionSetState::kThumb)
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
    const bool load = (instruction & 0x0800U) != 0U;
    const unsigned rn = (instruction >> 3U) & 7U, rd = instruction & 7U;
    const std::uint32_t address = state.registers[rn] + ((instruction >> 6U) & 31U);
    std::uint8_t value = static_cast<std::uint8_t>(state.registers[rd]);
    if (load) {
        if (!read_byte || !read_byte(context, address, value))
            return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
        state.registers[rd] = value;
    } else if (!write_byte || !write_byte(context, address, value)) {
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
    }
    return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kExecuted, value};
}


ArmInstructionStepResult executeArmThumbHalfwordTransfer(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state,
        ArmReadHalfword read_halfword, ArmWriteHalfword write_halfword, void* context) noexcept {
    if (target != CpuTarget::kArm9 && target != CpuTarget::kArm11)
        return {ArmDecodeStatus::kUnsupportedTarget, ArmExecutionStatus::kInvalidInstruction, 0U};
    if ((instruction & 0xF000U) != 0x8000U)
        return {ArmDecodeStatus::kUnsupportedEncoding, ArmExecutionStatus::kInvalidInstruction, 0U};
    if (readArmInstructionSetState(state) != ArmInstructionSetState::kThumb)
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
    const bool load = (instruction & 0x0800U) != 0U;
    const unsigned rn = (instruction >> 3U) & 7U, rd = instruction & 7U;
    const std::uint32_t address = state.registers[rn] + (((instruction >> 6U) & 31U) << 1U);
    if ((address & 1U) != 0U)
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
    std::uint16_t value = static_cast<std::uint16_t>(state.registers[rd]);
    if (load) {
        if (!read_halfword || !read_halfword(context, address, value))
            return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
        state.registers[rd] = value;
    } else if (!write_halfword || !write_halfword(context, address, value)) {
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
    }
    return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kExecuted, value};
}


ArmInstructionStepResult executeArmThumbSignedLoad(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state,
        ArmReadByte read_byte, ArmReadHalfword read_halfword, void* context) noexcept {
    if (target != CpuTarget::kArm9 && target != CpuTarget::kArm11)
        return {ArmDecodeStatus::kUnsupportedTarget, ArmExecutionStatus::kInvalidInstruction, 0U};
    const auto opcode = instruction & 0xFE00U;
    if (opcode != 0x5600U && opcode != 0x5E00U)
        return {ArmDecodeStatus::kUnsupportedEncoding, ArmExecutionStatus::kInvalidInstruction, 0U};
    if (readArmInstructionSetState(state) != ArmInstructionSetState::kThumb)
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
    const unsigned rm = (instruction >> 6U) & 7U;
    const unsigned rn = (instruction >> 3U) & 7U, rd = instruction & 7U;
    const std::uint32_t address = state.registers[rn] + state.registers[rm];
    std::uint32_t value = 0U;
    if (opcode == 0x5600U) {
        std::uint8_t byte = 0U;
        if (!read_byte || !read_byte(context, address, byte))
            return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
        value = (byte & 0x80U) ? (0xFFFFFF00U | byte) : byte;
    } else {
        std::uint16_t half = 0U;
        if ((address & 1U) != 0U || !read_halfword || !read_halfword(context, address, half))
            return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
        value = (half & 0x8000U) ? (0xFFFF0000U | half) : half;
    }
    state.registers[rd] = value;
    return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kExecuted, value};
}


ArmInstructionStepResult executeArmThumbRegisterTransfer(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state,
        ArmReadWord rw, ArmWriteWord ww, ArmReadByte rb, ArmWriteByte wb,
        ArmReadHalfword rh, ArmWriteHalfword wh, void* context) noexcept {
    if (target != CpuTarget::kArm9 && target != CpuTarget::kArm11)
        return {ArmDecodeStatus::kUnsupportedTarget, ArmExecutionStatus::kInvalidInstruction, 0U};
    if ((instruction & 0xF000U) != 0x5000U)
        return {ArmDecodeStatus::kUnsupportedEncoding, ArmExecutionStatus::kInvalidInstruction, 0U};
    if (readArmInstructionSetState(state) != ArmInstructionSetState::kThumb)
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
    const unsigned op = (instruction >> 9U) & 7U;
    const unsigned rm = (instruction >> 6U) & 7U, rn = (instruction >> 3U) & 7U;
    const unsigned rd = instruction & 7U;
    if (op == 3U || op == 7U)
        return executeArmThumbSignedLoad(instruction, target, state, rb, rh, context);
    const std::uint32_t address = state.registers[rn] + state.registers[rm];
    std::uint32_t value = state.registers[rd];
    bool ok = false;
    switch (op) {
        case 0: ok = (address & 3U) == 0U && ww && ww(context, address, value); break;
        case 1: ok = (address & 1U) == 0U && wh && wh(context, address, static_cast<std::uint16_t>(value)); value &= 0xFFFFU; break;
        case 2: ok = wb && wb(context, address, static_cast<std::uint8_t>(value)); value &= 0xFFU; break;
        case 4: ok = (address & 3U) == 0U && rw && rw(context, address, value); break;
        case 5: {
            std::uint16_t v = 0U;
            ok = (address & 1U) == 0U && rh && rh(context, address, v);
            value = v; break;
        }
        case 6: {
            std::uint8_t v = 0U;
            ok = rb && rb(context, address, v);
            value = v; break;
        }
    }
    if (!ok) return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
    if (op >= 4U) state.registers[rd] = value;
    return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kExecuted, value};
}

ArmInstructionStepResult executeArmThumbSpTransfer(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state,
        ArmReadWord rw, ArmWriteWord ww, void* context) noexcept {
    if (target != CpuTarget::kArm9 && target != CpuTarget::kArm11)
        return {ArmDecodeStatus::kUnsupportedTarget, ArmExecutionStatus::kInvalidInstruction, 0U};
    if ((instruction & 0xF000U) != 0x9000U)
        return {ArmDecodeStatus::kUnsupportedEncoding, ArmExecutionStatus::kInvalidInstruction, 0U};
    if (readArmInstructionSetState(state) != ArmInstructionSetState::kThumb)
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
    const unsigned rd = (instruction >> 8U) & 7U;
    const bool load = (instruction & 0x0800U) != 0U;
    const std::uint32_t address = state.registers[13] + ((instruction & 255U) << 2U);
    if ((address & 3U) != 0U)
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
    std::uint32_t value = state.registers[rd];
    if (load) {
        if (!rw || !rw(context, address, value))
            return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
        state.registers[rd] = value;
    } else if (!ww || !ww(context, address, value)) {
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
    }
    return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kExecuted, value};
}

ArmInstructionStepResult executeArmThumbAddressGenerate(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state) noexcept {
    if (target != CpuTarget::kArm9 && target != CpuTarget::kArm11)
        return {ArmDecodeStatus::kUnsupportedTarget, ArmExecutionStatus::kInvalidInstruction, 0U};
    const bool address = (instruction & 0xF000U) == 0xA000U;
    const bool adjust = (instruction & 0xFF00U) == 0xB000U;
    if (!address && !adjust)
        return {ArmDecodeStatus::kUnsupportedEncoding, ArmExecutionStatus::kInvalidInstruction, 0U};
    if (readArmInstructionSetState(state) != ArmInstructionSetState::kThumb)
        return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kUnsupportedInstruction, 0U};
    std::uint32_t value;
    if (address) {
        const unsigned rd = (instruction >> 8U) & 7U;
        const std::uint32_t base = (instruction & 0x0800U)
            ? state.registers[13] : ((state.registers[15] + 4U) & ~3U);
        value = base + ((instruction & 255U) << 2U);
        state.registers[rd] = value;
    } else {
        const std::uint32_t offset = (instruction & 127U) << 2U;
        value = (instruction & 0x0080U) ? state.registers[13] - offset
                                         : state.registers[13] + offset;
        state.registers[13] = value;
    }
    return {ArmDecodeStatus::kDecoded, ArmExecutionStatus::kExecuted, value};
}

}  // namespace cyber3ds
