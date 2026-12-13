#include "arm_thumb_decoder.h"

namespace cyber3ds {
namespace {
DecodedArmThumbInstruction unsupported() noexcept {
    return {ArmThumbDecodeStatus::kUnsupported, ArmThumbOperation::kLslImmediate, 0U, 0U, 0U};
}
}
DecodedArmThumbInstruction decodeArmThumbInstruction(std::uint16_t instruction) noexcept {
    const std::uint16_t format = static_cast<std::uint16_t>(instruction >> 11U);
    const auto rd = static_cast<std::uint8_t>(instruction & 0x07U);
    if (format <= 2U) {
        const ArmThumbOperation operation = format == 0U ? ArmThumbOperation::kLslImmediate
                : (format == 1U ? ArmThumbOperation::kLsrImmediate : ArmThumbOperation::kAsrImmediate);
        return {ArmThumbDecodeStatus::kDecoded, operation, rd,
                static_cast<std::uint8_t>((instruction >> 3U) & 7U),
                static_cast<std::uint8_t>((instruction >> 6U) & 0x1FU)};
    }
    if (format == 8U) {
        ArmThumbOperation operation;
        switch ((instruction >> 6U) & 0x0FU) {
            case 0U: operation = ArmThumbOperation::kAndRegister; break;
            case 1U: operation = ArmThumbOperation::kEorRegister; break;
            case 12U: operation = ArmThumbOperation::kAddRegister; break;
            case 13U: operation = ArmThumbOperation::kSubRegister; break;
            default: return unsupported();
        }
        return {ArmThumbDecodeStatus::kDecoded, operation, rd,
                static_cast<std::uint8_t>((instruction >> 3U) & 7U), 0U};
    }
    if (format >= 4U && format <= 7U) {
        const auto operation = static_cast<ArmThumbOperation>(format - 1U);
        return {ArmThumbDecodeStatus::kDecoded, operation,
                static_cast<std::uint8_t>((instruction >> 8U) & 7U), 0U,
                static_cast<std::uint8_t>(instruction & 0xFFU)};
    }
    return unsupported();
}
}  // namespace cyber3ds
