#pragma once

#include "cxi_process_image_planner.h"

#include <cstdint>
#include <limits>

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

    std::uint64_t codeBytes = 0U;
    std::uint64_t segmentReserved = 0U;
    for (std::size_t i = 0U; i < plan.segments.size(); ++i) {
        const CxiCodeSegment& segment = plan.segments[i];
        const std::uint64_t expectedReserved =
            static_cast<std::uint64_t>(segment.pageCount) * 0x1000U;
        if ((segment.byteSize == 0U) != (segment.pageCount == 0U) ||
            segment.reservedBytes != expectedReserved ||
            segment.byteSize > segment.reservedBytes ||
            (segment.byteSize != 0U &&
             (segment.virtualAddress == 0U ||
              (segment.virtualAddress & 0xFFFU) != 0U)) ||
            static_cast<std::uint64_t>(segment.virtualAddress) +
                segment.reservedBytes > 0x100000000ULL ||
            codeBytes > std::numeric_limits<std::uint64_t>::max() -
                segment.byteSize ||
            segmentReserved > std::numeric_limits<std::uint64_t>::max() -
                segment.reservedBytes)
            return CxiGuestProcessDescriptorStatus::kInvalidPlan;
        codeBytes += segment.byteSize;
        segmentReserved += segment.reservedBytes;
        if (segment.reservedBytes == 0U) continue;
        const std::uint64_t end =
            static_cast<std::uint64_t>(segment.virtualAddress) +
            segment.reservedBytes;
        for (std::size_t j = 0U; j < i; ++j) {
            const CxiCodeSegment& previous = plan.segments[j];
            if (previous.reservedBytes == 0U) continue;
            const std::uint64_t previousEnd =
                static_cast<std::uint64_t>(previous.virtualAddress) +
                previous.reservedBytes;
            if (segment.virtualAddress < previousEnd &&
                previous.virtualAddress < end)
                return CxiGuestProcessDescriptorStatus::kInvalidPlan;
        }
    }
    if (codeBytes != plan.expandedCodeBytes ||
        segmentReserved > std::numeric_limits<std::uint64_t>::max() -
            plan.stackSizeBytes ||
        segmentReserved + plan.stackSizeBytes >
            std::numeric_limits<std::uint64_t>::max() - plan.bssSizeBytes ||
        plan.totalReservedBytes != segmentReserved +
            plan.stackSizeBytes + plan.bssSizeBytes)
        return CxiGuestProcessDescriptorStatus::kInvalidPlan;

    const CxiCodeSegment& data = plan.segments[2U];
    if (plan.bssSizeBytes != 0U &&
        (data.byteSize == 0U ||
         plan.bssSizeBytes > data.reservedBytes - data.byteSize ||
         static_cast<std::uint64_t>(data.virtualAddress) + data.byteSize >
             std::numeric_limits<std::uint32_t>::max()))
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
