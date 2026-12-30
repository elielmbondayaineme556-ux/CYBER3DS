#include "arm_memory_transfer.h"
#include "arm_condition_state.h"
#include <limits>
namespace cyber3ds {
namespace {
ArmMemoryTransferResult rejected(ArmMemoryTransferStatus status) noexcept {
    return {status, 0U, 0U, false};
}
}
template <typename Memory>
ArmMemoryTransferResult executeTransfer(
        std::uint32_t word, CpuTarget target, ArmCpuState& state,
        Memory& memory) noexcept {
    if (target != CpuTarget::kArm9 && target != CpuTarget::kArm11)
        return rejected(ArmMemoryTransferStatus::kUnsupportedTarget);
    const std::uint8_t condition = static_cast<std::uint8_t>((word >> 28U) & 0x0FU);
    if (condition == 0x0FU)
        return rejected(ArmMemoryTransferStatus::kUnsupportedEncoding);
    // Bounded A32 extra load/store subset: LDRH/STRH/LDRSB/LDRSH.
    if ((word & 0x0E000090U) == 0x00000090U) {
        const bool pre = (word & (1U << 24U)) != 0U;
        const bool up = (word & (1U << 23U)) != 0U;
        const bool immediate = (word & (1U << 22U)) != 0U;
        const bool writeBack = (word & (1U << 21U)) != 0U;
        const bool load = (word & (1U << 20U)) != 0U;
        const unsigned kind = (word >> 5U) & 3U;
        const auto rn = static_cast<std::uint8_t>((word >> 16U) & 15U);
        const auto rd = static_cast<std::uint8_t>((word >> 12U) & 15U);
        if ((!pre && writeBack) || kind == 0U || rn == kArmProgramCounter ||
            rd == kArmProgramCounter || (!load && kind != 1U))
            return rejected(ArmMemoryTransferStatus::kUnsupportedEncoding);
        if (!evaluateArmConditionForState(condition, state))
            return rejected(ArmMemoryTransferStatus::kConditionFailed);
        std::uint32_t base = 0U;
        if (!readArmRegister(state, rn, base))
            return rejected(ArmMemoryTransferStatus::kInvalidRegister);
        std::uint32_t offset = 0U;
        if (immediate) {
            offset = ((word >> 4U) & 0xF0U) | (word & 0x0FU);
        } else {
            if ((word & 0x0F00U) != 0U)
                return rejected(ArmMemoryTransferStatus::kUnsupportedEncoding);
            const auto rm = static_cast<std::uint8_t>(word & 15U);
            if (rm == kArmProgramCounter || !readArmRegister(state, rm, offset))
                return rejected(ArmMemoryTransferStatus::kInvalidRegister);
        }
        const bool updateBase = !pre || writeBack;
        if (updateBase && rn == rd)
            return rejected(ArmMemoryTransferStatus::kUnsupportedEncoding);
        std::uint32_t adjusted = 0U;
        if (up) {
            if (base > std::numeric_limits<std::uint32_t>::max() - offset)
                return rejected(ArmMemoryTransferStatus::kAddressOverflow);
            adjusted = base + offset;
        } else {
            if (base < offset)
                return rejected(ArmMemoryTransferStatus::kAddressOverflow);
            adjusted = base - offset;
        }
        const std::uint32_t address = pre ? adjusted : base;
        const bool halfword = kind == 1U || kind == 3U;
        if (halfword && (address & 1U) != 0U)
            return {ArmMemoryTransferStatus::kUnalignedAddress, address, 0U, load};
        std::uint32_t value = 0U;
        if (load) {
            if (kind == 2U) {
                std::uint8_t byte = 0U;
                if (!memory.read8(address, byte))
                    return {ArmMemoryTransferStatus::kMemoryOutOfRange, address, 0U, true};
                value = (byte & 0x80U) ? (0xFFFFFF00U | byte) : byte;
            } else {
                std::uint16_t half = 0U;
                if (!memory.read16(address, half))
                    return {ArmMemoryTransferStatus::kMemoryOutOfRange, address, 0U, true};
                value = kind == 3U && (half & 0x8000U)
                        ? (0xFFFF0000U | half) : half;
            }
            if (!writeArmRegister(state, rd, value))
                return {ArmMemoryTransferStatus::kInvalidRegister, address, 0U, true};
        } else {
            if (!readArmRegister(state, rd, value))
                return {ArmMemoryTransferStatus::kInvalidRegister, address, 0U, false};
            if (!memory.write16(address, static_cast<std::uint16_t>(value)))
                return {ArmMemoryTransferStatus::kMemoryOutOfRange, address, value, false};
        }
        if (updateBase && !writeArmRegister(state, rn, adjusted))
            return {ArmMemoryTransferStatus::kInvalidRegister, address, value, load};
        return {ArmMemoryTransferStatus::kExecuted, address, value, load};
    }
    // Bounded LDM/STM subset: ascending register order, no PC, no user bank.
    if (((word >> 25U) & 7U) == 4U) {
        const bool loadMultiple = (word & (1U << 20U)) != 0U;
        const bool pre = (word & (1U << 24U)) != 0U;
        const bool up = (word & (1U << 23U)) != 0U;
        const bool wb = (word & (1U << 21U)) != 0U;
        const unsigned rn = (word >> 16U) & 15U;
        const unsigned list = word & 0xFFFFU;
        if ((word & (1U << 22U)) || !list ||
            (list & 0x8000U) || rn == 15U || (wb && (list & (1U << rn))))
            return rejected(ArmMemoryTransferStatus::kUnsupportedEncoding);
        if (!evaluateArmConditionForState(condition, state))
            return rejected(ArmMemoryTransferStatus::kConditionFailed);
        std::uint32_t base = 0U;
        if (!readArmRegister(state, static_cast<std::uint8_t>(rn), base))
            return rejected(ArmMemoryTransferStatus::kInvalidRegister);
        if (base & 3U) return {ArmMemoryTransferStatus::kUnalignedAddress, base, 0U, true};
        unsigned count = 0U;
        for (unsigned i = 0; i < 15U; ++i) if (list & (1U << i)) ++count;
        const std::uint32_t size = count * 4U;
        // Compute the first and last accessed byte independently from the
        // optional writeback value. Without W, a valid final word at the
        // top/bottom of the 32-bit address space must not be rejected merely
        // because the post-transfer base would wrap.
        const std::uint64_t base64 = base;
        const std::uint64_t startDelta = up
                ? (pre ? 4U : 0U)
                : (pre ? size : size - 4U);
        std::uint64_t start64 = 0U;
        if (up) {
            start64 = base64 + startDelta;
        } else {
            if (base64 < startDelta)
                return rejected(ArmMemoryTransferStatus::kAddressOverflow);
            start64 = base64 - startDelta;
        }
        const std::uint64_t lastByte = start64 + size - 1U;
        if (start64 > 0xFFFFFFFFULL || lastByte > 0xFFFFFFFFULL)
            return rejected(ArmMemoryTransferStatus::kAddressOverflow);
        std::uint32_t end = base;
        if (wb) {
            if (up) {
                if (base64 + size > 0xFFFFFFFFULL)
                    return rejected(ArmMemoryTransferStatus::kAddressOverflow);
                end = base + size;
            } else {
                if (base64 < size)
                    return rejected(ArmMemoryTransferStatus::kAddressOverflow);
                end = base - size;
            }
        }
        const std::uint32_t start = static_cast<std::uint32_t>(start64);
        std::uint32_t values[15]{};
        unsigned n = 0U;
        if (!loadMultiple) {
            for (unsigned i = 0; i < 15U; ++i) {
                if (!(list & (1U << i))) continue;
                if (!memory.canWrite32(start + n * 4U))
                    return {ArmMemoryTransferStatus::kMemoryOutOfRange, start, 0U, false};
                readArmRegister(state, static_cast<std::uint8_t>(i), values[n++]);
            }
            for (unsigned i = 0; i < n; ++i) memory.write32(start + i * 4U, values[i]);
            if (wb) writeArmRegister(state, static_cast<std::uint8_t>(rn), end);
            return {ArmMemoryTransferStatus::kExecuted, start, values[0], false};
        }
        for (unsigned i = 0; i < 15U; ++i) {
            if (!(list & (1U << i))) continue;
            if (!memory.read32(start + n * 4U, values[n]))
                return {ArmMemoryTransferStatus::kMemoryOutOfRange, start, 0U, true};
            ++n;
        }
        n = 0U;
        for (unsigned i = 0; i < 15U; ++i) {
            if (list & (1U << i))
                writeArmRegister(state, static_cast<std::uint8_t>(i), values[n++]);
        }
        if (wb) writeArmRegister(state, static_cast<std::uint8_t>(rn), end);
        return {ArmMemoryTransferStatus::kExecuted, start, values[0], true};
    }
    const bool singleTransfer = ((word >> 26U) & 0x03U) == 0x01U;
    const bool registerOffset = ((word >> 25U) & 1U) != 0U;
    const bool preIndexed = ((word >> 24U) & 1U) != 0U;
    const bool addOffset = ((word >> 23U) & 1U) != 0U;
    const bool byteTransfer = ((word >> 22U) & 1U) != 0U;
    const bool writeBack = ((word >> 21U) & 1U) != 0U;
    const bool load = ((word >> 20U) & 1U) != 0U;
    // P=0,W=1 denotes the unprivileged transfer variant, not ordinary post-indexing.
    if (!singleTransfer || (!preIndexed && writeBack))
        return rejected(ArmMemoryTransferStatus::kUnsupportedEncoding);

    const std::uint8_t rn = static_cast<std::uint8_t>((word >> 16U) & 0x0FU);
    const std::uint8_t rd = static_cast<std::uint8_t>((word >> 12U) & 0x0FU);
    // R15 as base is supported only for immediate, pre-indexed loads
    // without writeback. R15 stores and loads into PC remain unsupported.
    const bool literalLoad = rn == kArmProgramCounter && load &&
            !registerOffset && preIndexed && !writeBack;
    if ((rn == kArmProgramCounter && !literalLoad) || rd == kArmProgramCounter)
        return rejected(ArmMemoryTransferStatus::kInvalidRegister);
    if (!evaluateArmConditionForState(condition, state))
        return rejected(ArmMemoryTransferStatus::kConditionFailed);

    std::uint32_t base = 0U;
    std::uint32_t transferValue = 0U;
    if (literalLoad) {
        // R15 stores the current A32 instruction address; the architectural
        // value used as a base is that address plus eight.
        const std::uint32_t pc = state.registers[kArmProgramCounter];
        if (pc > std::numeric_limits<std::uint32_t>::max() - 8U)
            return rejected(ArmMemoryTransferStatus::kAddressOverflow);
        base = pc + 8U;
    } else if (!readArmRegister(state, rn, base)) {
        return rejected(ArmMemoryTransferStatus::kInvalidRegister);
    }

    std::uint32_t offset = word & 0x0FFFU;
    if (registerOffset) {
        // A32 single transfers allow immediate shifts, not register shifts.
        const std::uint8_t rm = static_cast<std::uint8_t>(word & 0x0FU);
        const unsigned type = (word >> 5U) & 3U;
        const unsigned amount = (word >> 7U) & 31U;
        if ((word & 0x10U) != 0U)
            return rejected(ArmMemoryTransferStatus::kUnsupportedEncoding);
        if (rm == kArmProgramCounter || !readArmRegister(state, rm, offset))
            return rejected(ArmMemoryTransferStatus::kInvalidRegister);
        if (type == 0U) {
            offset <<= amount;
        } else if (type == 1U) {
            offset = amount == 0U ? 0U : offset >> amount;
        } else if (type == 2U) {
            const bool negative = (offset & 0x80000000U) != 0U;
            if (amount == 0U) offset = negative ? 0xFFFFFFFFU : 0U;
            else {
                offset >>= amount;
                if (negative) offset |= 0xFFFFFFFFU << (32U - amount);
            }
        } else if (amount == 0U) {
            const bool carry = readArmStatusFlag(state, ArmStatusFlag::Carry);
            offset = (carry ? 0x80000000U : 0U) | (offset >> 1U);
        } else {
            offset = (offset >> amount) | (offset << (32U - amount));
        }
    }

    // Post-indexed transfers always update Rn. Pre-indexed transfers update it
    // only when W=1. Reject base/destination overlap for this bounded subset.
    const bool updateBase = !preIndexed || writeBack;
    if (updateBase && rn == rd)
        return rejected(ArmMemoryTransferStatus::kUnsupportedEncoding);

    std::uint32_t adjustedBase = 0U;
    if (addOffset) {
        if (base > std::numeric_limits<std::uint32_t>::max() - offset)
            return rejected(ArmMemoryTransferStatus::kAddressOverflow);
        adjustedBase = base + offset;
    } else {
        if (base < offset)
            return rejected(ArmMemoryTransferStatus::kAddressOverflow);
        adjustedBase = base - offset;
    }
    const std::uint32_t address = preIndexed ? adjustedBase : base;

    if (!byteTransfer && (address & 0x03U) != 0U)
        return {ArmMemoryTransferStatus::kUnalignedAddress, address, 0U, load};
    if (load) {
        if (byteTransfer) {
            std::uint8_t byteValue = 0U;
            if (!memory.read8(address, byteValue))
                return {ArmMemoryTransferStatus::kMemoryOutOfRange, address, 0U, true};
            transferValue = byteValue;
        } else if (!memory.read32(address, transferValue)) {
            return {ArmMemoryTransferStatus::kMemoryOutOfRange, address, 0U, true};
        }
        if (!writeArmRegister(state, rd, transferValue))
            return {ArmMemoryTransferStatus::kInvalidRegister, address, 0U, true};
    } else {
        if (!readArmRegister(state, rd, transferValue))
            return {ArmMemoryTransferStatus::kInvalidRegister, address, 0U, false};
        const bool stored = byteTransfer
                ? memory.write8(address, static_cast<std::uint8_t>(transferValue & 0xFFU))
                : memory.write32(address, transferValue);
        if (!stored)
            return {ArmMemoryTransferStatus::kMemoryOutOfRange, address, transferValue, false};
    }
    if (updateBase && !writeArmRegister(state, rn, adjustedBase))
        return {ArmMemoryTransferStatus::kInvalidRegister, address, transferValue, load};
    return {ArmMemoryTransferStatus::kExecuted, address, transferValue, load};
}
namespace {
struct TcmDataAccess {
    ArmTcmBusReadView& reads;
    ArmTcmBusWriteView& writes;
    bool read8(std::uint32_t a, std::uint8_t& v) noexcept { return reads.read8(ArmTcmAccessKind::kData, a, v); }
    bool read16(std::uint32_t a, std::uint16_t& v) noexcept { return reads.read16(ArmTcmAccessKind::kData, a, v); }
    bool read32(std::uint32_t a, std::uint32_t& v) noexcept { return reads.read32(ArmTcmAccessKind::kData, a, v); }
    bool write8(std::uint32_t a, std::uint8_t v) noexcept { return writes.write8(a, v); }
    bool write16(std::uint32_t a, std::uint16_t v) noexcept { return writes.write16(a, v); }
    bool write32(std::uint32_t a, std::uint32_t v) noexcept { return writes.write32(a, v); }
    bool canWrite32(std::uint32_t a) const noexcept { return writes.canWrite32(a); }
};
}
namespace {
struct CxiPolicyMemory final {
    ArmMemoryBus& memory;
    const CxiProcessAccessPolicy& policy;
    bool denied{false};
    bool allowed(std::uint32_t address, std::size_t width, CxiGuestAccess access) noexcept {
        if (policy.allows(address, width, access)) return true;
        denied = true;
        return false;
    }
    bool read8(std::uint32_t a, std::uint8_t& v) noexcept { return allowed(a, 1U, CxiGuestAccess::kRead) && memory.read8(a, v); }
    bool read16(std::uint32_t a, std::uint16_t& v) noexcept { return allowed(a, 2U, CxiGuestAccess::kRead) && memory.read16(a, v); }
    bool read32(std::uint32_t a, std::uint32_t& v) noexcept { return allowed(a, 4U, CxiGuestAccess::kRead) && memory.read32(a, v); }
    bool write8(std::uint32_t a, std::uint8_t v) noexcept { return allowed(a, 1U, CxiGuestAccess::kWrite) && memory.write8(a, v); }
    bool write16(std::uint32_t a, std::uint16_t v) noexcept { return allowed(a, 2U, CxiGuestAccess::kWrite) && memory.write16(a, v); }
    bool write32(std::uint32_t a, std::uint32_t v) noexcept { return allowed(a, 4U, CxiGuestAccess::kWrite) && memory.write32(a, v); }
    bool canWrite32(std::uint32_t a) noexcept { return allowed(a, 4U, CxiGuestAccess::kWrite) && memory.canWrite32(a); }
};
}
ArmMemoryTransferResult executeArmA32MemoryTransfer(
        std::uint32_t word, CpuTarget target, ArmCpuState& state,
        ArmMemoryBus& memory, const CxiProcessAccessPolicy& policy) noexcept {
    CxiPolicyMemory guarded{memory, policy};
    auto result = executeTransfer(word, target, state, guarded);
    if (guarded.denied && result.status == ArmMemoryTransferStatus::kMemoryOutOfRange)
        result.status = ArmMemoryTransferStatus::kAccessDenied;
    return result;
}
ArmMemoryTransferResult executeArmA32MemoryTransfer(
        std::uint32_t word, CpuTarget target, ArmCpuState& state,
        ArmMemoryBus& memory) noexcept {
    return executeTransfer(word, target, state, memory);
}
ArmMemoryTransferResult executeArmA32TcmMemoryTransfer(
        std::uint32_t word, CpuTarget target, ArmCpuState& state,
        ArmTcmBusReadView& reads, ArmTcmBusWriteView& writes) noexcept {
    TcmDataAccess memory{reads, writes};
    return executeTransfer(word, target, state, memory);
}
}  // namespace cyber3ds
