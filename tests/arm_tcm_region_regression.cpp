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
    return 0;
}
