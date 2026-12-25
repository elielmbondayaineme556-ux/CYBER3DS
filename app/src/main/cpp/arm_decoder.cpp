#include "arm_decoder.h"

namespace cyber3ds {
namespace {

DecodedArmInstruction rejected(ArmDecodeStatus status) noexcept {
    return {status, ArmDataOperation::kAnd, 0, 0, 0, 0, 0, 0, false, false};
}

bool mapOperation(std::uint8_t opcode, ArmDataOperation* operation) noexcept {
    switch (opcode) {
        case 0: *operation = ArmDataOperation::kAnd; return true;
        case 1: *operation = ArmDataOperation::kEor; return true;
        case 2: *operation = ArmDataOperation::kSub; return true;
        case 3: *operation = ArmDataOperation::kRsb; return true;
        case 4: *operation = ArmDataOperation::kAdd; return true;
        case 5: *operation = ArmDataOperation::kAdc; return true;
        case 6: *operation = ArmDataOperation::kSbc; return true;
        case 7: *operation = ArmDataOperation::kRsc; return true;
        case 8: *operation = ArmDataOperation::kTst; return true;
        case 9: *operation = ArmDataOperation::kTeq; return true;
        case 10: *operation = ArmDataOperation::kCmp; return true;
        case 11: *operation = ArmDataOperation::kCmn; return true;
        case 12: *operation = ArmDataOperation::kOrr; return true;
        case 13: *operation = ArmDataOperation::kMov; return true;
        case 14: *operation = ArmDataOperation::kBic; return true;
        case 15: *operation = ArmDataOperation::kMvn; return true;
        default: return false;
    }
}

}  // namespace

DecodedArmInstruction decodeArmA32(std::uint32_t word,
                                   CpuTarget target) noexcept {
    if (target != CpuTarget::kArm9 && target != CpuTarget::kArm11) {
        return rejected(ArmDecodeStatus::kUnsupportedTarget);
    }

    const auto condition = static_cast<std::uint8_t>((word >> 28U) & 0x0FU);
    if (condition == 0x0FU) {
        return rejected(ArmDecodeStatus::kInvalidCondition);
    }

    const std::uint8_t format = static_cast<std::uint8_t>((word >> 25U) & 0x07U);
    const bool immediate = format == 0x01U;
    // Register-specified shifts require bit 7 clear (bit 4 set).
    // Other encodings in this space include multiply and miscellaneous instructions.
    const bool register_operand = format == 0x00U &&
            ((word & 0x00000010U) == 0U || (word & 0x00000080U) == 0U);
    if (!immediate && !register_operand) {
        return rejected(ArmDecodeStatus::kUnsupportedEncoding);
    }

    const auto opcode = static_cast<std::uint8_t>((word >> 21U) & 0x0FU);
    ArmDataOperation operation{};
    if (!mapOperation(opcode, &operation)) {
        return rejected(ArmDecodeStatus::kUnsupportedEncoding);
    }

    const bool setFlags = ((word >> 20U) & 1U) != 0U;
    const bool testOperation = operation == ArmDataOperation::kTst ||
            operation == ArmDataOperation::kTeq;
    if (testOperation && (!setFlags || ((word >> 12U) & 0x0FU) != 0U)) {
        return rejected(ArmDecodeStatus::kUnsupportedEncoding);
    }
    if ((operation == ArmDataOperation::kCmp || operation == ArmDataOperation::kCmn) &&
        (!setFlags || ((word >> 12U) & 0x0FU) != 0U)) {
        return rejected(ArmDecodeStatus::kUnsupportedEncoding);
    }
    if ((operation == ArmDataOperation::kMov || operation == ArmDataOperation::kMvn) &&
        ((word >> 16U) & 0x0FU) != 0U) {
        return rejected(ArmDecodeStatus::kUnsupportedEncoding);
    }

    const auto rn = static_cast<std::uint8_t>((word >> 16U) & 0x0FU);
    const auto rd = static_cast<std::uint8_t>((word >> 12U) & 0x0FU);
    const auto operand2 = static_cast<std::uint16_t>(word & 0x0FFFU);
    const auto rm = static_cast<std::uint8_t>(word & 0x0FU);
    const auto rotate = static_cast<std::uint8_t>((word >> 8U) & 0x0FU);

    return {ArmDecodeStatus::kDecoded, operation, condition, rn, rd, rm,
            rotate, operand2, immediate, setFlags};
}


DecodedArmInstruction decodeArmA32(std::uint32_t word,
                                   const ArmCpuProfile& profile) noexcept {
    ArmCpuProfile expected{};
    if (!armCpuProfileForTarget(profile.target, &expected) ||
        profile.architecture != expected.architecture) {
        return rejected(ArmDecodeStatus::kUnsupportedTarget);
    }
    return decodeArmA32(word, profile.target);
}

}  // namespace cyber3ds
