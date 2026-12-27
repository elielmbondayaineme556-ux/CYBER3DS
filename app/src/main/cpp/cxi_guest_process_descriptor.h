#pragma once

#include "cxi_process_image_planner.h"

#include <cstdint>

namespace cyber3ds {

// A validated launch descriptor, not a running process. The 3DS kernel
// process/thread startup contract and initial ARM11 mode are not modeled here.
struct CxiGuestProcessDescriptor {
    std::uint32_t entryPoint{0U};
    std::uint32_t textBytes{0U};
    std::uint32_t stackBytes{0U};
    std::uint32_t bssBytes{0U};
    std::uint64_t reservedBytes{0U};
};

enum class CxiGuestProcessDescriptorStatus : std::uint8_t {
    kReady, kMissingText, kInvalidEntryPoint, kInvalidStack, kInvalidPlan
};

inline CxiGuestProcessDescriptorStatus makeCxiGuestProcessDescriptor(
        const CxiProcessImagePlan& plan,
        CxiGuestProcessDescriptor& out) noexcept {
    const CxiCodeSegment& text = plan.segments[0U];
    if (text.byteSize == 0U || text.reservedBytes == 0U)
        return CxiGuestProcessDescriptorStatus::kMissingText;
    if (text.virtualAddress == 0U ||
        (text.virtualAddress & 0x3U) != 0U ||
        text.byteSize > text.reservedBytes ||
        static_cast<std::uint64_t>(text.virtualAddress) + text.byteSize >
            0x100000000ULL)
        return CxiGuestProcessDescriptorStatus::kInvalidEntryPoint;
    if (plan.stackSizeBytes == 0U || (plan.stackSizeBytes & 0xFU) != 0U)
        return CxiGuestProcessDescriptorStatus::kInvalidStack;
    if (plan.totalReservedBytes == 0U ||
        plan.expandedCodeBytes == 0U ||
        plan.totalReservedBytes < plan.stackSizeBytes ||
        plan.bssSizeBytes > plan.totalReservedBytes - plan.stackSizeBytes)
        return CxiGuestProcessDescriptorStatus::kInvalidPlan;

    CxiGuestProcessDescriptor candidate{};
    candidate.entryPoint = text.virtualAddress;
    candidate.textBytes = text.byteSize;
    candidate.stackBytes = plan.stackSizeBytes;
    candidate.bssBytes = plan.bssSizeBytes;
    candidate.reservedBytes = plan.totalReservedBytes;
    out = candidate;
    return CxiGuestProcessDescriptorStatus::kReady;
}

} // namespace cyber3ds
