#include "arm_cp15_decoder.h"

namespace cyber3ds {
namespace {
DecodedArmCp15Transfer rejected(ArmCp15DecodeStatus status) noexcept {
    return {status, ArmCp15TransferDirection::kWriteToCoprocessor,
            0U, 0U, 0U, 0U, 0U, 0U};
}
}

DecodedArmCp15Transfer decodeArmCp15Transfer(
        std::uint32_t word, CpuTarget target) noexcept {
    // First identify the instruction independently of the selected CPU.
    // Otherwise an unknown target would incorrectly classify every A32
    // instruction as an unsupported CP15 transfer.
    // A32 coprocessor register transfer: cond 1110 opc1 L CRn Rd coproc opc2 1 CRm.
    if ((word & 0x0F000010U) != 0x0E000010U)
        return rejected(ArmCp15DecodeStatus::kNotCp15Transfer);

    const auto coprocessor = static_cast<std::uint8_t>((word >> 8U) & 0x0FU);
    if (coprocessor != 15U)
        return rejected(ArmCp15DecodeStatus::kNotCp15Transfer);

    if (target != CpuTarget::kArm9 && target != CpuTarget::kArm11)
        return rejected(ArmCp15DecodeStatus::kUnsupportedTarget);

    const auto condition = static_cast<std::uint8_t>((word >> 28U) & 0x0FU);
    if (condition == 0x0FU)
        return rejected(ArmCp15DecodeStatus::kInvalidCondition);

    return {ArmCp15DecodeStatus::kDecoded,
            ((word >> 20U) & 1U) != 0U
                    ? ArmCp15TransferDirection::kReadFromCoprocessor
                    : ArmCp15TransferDirection::kWriteToCoprocessor,
            condition,
            static_cast<std::uint8_t>((word >> 21U) & 0x07U),
            static_cast<std::uint8_t>((word >> 16U) & 0x0FU),
            static_cast<std::uint8_t>((word >> 12U) & 0x0FU),
            static_cast<std::uint8_t>((word >> 5U) & 0x07U),
            static_cast<std::uint8_t>(word & 0x0FU)};
}

} // namespace cyber3ds
