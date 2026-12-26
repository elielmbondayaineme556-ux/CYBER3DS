#include "arm_tcm_region.h"
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <initializer_list>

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
    // Reserved bits and invalid size encodings must not alter a valid window.
    const Arm946TcmRegion stable = region;
    for (std::uint32_t value : {0xFFFFF040U, 0xFFFFF000U, 0xFFFFF004U, 0xFFFFF030U}) {
        const auto status = configureArm946TcmRegion(value, 4096U,
                Arm946TcmKind::kData, region);
        assert(status != Arm946TcmRegionStatus::kConfigured);
        assert(region.kind == stable.kind);
        assert(region.registerValue == stable.registerValue);
        assert(region.baseAddress == stable.baseAddress);
        assert(region.visibleSizeBytes == stable.visibleSizeBytes);
        assert(region.physicalSizeBytes == stable.physicalSizeBytes);
    }
    // Check mirrored physical offsets and reject accesses crossing a mirror boundary.
    assert(configureArm946TcmRegion(0x2000000CU, 4096U,
           Arm946TcmKind::kData, region) == Arm946TcmRegionStatus::kConfigured);
    for (std::uint32_t i = 0; i < 4; ++i) {
        offset = 123U;
        assert(region.resolvePhysicalOffset(0x20000000U + i * 4096U + 4092U, 4U, offset));
        assert(offset == 4092U);
        offset = 123U;
        assert(!region.resolvePhysicalOffset(0x20000000U + i * 4096U + 4092U, 5U, offset));
        assert(offset == 123U);
    }
    // Exercise minimum and maximum supported visible windows.
    assert(configureArm946TcmRegion(0x00000006U, 4096U,
           Arm946TcmKind::kInstruction, region) == Arm946TcmRegionStatus::kConfigured);
    assert(region.visibleSizeBytes == 4096U);
    assert(region.contains(4095U, 1U));
    assert(!region.contains(4096U, 1U));
    assert(configureArm946TcmRegion(0x0000002EU, 4096U,
           Arm946TcmKind::kInstruction, region) == Arm946TcmRegionStatus::kConfigured);
    assert(region.visibleSizeBytes == 0x100000000ULL);
    assert(region.contains(0xFFFFFFFFU, 1U));
    assert(!region.contains(0xFFFFFFFFU, 2U));
    return 0;
}
