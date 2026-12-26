#include "arm_tcm_region.h"
#include <cassert>
#include <cstddef>
#include <cstdint>

using namespace cyber3ds;

int main() {
    Arm946TcmRegion region{};
    assert(configureArm946TcmRegion(0x20000008U, 4096U,
           Arm946TcmKind::kData, region) == Arm946TcmRegionStatus::kConfigured);
    assert(region.contains(0x20000000U, 8192U));
    assert(region.contains(0x20001FFFU, 1U));
    assert(!region.contains(0x20001FFFU, 2U));
    assert(!region.contains(0x1FFFFFFFU, 1U));
    assert(!region.contains(0x20000000U, 0U));
    std::size_t offset = 123U;
    assert(region.resolvePhysicalOffset(0x20001000U, 4U, offset));
    assert(offset == 0U);
    offset = 123U;
    assert(!region.resolvePhysicalOffset(0x20000FFFU, 2U, offset));
    assert(offset == 123U);
    assert(configureArm946TcmRegion(0x20000009U, 4096U,
           Arm946TcmKind::kData, region) == Arm946TcmRegionStatus::kInvalidReservedBits);
    assert(configureArm946TcmRegion(0x20001008U, 4096U,
           Arm946TcmKind::kData, region) == Arm946TcmRegionStatus::kBaseMisaligned);
    assert(configureArm946TcmRegion(0x20000008U, 4095U,
           Arm946TcmKind::kData, region) == Arm946TcmRegionStatus::kInvalidPhysicalSize);
    assert(configureArm946TcmRegion(0x00000008U, 4096U,
           Arm946TcmKind::kData, region) == Arm946TcmRegionStatus::kDataBaseMustBeNonzero);
    assert(configureArm946TcmRegion(0x20000008U, 4096U,
           Arm946TcmKind::kInstruction, region) == Arm946TcmRegionStatus::kInstructionBaseMustBeZero);
    assert(configureArm946TcmRegion(0x00000008U, 4096U,
           Arm946TcmKind::kInstruction, region) == Arm946TcmRegionStatus::kConfigured);
    // Failed configuration must leave the previous valid region intact.
    const Arm946TcmRegion saved = region;
    assert(configureArm946TcmRegion(0x00000000U, 4096U,
           Arm946TcmKind::kInstruction, region) == Arm946TcmRegionStatus::kInvalidSizeEncoding);
    assert(region.registerValue == saved.registerValue);
    assert(region.baseAddress == saved.baseAddress);
    assert(region.visibleSizeBytes == saved.visibleSizeBytes);
    assert(region.physicalSizeBytes == saved.physicalSizeBytes);
    assert(region.kind == saved.kind);
    // Check a window ending at the top of the 32-bit address space.
    assert(configureArm946TcmRegion(0xFFFFF006U, 4096U,
           Arm946TcmKind::kData, region) == Arm946TcmRegionStatus::kConfigured);
    assert(region.contains(0xFFFFFFFFU, 1U));
    assert(!region.contains(0xFFFFFFFFU, 2U));
    const Arm946TcmRegion beforeInvalidKind = region;
    assert(configureArm946TcmRegion(0x00000008U, 4096U,
           static_cast<Arm946TcmKind>(255U), region) == Arm946TcmRegionStatus::kInvalidKind);
    assert(region.kind == beforeInvalidKind.kind);
    assert(region.registerValue == beforeInvalidKind.registerValue);
    assert(region.baseAddress == beforeInvalidKind.baseAddress);
    assert(region.visibleSizeBytes == beforeInvalidKind.visibleSizeBytes);
    assert(region.physicalSizeBytes == beforeInvalidKind.physicalSizeBytes);
    return 0;
}
