#pragma once
#include "arm_memory_bus.h"
#include "cxi_process_image_planner.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace cyber3ds {

// Caller-owned, already populated page-sized backing for each segment.
// This maps only the three image segments; stack, MMU and instruction-fetch
// permissions are not implemented here. Backing must outlive the bus.
struct CxiSegmentBacking {
    std::uint8_t* data{nullptr};
    std::size_t size{0U};
};

// Build a fresh bus and publish it only if every segment can be mapped.
// No guest address is converted to a host pointer. The caller must populate
// the backing (including zeroing BSS and page padding) before calling.
inline bool mapCxiSegments(const CxiProcessImagePlan& plan,
        const std::array<CxiSegmentBacking, 3U>& backing,
        ArmMemoryBus& out) noexcept {
    // Compression describes the source file, not the already staged backing.
    std::size_t first = plan.segments.size();
    for (std::size_t i = 0; i < plan.segments.size(); ++i) {
        const auto& s = plan.segments[i];
        const std::uint64_t bytes = static_cast<std::uint64_t>(s.pageCount) * 0x1000U;
        if (bytes != s.reservedBytes || s.byteSize > bytes ||
            ((s.byteSize == 0U) != (s.pageCount == 0U))) return false;
        if (bytes == 0U) {
            if (backing[i].data != nullptr || backing[i].size != 0U) return false;
            continue;
        }
        if (s.virtualAddress == 0U || (s.virtualAddress & 0xFFFU) != 0U ||
            bytes > 0x100000000ULL - s.virtualAddress ||
            bytes > std::numeric_limits<std::size_t>::max() ||
            backing[i].data == nullptr || backing[i].size != bytes) return false;
        if (first == plan.segments.size()) first = i;
    }
    if (first == plan.segments.size()) return false;
    const auto& primary = plan.segments[first];
    ArmMemoryBus candidate(backing[first].data, backing[first].size, nullptr,
                           0U, primary.virtualAddress, first == 2U);
    if (candidate.sizeBytes() != backing[first].size) return false;
    std::array<ArmMemoryBus::BankMapping, 2U> mappings{};
    std::size_t count = 0U;
    for (std::size_t i = first + 1U; i < plan.segments.size(); ++i) {
        if (backing[i].size == 0U) continue;
        mappings[count++] = {backing[i].data, backing[i].size,
                             plan.segments[i].virtualAddress, i == 2U};
    }
    if (!candidate.mapBanksAtomically(mappings, count)) return false;
    out = candidate;
    return true;
}

 
// Maps the image segments and a caller-owned stack region into a fresh bus.
// The stack base is explicit: this layer does not guess a platform virtual
// address. Backing must remain alive for the lifetime of the returned bus.
inline bool mapCxiSegmentsWithStack(const CxiProcessImagePlan& plan,
        const std::array<CxiSegmentBacking, 3U>& backing,
        CxiSegmentBacking stackBacking, std::uint32_t stackBase,
        ArmMemoryBus& out) noexcept {
    if (plan.stackSizeBytes == 0U ||
        (plan.stackSizeBytes & 0x0FU) != 0U ||
        (stackBase & 0xFFFU) != 0U ||
        stackBacking.data == nullptr ||
        stackBacking.size != plan.stackSizeBytes ||
        static_cast<std::uint64_t>(stackBase) + plan.stackSizeBytes >
            std::numeric_limits<std::uint32_t>::max())
        return false;

    const std::uint64_t stackEnd =
        static_cast<std::uint64_t>(stackBase) + plan.stackSizeBytes;
    for (const auto& segment : plan.segments) {
        if (segment.reservedBytes == 0U) continue;
        const std::uint64_t segmentStart = segment.virtualAddress;
        const std::uint64_t segmentEnd =
            segmentStart + segment.reservedBytes;
        if (stackBase < segmentEnd && segmentStart < stackEnd)
            return false;
    }

    ArmMemoryBus candidate(nullptr, 0U);
    if (!mapCxiSegments(plan, backing, candidate) ||
        !candidate.mapBank(stackBacking.data, stackBacking.size,
                          stackBase, true))
        return false;
    out = candidate;
    return true;
}

} // namespace cyber3ds
