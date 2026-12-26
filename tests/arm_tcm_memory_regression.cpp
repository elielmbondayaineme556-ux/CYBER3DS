#include "arm_tcm_memory.h"
#include "arm_tcm_access.h"
#include <array>
#include <cassert>
#include <cstdint>

using namespace cyber3ds;

int main() {
    Arm946TcmRegion region{};
    // 8 KiB visible window, backed by 4 KiB of physical storage.
    assert(configureArm946TcmRegion(0x20000008U, 4096U,
           Arm946TcmKind::kData, region) == Arm946TcmRegionStatus::kConfigured);
    assert(region.visibleSizeBytes == 8192U);
    std::array<std::uint8_t, 4096> backing{};
    Arm946TcmMemory memory(backing.data(), backing.size(), region);
    assert(memory.valid());
    const std::uint8_t input[] = {11U, 22U, 33U, 44U};
    std::uint8_t output[4] = {};
    assert(memory.write(0x20000FFEU, input, 4U));
    assert(memory.read(0x20001FFEU, output, 2U));
    assert(output[0] == 11U && output[1] == 22U);
    assert(memory.read(0x20000000U, output, 2U));
    assert(output[0] == 33U && output[1] == 44U);
    const auto before = backing;
    assert(!memory.write(0x20001FFEU, input, 4U));
    assert(backing == before);
    assert(!memory.read(0x1FFFFFFFU, output, 1U));
    assert(!memory.read(0x20000000U, output, 0U));
    assert(!memory.write(0x20000000U, nullptr, 1U));
    Arm946TcmMemory invalid(backing.data(), 1U, region);
    assert(!invalid.valid());
    assert(!invalid.read(0x20000000U, output, 1U));
    // A failed write spanning the end of the visible window is atomic.
    const auto snapshot = backing;
    assert(!memory.write(0x20001FFFU, input, 2U));
    assert(backing == snapshot);
    assert(!memory.read(0xFFFFFFFFU, output, 2U));
    // Check the last byte of the visible window and its mirrored location.
    assert(memory.write(0x20001FFFU, input, 1U));
    assert(memory.read(0x20000FFFU, output, 1U));
    assert(output[0] == input[0]);
    const auto afterValidWrite = backing;
    // Reject inconsistent region descriptors even with matching backing size.
    Arm946TcmRegion malformed = region;
    malformed.baseAddress += 4096U;
    Arm946TcmMemory badBase(backing.data(), backing.size(), malformed);
    assert(!badBase.valid());
    assert(!badBase.write(0x20001000U, input, 1U));
    malformed = region;
    malformed.visibleSizeBytes *= 2U;
    Arm946TcmMemory badSize(backing.data(), backing.size(), malformed);
    assert(!badSize.valid());
    malformed = region;
    malformed.kind = static_cast<Arm946TcmKind>(255U);
    Arm946TcmMemory badKind(backing.data(), backing.size(), malformed);
    assert(!badKind.valid());
    assert(backing == afterValidWrite);
    // A backing range that wraps the host address space must be rejected.
    // This synthetic pointer is never dereferenced.
    auto* wrapping = reinterpret_cast<std::uint8_t*>(UINTPTR_MAX - 1U);
    Arm946TcmMemory wrapped(wrapping, backing.size(), region);
    assert(!wrapped.valid());
    assert(!wrapped.read(0x20000000U, output, 1U));
    assert(!wrapped.write(0x20000000U, input, 1U));
    // All four mirrors of a 16 KiB window share the same 4 KiB backing.
    Arm946TcmRegion mirrors{};
    assert(configureArm946TcmRegion(0x2000000CU, 4096U,
           Arm946TcmKind::kData, mirrors) == Arm946TcmRegionStatus::kConfigured);
    Arm946TcmMemory mirrored(backing.data(), backing.size(), mirrors);
    assert(mirrored.valid());
    for (std::uint32_t i = 0U; i < 4U; ++i) {
        assert(mirrored.write(0x20000020U + i * 4096U, input, 4U));
        for (std::uint32_t j = 0U; j < 4U; ++j) {
            assert(mirrored.read(0x20000020U + j * 4096U, output, 4U));
            for (unsigned k = 0U; k < 4U; ++k) assert(output[k] == input[k]);
        }
    }
    // A top-of-address-space window must not wrap to address zero.
    Arm946TcmRegion top{};
    assert(configureArm946TcmRegion(0xFFFFF006U, 4096U,
           Arm946TcmKind::kData, top) == Arm946TcmRegionStatus::kConfigured);
    Arm946TcmMemory topMemory(backing.data(), backing.size(), top);
    assert(topMemory.valid());
    assert(topMemory.write(0xFFFFFFFFU, input, 1U));
    assert(topMemory.read(0xFFFFFFFFU, output, 1U));
    assert(output[0] == input[0]);
    const auto topSnapshot = backing;
    assert(!topMemory.write(0xFFFFFFFFU, input, 2U));
    assert(!topMemory.read(0U, output, 1U));
    assert(backing == topSnapshot);
    // Malformed public descriptors must not wrap the guest region end.
    Arm946TcmRegion oversized = region;
    oversized.visibleSizeBytes = UINT64_MAX;
    assert(!oversized.contains(0x20000000U, 1U));
    std::size_t offset = 0U;
    assert(!oversized.resolvePhysicalOffset(0x20000000U, 1U, offset));
    // Physical offset resolution must not overflow on very large widths.
    assert(region.resolvePhysicalOffset(0x20000001U, 1U, offset));
    assert(offset == 1U);
    const auto savedOffset = offset;
    assert(!region.resolvePhysicalOffset(0x20000001U, SIZE_MAX, offset));
    assert(offset == savedOffset);
    // A mirrored access crossing a physical boundary is not a contiguous span.
    assert(!region.resolvePhysicalOffset(0x20000FFFU, 2U, offset));
    assert(offset == savedOffset);
    // Selection is independent for instruction and data accesses.
    Arm946TcmRegion ir{};
    assert(configureArm946TcmRegion(0x00000008U, 4096U,
           Arm946TcmKind::kInstruction, ir) == Arm946TcmRegionStatus::kConfigured);
    std::array<std::uint8_t, 4096> ib{};
    Arm946TcmMemory im(ib.data(), ib.size(), ir);
    using K = ArmTcmAccessKind;
    assert(selectArmTcmRead(K::kInstruction, true, true, &im, &memory, 0U, 4U) == &im);
    assert(selectArmTcmRead(K::kData, true, true, &im, &memory, 0x20000000U, 4U) == &memory);
    assert(selectArmTcmRead(K::kInstruction, false, true, &im, &memory, 0U, 4U) == nullptr);
    assert(selectArmTcmRead(K::kData, true, false, &im, &memory, 0x20000000U, 4U) == nullptr);
    assert(selectArmTcmRead(K::kData, true, true, &im, &memory, 0U, 4U) == nullptr);
    assert(selectArmTcmRead(K::kInstruction, true, true, &memory, &im, 0x20000000U, 4U) == nullptr);
    assert(selectArmTcmRead(K::kData, true, true, &im, &memory, 0x20001FFFU, 2U) == nullptr);
    assert(selectArmTcmRead(K::kData, true, true, &im, &invalid, 0x20000000U, 1U) == nullptr);
    return 0;
}
