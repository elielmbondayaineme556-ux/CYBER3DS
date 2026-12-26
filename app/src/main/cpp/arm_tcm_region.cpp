#include "arm_tcm_region.h"

namespace cyber3ds {
namespace {

bool isPowerOfTwo(std::uint64_t value) noexcept {
    return value != 0U && (value & (value - 1U)) == 0U;
}

} // namespace

bool Arm946TcmRegion::contains(std::uint32_t address,
                               std::size_t width) const noexcept {
    if (width == 0U || visibleSizeBytes == 0U ||
        static_cast<std::uint64_t>(width) > 0x100000000ULL - address) {
        return false;
    }
    const std::uint64_t start = address;
    const std::uint64_t end = start + width;
    const std::uint64_t regionStart = baseAddress;
    // Reject malformed descriptors rather than allowing the end to wrap.
    if (visibleSizeBytes > 0x100000000ULL - regionStart) return false;
    const std::uint64_t regionEnd = regionStart + visibleSizeBytes;
    return start >= regionStart && end <= regionEnd;
}

bool Arm946TcmRegion::resolvePhysicalOffset(
        std::uint32_t address, std::size_t width,
        std::size_t& offset) const noexcept {
    if (!contains(address, width) || physicalSizeBytes == 0U) return false;
    const std::uint64_t relative = static_cast<std::uint64_t>(address) -
                                  baseAddress;
    const std::uint64_t physicalOffset = relative % physicalSizeBytes;
    if (static_cast<std::uint64_t>(width) > physicalSizeBytes - physicalOffset ||
        physicalOffset > static_cast<std::uint64_t>(SIZE_MAX)) {
        return false;
    }
    offset = static_cast<std::size_t>(physicalOffset);
    return true;
}

Arm946TcmRegionStatus configureArm946TcmRegion(
        std::uint32_t registerValue, std::uint64_t physicalSizeBytes,
        Arm946TcmKind kind, Arm946TcmRegion& region) noexcept {
    if (kind != Arm946TcmKind::kData && kind != Arm946TcmKind::kInstruction)
        return Arm946TcmRegionStatus::kInvalidKind;
    // ARM946E-S c9,c1,0/1: [31:12] base, [5:1] area-size encoding,
    // [11:6] reserved and [0] should be zero.
    if ((registerValue & 0x00000FC1U) != 0U)
        return Arm946TcmRegionStatus::kInvalidReservedBits;

    const std::uint32_t sizeEncoding = (registerValue >> 1U) & 0x1FU;
    if (sizeEncoding < 3U || sizeEncoding > 23U)
        return Arm946TcmRegionStatus::kInvalidSizeEncoding;

    if (!isPowerOfTwo(physicalSizeBytes) ||
        physicalSizeBytes < 4096U || physicalSizeBytes > 0x100000000ULL) {
        return Arm946TcmRegionStatus::kInvalidPhysicalSize;
    }

    const std::uint64_t visibleSize = 1ULL << (sizeEncoding + 9U);
    const std::uint32_t base = registerValue & 0xFFFFF000U;
    if ((static_cast<std::uint64_t>(base) & (visibleSize - 1U)) != 0U)
        return Arm946TcmRegionStatus::kBaseMisaligned;

    if (kind == Arm946TcmKind::kInstruction && base != 0U)
        return Arm946TcmRegionStatus::kInstructionBaseMustBeZero;
    if (kind == Arm946TcmKind::kData && base == 0U)
        return Arm946TcmRegionStatus::kDataBaseMustBeNonzero;

    region.kind = kind;
    region.registerValue = registerValue;
    region.baseAddress = base;
    region.visibleSizeBytes = visibleSize;
    region.physicalSizeBytes = physicalSizeBytes;
    return Arm946TcmRegionStatus::kConfigured;
}

} // namespace cyber3ds
