#include "arm_tcm_region.h"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <iostream>

int main() {
    using namespace cyber3ds;

    Arm946TcmRegion data{};
    // Data TCM: base 0x10000000, visible area 16 KB (encoding 5),
    // physical RAM 4 KB. The visible window therefore has four aliases.
    constexpr std::uint32_t dataRegister = 0x10000000U | (5U << 1U);
    assert(configureArm946TcmRegion(dataRegister, 4096U,
            Arm946TcmKind::kData, data) ==
            Arm946TcmRegionStatus::kConfigured);
    assert(data.baseAddress == 0x10000000U);
    assert(data.visibleSizeBytes == 16384U);
    assert(data.physicalSizeBytes == 4096U);
    assert(data.contains(0x10000000U, 4U));
    assert(data.contains(0x10003FFCU, 4U));
    assert(data.contains(0x10001000U, 4U));
    assert(data.contains(0x10002000U, 4U));
    assert(data.contains(0x10003000U, 4U));
    assert(!data.contains(0x10004000U, 1U));
    assert(!data.contains(0x10010000U, 1U));
    assert(!data.contains(0x0FFFFFFFU, 2U));
    assert(!data.contains(0x1000FFFFU, 2U));
    std::size_t offset = 99U;
    assert(data.resolvePhysicalOffset(0x10000010U, 4U, offset));
    assert(offset == 16U);
    assert(data.resolvePhysicalOffset(0x10001010U, 4U, offset));
    assert(offset == 16U);
    assert(data.resolvePhysicalOffset(0x10003010U, 4U, offset));
    assert(offset == 16U);
    assert(!data.resolvePhysicalOffset(0x10004000U, 4U, offset));

    // Instruction TCM is fixed at address zero.
    Arm946TcmRegion instruction{};
    constexpr std::uint32_t instructionRegister = (3U << 1U); // 4 KB
    assert(configureArm946TcmRegion(instructionRegister, 4096U,
            Arm946TcmKind::kInstruction, instruction) ==
            Arm946TcmRegionStatus::kConfigured);
    assert(instruction.baseAddress == 0U);
    assert(instruction.visibleSizeBytes == 4096U);
    assert(instruction.contains(0U, 4U));
    assert(instruction.contains(4092U, 4U));
    assert(!instruction.contains(4093U, 4U));

    // A smaller visible window exposes only a prefix of larger physical RAM.
    Arm946TcmRegion reduced{};
    constexpr std::uint32_t reducedRegister = 0x20000000U | (3U << 1U);
    assert(configureArm946TcmRegion(reducedRegister, 16384U,
            Arm946TcmKind::kData, reduced) ==
            Arm946TcmRegionStatus::kConfigured);
    assert(reduced.visibleSizeBytes == 4096U);
    assert(reduced.resolvePhysicalOffset(0x20000FFCU, 4U, offset));
    assert(offset == 4092U);
    assert(!reduced.contains(0x20001000U, 1U));

    Arm946TcmRegion unchanged{};
    assert(configureArm946TcmRegion(0x10000000U | (2U << 1U), 4096U,
            Arm946TcmKind::kData, unchanged) ==
            Arm946TcmRegionStatus::kInvalidSizeEncoding);
    assert(configureArm946TcmRegion(0x10000000U | (24U << 1U), 4096U,
            Arm946TcmKind::kData, unchanged) ==
            Arm946TcmRegionStatus::kInvalidSizeEncoding);
    assert(configureArm946TcmRegion(0x10000000U | (3U << 1U) | 1U, 4096U,
            Arm946TcmKind::kData, unchanged) ==
            Arm946TcmRegionStatus::kInvalidReservedBits);
    assert(configureArm946TcmRegion(0x10000000U | (3U << 1U) | (1U << 6U), 4096U,
            Arm946TcmKind::kData, unchanged) ==
            Arm946TcmRegionStatus::kInvalidReservedBits);
    assert(configureArm946TcmRegion(0x10001000U | (4U << 1U), 4096U,
            Arm946TcmKind::kData, unchanged) ==
            Arm946TcmRegionStatus::kBaseMisaligned);
    assert(configureArm946TcmRegion((3U << 1U), 4096U,
            Arm946TcmKind::kData, unchanged) ==
            Arm946TcmRegionStatus::kDataBaseMustBeNonzero);
    assert(configureArm946TcmRegion(0x10000000U | (3U << 1U), 4096U,
            Arm946TcmKind::kInstruction, unchanged) ==
            Arm946TcmRegionStatus::kInstructionBaseMustBeZero);
    assert(configureArm946TcmRegion(0x10000000U | (3U << 1U), 6144U,
            Arm946TcmKind::kData, unchanged) ==
            Arm946TcmRegionStatus::kInvalidPhysicalSize);
    assert(configureArm946TcmRegion(0x10000000U | (3U << 1U), 2048U,
            Arm946TcmKind::kData, unchanged) ==
            Arm946TcmRegionStatus::kInvalidPhysicalSize);

    // The largest legal area is 4 GB and therefore can only be aligned at zero.
    Arm946TcmRegion fullAddress{};
    assert(configureArm946TcmRegion((23U << 1U), 4096U,
            Arm946TcmKind::kInstruction, fullAddress) ==
            Arm946TcmRegionStatus::kConfigured);
    assert(fullAddress.visibleSizeBytes == 0x100000000ULL);
    assert(fullAddress.contains(0xFFFFFFFFU, 1U));
    assert(!fullAddress.contains(0xFFFFFFFFU, 2U));

    std::cout << "ARM946E-S TCM region tests passed\n";
    return 0;
}
