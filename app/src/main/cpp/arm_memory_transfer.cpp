#include "arm_memory_transfer.h"
#include "arm_condition_state.h"
#include <limits>
namespace cyber3ds {
namespace {
ArmMemoryTransferResult rejected(ArmMemoryTransferStatus status) noexcept {
    return {status, 0U, 0U, false};
}
}
ArmMemoryTransferResult executeArmA32MemoryTransfer(
        std::uint32_t word, CpuTarget target, ArmCpuState& state,
        ArmMemoryBus& memory) noexcept {
    if (target != CpuTarget::kArm9 && target != CpuTarget::kArm11)
        return rejected(ArmMemoryTransferStatus::kUnsupportedTarget);
    const std::uint8_t condition = static_cast<std::uint8_t>((word >> 28U) & 0x0FU);
    if (condition == 0x0FU)
        return rejected(ArmMemoryTransferStatus::kUnsupportedEncoding);
    const bool singleTransfer = ((word >> 26U) & 0x03U) == 0x01U;
    const bool registerOffset = ((word >> 25U) & 1U) != 0U;
    const bool preIndexed = ((word >> 24U) & 1U) != 0U;
    const bool byteTransfer = ((word >> 22U) & 1U) != 0U;
    const bool writeBack = ((word >> 21U) & 1U) != 0U;
    if (!singleTransfer || !preIndexed || byteTransfer || writeBack)
        return rejected(ArmMemoryTransferStatus::kUnsupportedEncoding);

    const std::uint8_t rn = static_cast<std::uint8_t>((word >> 16U) & 0x0FU);
    const std::uint8_t rd = static_cast<std::uint8_t>((word >> 12U) & 0x0FU);
    if (rn == kArmProgramCounter || rd == kArmProgramCounter)
        return rejected(ArmMemoryTransferStatus::kInvalidRegister);
    if (!evaluateArmConditionForState(condition, state))
        return rejected(ArmMemoryTransferStatus::kConditionFailed);

    std::uint32_t base = 0U;
    std::uint32_t transferValue = 0U;
    if (!readArmRegister(state, rn, base))
        return rejected(ArmMemoryTransferStatus::kInvalidRegister);

    std::uint32_t offset = word & 0x0FFFU;
    if (registerOffset) {
        // Initial register-offset subset: Rm with LSL #0 only.
        // Shifted register offsets are rejected until their shifter is implemented.
        if ((word & 0x00000FF0U) != 0U)
            return rejected(ArmMemoryTransferStatus::kUnsupportedEncoding);
        const std::uint8_t rm = static_cast<std::uint8_t>(word & 0x0FU);
        if (rm == kArmProgramCounter ||
            !readArmRegister(state, rm, offset))
            return rejected(ArmMemoryTransferStatus::kInvalidRegister);
    }

    const bool addOffset = ((word >> 23U) & 1U) != 0U;
    std::uint32_t address = 0U;
    if (addOffset) {
        if (base > std::numeric_limits<std::uint32_t>::max() - offset)
            return rejected(ArmMemoryTransferStatus::kAddressOverflow);
        address = base + offset;
    } else {
        if (base < offset)
            return rejected(ArmMemoryTransferStatus::kAddressOverflow);
        address = base - offset;
    }
    const bool load = ((word >> 20U) & 1U) != 0U;
    if ((address & 0x03U) != 0U)
        return {ArmMemoryTransferStatus::kUnalignedAddress, address, 0U, load};
    if (load) {
        if (!memory.read32(address, transferValue))
            return {ArmMemoryTransferStatus::kMemoryOutOfRange, address, 0U, true};
        if (!writeArmRegister(state, rd, transferValue))
            return {ArmMemoryTransferStatus::kInvalidRegister, address, 0U, true};
    } else {
        if (!readArmRegister(state, rd, transferValue))
            return {ArmMemoryTransferStatus::kInvalidRegister, address, 0U, false};
        if (!memory.write32(address, transferValue))
            return {ArmMemoryTransferStatus::kMemoryOutOfRange, address, transferValue, false};
    }
    return {ArmMemoryTransferStatus::kExecuted, address, transferValue, load};
}
}  // namespace cyber3ds
