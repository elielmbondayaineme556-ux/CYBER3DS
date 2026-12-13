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
    writeArmStatusFlag(state, ArmStatusFlag::Carry,
                       (wide >> 32U) != 0U);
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
    }

    return ArmThumbExecuteStatus::kUnsupported;
}

}  // namespace cyber3ds
