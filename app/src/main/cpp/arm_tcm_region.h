#pragma once

#include <cstddef>
#include <cstdint>

namespace cyber3ds {

enum class Arm946TcmKind : std::uint8_t {
    kData = 0U,
    kInstruction = 1U
};

enum class Arm946TcmRegionStatus : std::uint8_t {
    kConfigured = 0U,
    kInvalidSizeEncoding = 1U,
    kInvalidReservedBits = 2U,
    kInvalidPhysicalSize = 3U,
    kBaseMisaligned = 4U,
    kInstructionBaseMustBeZero = 5U,
    kDataBaseMustBeNonzero = 6U,
    kInvalidKind = 7U
};

// Decoded ARM946E-S CP15 c9,c1,0/1 region window. This describes address
// selection only; it does not allocate or route TCM storage.
struct Arm946TcmRegion {
    Arm946TcmKind kind{Arm946TcmKind::kData};
    std::uint32_t registerValue{0U};
    std::uint32_t baseAddress{0U};
    std::uint64_t visibleSizeBytes{0U};
    std::uint64_t physicalSizeBytes{0U};

    bool contains(std::uint32_t address, std::size_t width) const noexcept;
    bool resolvePhysicalOffset(std::uint32_t address, std::size_t width,
                               std::size_t& offset) const noexcept;
};

Arm946TcmRegionStatus configureArm946TcmRegion(
        std::uint32_t registerValue, std::uint64_t physicalSizeBytes,
        Arm946TcmKind kind, Arm946TcmRegion& region) noexcept;

} // namespace cyber3ds
