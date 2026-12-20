#include "arm_thumb_decoder.h"

namespace cyber3ds {
namespace {

DecodedArmThumbInstruction unsupported() noexcept {
    return {ArmThumbDecodeStatus::kUnsupported,
            ArmThumbOperation::kLslImmediate, 0U, 0U, 0U};
}

}  // namespace

DecodedArmThumbInstruction decodeArmThumbInstruction(
        std::uint16_t instruction) noexcept {
    const std::uint16_t format = static_cast<std::uint16_t>(instruction >> 11U);
    const auto rd = static_cast<std::uint8_t>(instruction & 0x07U);

    if (format == 0U || format == 1U || format == 2U) {
        const ArmThumbOperation operation = format == 0U
                ? ArmThumbOperation::kLslImmediate
                : (format == 1U ? ArmThumbOperation::kLsrImmediate
                                : ArmThumbOperation::kAsrImmediate);
        return {ArmThumbDecodeStatus::kDecoded, operation, rd,
                static_cast<std::uint8_t>((instruction >> 3U) & 0x07U),
                static_cast<std::uint8_t>((instruction >> 6U) & 0x1FU)};
    }

    // Thumb format 4: selected register ALU operations.
    if ((instruction & 0xFC00U) == 0x4000U) {
        const unsigned alu = (instruction >> 6U) & 0x0FU;
        ArmThumbOperation operation;
        switch (alu) {
            case 0U: operation = ArmThumbOperation::kAndRegister; break;
            case 1U: operation = ArmThumbOperation::kEorRegister; break;
            case 2U: operation = ArmThumbOperation::kLslRegister; break;
            case 3U: operation = ArmThumbOperation::kLsrRegister; break;
            case 4U: operation = ArmThumbOperation::kAsrRegister; break;
            case 5U: operation = ArmThumbOperation::kAdcRegister; break;
            case 6U: operation = ArmThumbOperation::kSbcRegister; break;
            case 7U: operation = ArmThumbOperation::kRorRegister; break;
            case 8U: operation = ArmThumbOperation::kTstRegister; break;
            case 9U: operation = ArmThumbOperation::kNegRegister; break;
            case 10U: operation = ArmThumbOperation::kCmpRegister; break;
            case 11U: operation = ArmThumbOperation::kCmnRegister; break;
            case 12U: operation = ArmThumbOperation::kOrrRegister; break;
            case 13U: operation = ArmThumbOperation::kMulRegister; break;
            case 14U: operation = ArmThumbOperation::kBicRegister; break;
            case 15U: operation = ArmThumbOperation::kMvnRegister; break;
            default: return unsupported();
        }
        return {ArmThumbDecodeStatus::kDecoded, operation,
                static_cast<std::uint8_t>(instruction & 7U),
                static_cast<std::uint8_t>((instruction >> 3U) & 7U), 0U};
    }

    if (format >= 4U && format <= 7U) {
        const auto operation = static_cast<ArmThumbOperation>(format - 1U);
        return {ArmThumbDecodeStatus::kDecoded, operation,
                static_cast<std::uint8_t>((instruction >> 8U) & 0x07U),
                0U, static_cast<std::uint8_t>(instruction & 0xFFU)};
    }

    return unsupported();
}

}  // namespace cyber3ds
