#include "arm_thumb_executor.h"
#include "arm_thumb_decoder.h"

#include <cstdint>

namespace cyber3ds {
namespace {

void setNz(ArmCpuState& state, std::uint32_t value) noexcept {
    writeArmStatusFlag(state, ArmStatusFlag::Negative, (value & 0x80000000U) != 0U);
    writeArmStatusFlag(state, ArmStatusFlag::Zero, value == 0U);
}

void setAddFlags(ArmCpuState& state, std::uint32_t lhs,
                 std::uint32_t rhs, std::uint32_t result) noexcept {
    const std::uint64_t wide = static_cast<std::uint64_t>(lhs)
            + static_cast<std::uint64_t>(rhs);
    setNz(state, result);
    writeArmStatusFlag(state, ArmStatusFlag::Carry, (wide >> 32U) != 0U);
    const bool overflow = ((~(lhs ^ rhs) & (lhs ^ result)) & 0x80000000U) != 0U;
    writeArmStatusFlag(state, ArmStatusFlag::Overflow, overflow);
}

void setSubFlags(ArmCpuState& state, std::uint32_t lhs,
                 std::uint32_t rhs, std::uint32_t result) noexcept {
    setNz(state, result);
    writeArmStatusFlag(state, ArmStatusFlag::Carry, lhs >= rhs);
    const bool overflow = (((lhs ^ rhs) & (lhs ^ result)) & 0x80000000U) != 0U;
    writeArmStatusFlag(state, ArmStatusFlag::Overflow, overflow);
}

}  // namespace

ArmThumbExecuteStatus executeArmThumbInstruction(
        ArmCpuState& state, std::uint16_t instruction) noexcept {
    if (readArmInstructionSetState(state) != ArmInstructionSetState::kThumb) {
        return ArmThumbExecuteStatus::kInvalidState;
    }

    // Thumb-1 ADD/SUB SP, #imm7*4 (format 13). No condition flags change.
    if ((instruction & 0xFF00U) == 0xB000U) {
        const std::uint32_t offset = (instruction & 0x007FU) * 4U;
        const bool subtract = (instruction & 0x0080U) != 0U;
        const std::uint32_t sp = state.registers[13];
        state.registers[13] = subtract ? sp - offset : sp + offset;
        return ArmThumbExecuteStatus::kExecuted;
    }

    // Thumb format 5: high-register ADD, CMP and MOV.
    // PC operands are left unsupported until branch/interworking semantics are modelled.
    if ((instruction & 0xFC00U) == 0x4400U) {
        const unsigned operation = (instruction >> 8U) & 3U;
        const unsigned rd = (instruction & 7U) | ((instruction >> 4U) & 8U);
        const unsigned rs = (instruction >> 3U) & 0xFU;
        if (rd == 15U || rs == 15U || operation == 3U)
            return ArmThumbExecuteStatus::kUnsupported;
        const std::uint32_t lhs = state.registers[rd];
        const std::uint32_t rhs = state.registers[rs];
        if (operation == 0U) {
            state.registers[rd] = lhs + rhs;
        } else if (operation == 1U) {
            setSubFlags(state, lhs, rhs, lhs - rhs);
        } else {
            state.registers[rd] = rhs;
        }
        return ArmThumbExecuteStatus::kExecuted;
    }

    // Thumb format 2: ADD/SUB register or 3-bit immediate.
    if ((instruction & 0xF800U) == 0x1800U) {
        const unsigned rd = instruction & 7U;
        const unsigned rs = (instruction >> 3U) & 7U;
        const unsigned operand = (instruction >> 6U) & 7U;
        const bool immediate = (instruction & 0x0400U) != 0U;
        const bool subtract = (instruction & 0x0200U) != 0U;
        const std::uint32_t lhs = state.registers[rs];
        const std::uint32_t rhs = immediate ? operand : state.registers[operand];
        const std::uint32_t result = subtract ? lhs - rhs : lhs + rhs;
        if (subtract) setSubFlags(state, lhs, rhs, result);
        else setAddFlags(state, lhs, rhs, result);
        state.registers[rd] = result;
        return ArmThumbExecuteStatus::kExecuted;
    }

    const DecodedArmThumbInstruction decoded =
            decodeArmThumbInstruction(instruction);
    if (decoded.status != ArmThumbDecodeStatus::kDecoded) {
        return ArmThumbExecuteStatus::kUnsupported;
    }
    if (decoded.rd >= 8U || decoded.rs >= 8U) {
        return ArmThumbExecuteStatus::kUnsupported;
    }

    const std::uint32_t lhs = state.registers[decoded.rd];
    const std::uint32_t immediate = decoded.immediate;
    std::uint32_t result = 0U;

    switch (decoded.operation) {
        case ArmThumbOperation::kLslImmediate: {
            const std::uint8_t amount = decoded.immediate;
            const std::uint32_t source = state.registers[decoded.rs];
            if (amount == 0U) {
                result = source;
            } else {
                writeArmStatusFlag(state, ArmStatusFlag::Carry,
                        ((source >> (32U - amount)) & 1U) != 0U);
                result = source << amount;
            }
            state.registers[decoded.rd] = result;
            setNz(state, result);
            return ArmThumbExecuteStatus::kExecuted;
        }
        case ArmThumbOperation::kLsrImmediate: {
            const std::uint32_t source = state.registers[decoded.rs];
            const std::uint32_t amount = decoded.immediate == 0U
                    ? 32U : decoded.immediate;
            const bool carry = ((source >> (amount - 1U)) & 1U) != 0U;
            result = amount == 32U ? 0U : source >> amount;
            writeArmStatusFlag(state, ArmStatusFlag::Carry, carry);
            state.registers[decoded.rd] = result;
            setNz(state, result);
            return ArmThumbExecuteStatus::kExecuted;
        }
        case ArmThumbOperation::kAsrImmediate: {
            const std::uint32_t source = state.registers[decoded.rs];
            const std::uint32_t amount = decoded.immediate == 0U
                    ? 32U : decoded.immediate;
            const bool negative = (source & 0x80000000U) != 0U;
            const bool carry = ((source >> (amount - 1U)) & 1U) != 0U;
            if (amount == 32U) {
                result = negative ? 0xFFFFFFFFU : 0U;
            } else {
                result = source >> amount;
                if (negative) {
                    result |= 0xFFFFFFFFU << (32U - amount);
                }
            }
            writeArmStatusFlag(state, ArmStatusFlag::Carry, carry);
            state.registers[decoded.rd] = result;
            setNz(state, result);
            return ArmThumbExecuteStatus::kExecuted;
        }
        case ArmThumbOperation::kMovImmediate:
            result = immediate;
            state.registers[decoded.rd] = result;
            setNz(state, result);
            return ArmThumbExecuteStatus::kExecuted;
        case ArmThumbOperation::kCmpImmediate:
            result = lhs - immediate;
            setSubFlags(state, lhs, immediate, result);
            return ArmThumbExecuteStatus::kExecuted;
        case ArmThumbOperation::kAddImmediate:
            result = lhs + immediate;
            setAddFlags(state, lhs, immediate, result);
            state.registers[decoded.rd] = result;
            return ArmThumbExecuteStatus::kExecuted;
        case ArmThumbOperation::kSubImmediate:
            result = lhs - immediate;
            setSubFlags(state, lhs, immediate, result);
            state.registers[decoded.rd] = result;
            return ArmThumbExecuteStatus::kExecuted;
        case ArmThumbOperation::kAndRegister:
            result = lhs & state.registers[decoded.rs];
            state.registers[decoded.rd] = result;
            setNz(state, result);
            return ArmThumbExecuteStatus::kExecuted;
        case ArmThumbOperation::kEorRegister:
            result = lhs ^ state.registers[decoded.rs];
            state.registers[decoded.rd] = result;
            setNz(state, result);
            return ArmThumbExecuteStatus::kExecuted;
        case ArmThumbOperation::kOrrRegister:
            result = lhs | state.registers[decoded.rs];
            state.registers[decoded.rd] = result;
            setNz(state, result);
            return ArmThumbExecuteStatus::kExecuted;
        case ArmThumbOperation::kBicRegister:
            result = lhs & ~state.registers[decoded.rs];
            state.registers[decoded.rd] = result;
            setNz(state, result);
            return ArmThumbExecuteStatus::kExecuted;
        case ArmThumbOperation::kMvnRegister:
            result = ~state.registers[decoded.rs];
            state.registers[decoded.rd] = result;
            setNz(state, result);
            return ArmThumbExecuteStatus::kExecuted;
        case ArmThumbOperation::kLslRegister:
        case ArmThumbOperation::kLsrRegister:
        case ArmThumbOperation::kAsrRegister:
        case ArmThumbOperation::kRorRegister: {
            const std::uint32_t source = lhs;
            const std::uint32_t amount = state.registers[decoded.rs] & 0xFFU;
            if (amount == 0U) {
                result = source;
            } else if (decoded.operation == ArmThumbOperation::kLslRegister) {
                if (amount < 32U) {
                    writeArmStatusFlag(state, ArmStatusFlag::Carry,
                            ((source >> (32U - amount)) & 1U) != 0U);
                    result = source << amount;
                } else if (amount == 32U) {
                    writeArmStatusFlag(state, ArmStatusFlag::Carry,
                            (source & 1U) != 0U);
                    result = 0U;
                } else {
                    writeArmStatusFlag(state, ArmStatusFlag::Carry, false);
                    result = 0U;
                }
            } else if (decoded.operation == ArmThumbOperation::kLsrRegister) {
                if (amount < 32U) {
                    writeArmStatusFlag(state, ArmStatusFlag::Carry,
                            ((source >> (amount - 1U)) & 1U) != 0U);
                    result = source >> amount;
                } else if (amount == 32U) {
                    writeArmStatusFlag(state, ArmStatusFlag::Carry,
                            (source >> 31U) != 0U);
                    result = 0U;
                } else {
                    writeArmStatusFlag(state, ArmStatusFlag::Carry, false);
                    result = 0U;
                }
            } else if (decoded.operation == ArmThumbOperation::kAsrRegister) {
                const bool negative = (source & 0x80000000U) != 0U;
                if (amount < 32U) {
                    writeArmStatusFlag(state, ArmStatusFlag::Carry,
                            ((source >> (amount - 1U)) & 1U) != 0U);
                    result = source >> amount;
                    if (negative) result |= 0xFFFFFFFFU << (32U - amount);
                } else {
                    writeArmStatusFlag(state, ArmStatusFlag::Carry, negative);
                    result = negative ? 0xFFFFFFFFU : 0U;
                }
            } else {
                const std::uint32_t rotate = amount & 31U;
                if (rotate == 0U) {
                    writeArmStatusFlag(state, ArmStatusFlag::Carry,
                            (source >> 31U) != 0U);
                    result = source;
                } else {
                    result = (source >> rotate) | (source << (32U - rotate));
                    writeArmStatusFlag(state, ArmStatusFlag::Carry,
                            (result >> 31U) != 0U);
                }
            }
            state.registers[decoded.rd] = result;
            setNz(state, result);
            return ArmThumbExecuteStatus::kExecuted;
        }
        case ArmThumbOperation::kAdcRegister: {
            const bool carryIn = readArmStatusFlag(state, ArmStatusFlag::Carry);
            const std::uint64_t wide = static_cast<std::uint64_t>(lhs)
                    + static_cast<std::uint64_t>(state.registers[decoded.rs])
                    + (carryIn ? 1U : 0U);
            result = static_cast<std::uint32_t>(wide);
            setNz(state, result);
            writeArmStatusFlag(state, ArmStatusFlag::Carry, (wide >> 32U) != 0U);
            const std::int64_t signedWide =
                    static_cast<std::int64_t>(static_cast<std::int32_t>(lhs))
                    + static_cast<std::int64_t>(static_cast<std::int32_t>(state.registers[decoded.rs]))
                    + (carryIn ? 1 : 0);
            writeArmStatusFlag(state, ArmStatusFlag::Overflow,
                    signedWide > 2147483647LL || signedWide < -2147483648LL);
            state.registers[decoded.rd] = result;
            return ArmThumbExecuteStatus::kExecuted;
        }
        case ArmThumbOperation::kSbcRegister: {
            const bool carryIn = readArmStatusFlag(state, ArmStatusFlag::Carry);
            const std::uint32_t borrow = carryIn ? 0U : 1U;
            const std::uint64_t subtrahend =
                    static_cast<std::uint64_t>(state.registers[decoded.rs]) + borrow;
            result = lhs - static_cast<std::uint32_t>(subtrahend);
            setNz(state, result);
            writeArmStatusFlag(state, ArmStatusFlag::Carry,
                    static_cast<std::uint64_t>(lhs) >= subtrahend);
            const std::int64_t signedWide =
                    static_cast<std::int64_t>(static_cast<std::int32_t>(lhs))
                    - static_cast<std::int64_t>(static_cast<std::int32_t>(state.registers[decoded.rs]))
                    - borrow;
            writeArmStatusFlag(state, ArmStatusFlag::Overflow,
                    signedWide > 2147483647LL || signedWide < -2147483648LL);
            state.registers[decoded.rd] = result;
            return ArmThumbExecuteStatus::kExecuted;
        }
        case ArmThumbOperation::kTstRegister:
            setNz(state, lhs & state.registers[decoded.rs]);
            return ArmThumbExecuteStatus::kExecuted;
        case ArmThumbOperation::kNegRegister:
            result = 0U - state.registers[decoded.rs];
            setSubFlags(state, 0U, state.registers[decoded.rs], result);
            state.registers[decoded.rd] = result;
            return ArmThumbExecuteStatus::kExecuted;
        case ArmThumbOperation::kCmpRegister:
            result = lhs - state.registers[decoded.rs];
            setSubFlags(state, lhs, state.registers[decoded.rs], result);
            return ArmThumbExecuteStatus::kExecuted;
        case ArmThumbOperation::kCmnRegister:
            result = lhs + state.registers[decoded.rs];
            setAddFlags(state, lhs, state.registers[decoded.rs], result);
            return ArmThumbExecuteStatus::kExecuted;
        case ArmThumbOperation::kMulRegister:
            result = lhs * state.registers[decoded.rs];
            state.registers[decoded.rd] = result;
            setNz(state, result);
            return ArmThumbExecuteStatus::kExecuted;
    }

    return ArmThumbExecuteStatus::kUnsupported;
}

}  // namespace cyber3ds
