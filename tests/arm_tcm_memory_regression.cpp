#include "arm_tcm_memory.h"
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
    return 0;
}
