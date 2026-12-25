#include "arm_data_processing.h"

#include "arm_alu.h"
#include "arm_condition_state.h"

#include <cstdint>

namespace cyber3ds {
namespace {

constexpr std::uint32_t kNegativeMask = 1U << 31U;

std::uint32_t rotateRight(std::uint32_t value, std::uint8_t amount) noexcept {
    const std::uint32_t shift = static_cast<std::uint32_t>(amount) * 2U;
    if (shift == 0U) return value;
    return (value >> shift) | (value << (32U - shift));
}

void writeNz(ArmCpuState& state, std::uint32_t value) noexcept {
    writeArmStatusFlag(state, ArmStatusFlag::Negative,
                       (value & kNegativeMask) != 0U);
    writeArmStatusFlag(state, ArmStatusFlag::Zero, value == 0U);
}

}  // namespace

ArmExecutionResult executeArmDataProcessing(
        const DecodedArmInstruction& instruction,
        ArmCpuState& state) noexcept {
    if (instruction.status != ArmDecodeStatus::kDecoded ||
        instruction.condition > 0x0EU) {
        return {ArmExecutionStatus::kInvalidInstruction, 0U};
    }

    // This executor accepts A32 only; never interpret Thumb state as A32.
    if (readArmInstructionSetState(state) != ArmInstructionSetState::kA32) {
        return {ArmExecutionStatus::kUnsupportedInstruction, 0U};
    }

    if (instruction.operation != ArmDataOperation::kCmp &&
        instruction.operation != ArmDataOperation::kCmn &&
        instruction.operation != ArmDataOperation::kTst &&
        instruction.operation != ArmDataOperation::kTeq &&
        instruction.rd >= kArmProgramCounter) {
        return {ArmExecutionStatus::kUnsupportedInstruction, 0U};
    }
    if (instruction.operation != ArmDataOperation::kMov &&
        instruction.operation != ArmDataOperation::kMvn &&
        instruction.rn >= kArmProgramCounter) {
        return {ArmExecutionStatus::kUnsupportedInstruction, 0U};
    }
    if (!instruction.immediate_operand &&
        instruction.rm >= kArmProgramCounter) {
        return {ArmExecutionStatus::kUnsupportedInstruction, 0U};
    }

    if (!evaluateArmConditionForState(instruction.condition, state)) {
        return {ArmExecutionStatus::kConditionFailed, 0U};
    }

    std::uint32_t operand2 = 0U;
    bool shifterCarry = readArmStatusFlag(state, ArmStatusFlag::Carry);
    if (instruction.immediate_operand) {
        if (instruction.rotate > 0x0FU) {
            return {ArmExecutionStatus::kInvalidInstruction, 0U};
        }
        const std::uint32_t immediate =
                static_cast<std::uint32_t>(instruction.immediate & 0x00FFU);
        operand2 = rotateRight(immediate, instruction.rotate);
        if (instruction.rotate != 0U) {
            shifterCarry = (operand2 & kNegativeMask) != 0U;
        }
    } else {
        std::uint32_t source = 0U;
        if (!readArmRegister(state, instruction.rm, source)) {
            return {ArmExecutionStatus::kInvalidInstruction, 0U};
        }
        const std::uint32_t shiftAmount =
                (static_cast<std::uint32_t>(instruction.immediate) >> 7U) & 0x1FU;
        const std::uint32_t shiftType =
                (static_cast<std::uint32_t>(instruction.immediate) >> 5U) & 0x03U;
        const bool byRegister = (instruction.immediate & 0x10U) != 0U;
        if (byRegister) {
            const auto rs = static_cast<std::uint8_t>((instruction.immediate >> 8U) & 15U);
            std::uint32_t shiftRegister = 0U;
            if ((instruction.immediate & 0x80U) != 0U || rs == kArmProgramCounter ||
                !readArmRegister(state, rs, shiftRegister))
                return {ArmExecutionStatus::kUnsupportedInstruction, 0U};
            const std::uint32_t n = shiftRegister & 0xFFU;
            operand2 = source;
            if (n != 0U) {
                if (shiftType == 0U) {
                    shifterCarry = n <= 32U && ((source >> (32U - n)) & 1U);
                    operand2 = n < 32U ? source << n : 0U;
                } else if (shiftType == 1U) {
                    shifterCarry = n <= 32U && ((source >> (n - 1U)) & 1U);
                    operand2 = n < 32U ? source >> n : 0U;
                } else if (shiftType == 2U) {
                    const bool negative = (source & kNegativeMask) != 0U;
                    shifterCarry = n >= 32U ? negative : ((source >> (n - 1U)) & 1U);
                    operand2 = n >= 32U ? (negative ? 0xFFFFFFFFU : 0U) : source >> n;
                    if (negative && n < 32U) operand2 |= 0xFFFFFFFFU << (32U - n);
                } else {
                    const std::uint32_t r = n & 31U;
                    operand2 = r == 0U ? source : (source >> r) | (source << (32U - r));
                    shifterCarry = (operand2 & kNegativeMask) != 0U;
                }
            }
        } else switch (shiftType) {
            case 0U: // LSL
                if (shiftAmount == 0U) {
                    operand2 = source;
                } else {
                    shifterCarry = ((source >> (32U - shiftAmount)) & 1U) != 0U;
                    operand2 = source << shiftAmount;
                }
                break;
            case 1U: { // LSR; encoded zero means 32
                const std::uint32_t amount = shiftAmount == 0U ? 32U : shiftAmount;
                shifterCarry = ((source >> (amount - 1U)) & 1U) != 0U;
                operand2 = amount == 32U ? 0U : source >> amount;
                break;
            }
            case 2U: { // ASR; encoded zero means 32
                const std::uint32_t amount = shiftAmount == 0U ? 32U : shiftAmount;
                const bool negative = (source & kNegativeMask) != 0U;
                shifterCarry = ((source >> (amount - 1U)) & 1U) != 0U;
                if (amount == 32U) {
                    operand2 = negative ? 0xFFFFFFFFU : 0U;
                } else {
                    operand2 = source >> amount;
                    if (negative) operand2 |= 0xFFFFFFFFU << (32U - amount);
                }
                break;
            }
            case 3U: // ROR; encoded zero is RRX
                if (shiftAmount == 0U) {
                    operand2 = (readArmStatusFlag(state, ArmStatusFlag::Carry)
                            ? kNegativeMask : 0U) | (source >> 1U);
                    shifterCarry = (source & 1U) != 0U;
                } else {
                    // Register shifts specify a direct bit count.
                    operand2 = (source >> shiftAmount) |
                            (source << (32U - shiftAmount));
                    shifterCarry = (operand2 & kNegativeMask) != 0U;
                }
                break;
            default:
                return {ArmExecutionStatus::kInvalidInstruction, 0U};
        }
    }

    std::uint32_t left = 0U;
    if (instruction.operation != ArmDataOperation::kMov &&
        instruction.operation != ArmDataOperation::kMvn) {
        if (!readArmRegister(state, instruction.rn, left)) {
            return {ArmExecutionStatus::kInvalidInstruction, 0U};
        }
    }

    std::uint32_t result = 0U;
    bool arithmetic = false;
    ArmAluResult alu{};
    switch (instruction.operation) {
        case ArmDataOperation::kAnd:
            result = left & operand2;
            break;
        case ArmDataOperation::kEor:
        case ArmDataOperation::kTeq:
            result = left ^ operand2;
            break;
        case ArmDataOperation::kTst:
            result = left & operand2;
            break;
        case ArmDataOperation::kOrr:
            result = left | operand2;
            break;
        case ArmDataOperation::kBic:
            result = left & ~operand2;
            break;
        case ArmDataOperation::kMov:
            result = operand2;
            break;
        case ArmDataOperation::kMvn:
            result = ~operand2;
            break;
        case ArmDataOperation::kAdd:
        case ArmDataOperation::kCmn:
            alu = armAddWithCarry(left, operand2, false);
            result = alu.value;
            arithmetic = true;
            break;
        case ArmDataOperation::kSub:
        case ArmDataOperation::kCmp:
            alu = armSubtractWithCarry(left, operand2, true);
            result = alu.value;
            arithmetic = true;
            break;
        case ArmDataOperation::kRsb:
            alu = armSubtractWithCarry(operand2, left, true);
            result = alu.value;
            arithmetic = true;
            break;
        case ArmDataOperation::kAdc:
            alu = armAddWithCarry(left, operand2,
                    readArmStatusFlag(state, ArmStatusFlag::Carry));
            result = alu.value;
            arithmetic = true;
            break;
        case ArmDataOperation::kSbc:
            alu = armSubtractWithCarry(left, operand2,
                    readArmStatusFlag(state, ArmStatusFlag::Carry));
            result = alu.value;
            arithmetic = true;
            break;
        case ArmDataOperation::kRsc:
            alu = armSubtractWithCarry(operand2, left,
                    readArmStatusFlag(state, ArmStatusFlag::Carry));
            result = alu.value;
            arithmetic = true;
            break;
        default:
            return {ArmExecutionStatus::kUnsupportedInstruction, 0U};
    }

    const bool testOperation = instruction.operation == ArmDataOperation::kTst ||
            instruction.operation == ArmDataOperation::kTeq;
    const bool compareOperation = instruction.operation == ArmDataOperation::kCmp ||
            instruction.operation == ArmDataOperation::kCmn;
    const bool writesResult = !compareOperation && !testOperation;
    const bool writesFlags = instruction.set_flags ||
            compareOperation || testOperation;

    if (writesResult && !writeArmRegister(state, instruction.rd, result)) {
        return {ArmExecutionStatus::kInvalidInstruction, 0U};
    }

    if (writesFlags) {
        writeNz(state, result);
        if (arithmetic) {
            writeArmStatusFlag(state, ArmStatusFlag::Carry, alu.carry);
            writeArmStatusFlag(state, ArmStatusFlag::Overflow, alu.overflow);
        } else {
            writeArmStatusFlag(state, ArmStatusFlag::Carry, shifterCarry);
        }
    }

    return {ArmExecutionStatus::kExecuted, result};
}

}  // namespace cyber3ds
