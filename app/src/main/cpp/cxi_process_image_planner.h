#pragma once

#include "cxi_executable_inspector.h"
#include "backward_lz_decompressor.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace cyber3ds {

struct CxiCodeSegment {
    std::uint32_t virtualAddress{0U};
    std::uint32_t pageCount{0U};
    std::uint32_t byteSize{0U};
    std::uint64_t reservedBytes{0U};
};

struct CxiProcessImagePlan {
    std::array<CxiCodeSegment, 3U> segments{}; // text, rodata, data
    std::uint32_t stackSizeBytes{0U};
    std::uint32_t bssSizeBytes{0U};
    std::uint64_t totalReservedBytes{0U};
    bool compressedCode{false};
    std::uint32_t expandedCodeBytes{0U};
};

enum class CxiProcessPlanStatus : std::uint8_t {
    kValid, kInvalidViews, kReadFailure, kUnsupportedCompressedCode,
    kInvalidSegment, kOverlappingSegments, kCodeSizeMismatch, kInvalidStack
};

inline std::uint32_t readCxiPlanLe32(const std::uint8_t* p) noexcept {
    return static_cast<std::uint32_t>(p[0]) |
           (static_cast<std::uint32_t>(p[1]) << 8U) |
           (static_cast<std::uint32_t>(p[2]) << 16U) |
           (static_cast<std::uint32_t>(p[3]) << 24U);
}

// Metadata-only virtual layout validation. It allocates no memory and creates
// no process. Compressed .code expansion is checked against segment metadata.
inline CxiProcessPlanStatus planReadableCxiProcess(
        const CxiExecutableViews& executable,
        CxiProcessImagePlan& out) noexcept {
    constexpr std::uint64_t kPageSize = 0x1000U;
    if (!executable.code.valid() ||
        !executable.exHeader.systemControlInfo.valid() ||
        executable.exHeader.systemControlInfo.sizeBytes() < 0x200U)
        return CxiProcessPlanStatus::kInvalidViews;

    std::array<std::uint8_t, 0x40U> sci{};
    if (!executable.exHeader.systemControlInfo.read(0U, sci.data(), sci.size()))
        return CxiProcessPlanStatus::kReadFailure;

    CxiProcessImagePlan candidate{};
    candidate.compressedCode = (sci[0x0DU] & 0x01U) != 0U;

    constexpr std::array<std::size_t, 3U> kOffsets{{0x10U, 0x20U, 0x30U}};
    std::uint64_t total = 0U;
    std::uint64_t codeBytes = 0U;
    for (std::size_t i = 0U; i < kOffsets.size(); ++i) {
        const std::size_t offset = kOffsets[i];
        CxiCodeSegment segment{};
        segment.virtualAddress = readCxiPlanLe32(sci.data() + offset);
        segment.pageCount = readCxiPlanLe32(sci.data() + offset + 4U);
        segment.byteSize = readCxiPlanLe32(sci.data() + offset + 8U);

        if ((segment.pageCount == 0U) != (segment.byteSize == 0U) ||
            (segment.byteSize != 0U &&
             (segment.virtualAddress == 0U ||
              (segment.virtualAddress & (kPageSize - 1U)) != 0U)))
            return CxiProcessPlanStatus::kInvalidSegment;

        if (segment.pageCount != 0U) {
            segment.reservedBytes =
                static_cast<std::uint64_t>(segment.pageCount) * kPageSize;
            if (segment.byteSize > segment.reservedBytes ||
                segment.reservedBytes > 0x100000000ULL ||
                static_cast<std::uint64_t>(segment.virtualAddress) +
                    segment.reservedBytes > 0x100000000ULL ||
                total > std::numeric_limits<std::uint64_t>::max() -
                    segment.reservedBytes)
                return CxiProcessPlanStatus::kInvalidSegment;
            total += segment.reservedBytes;
            codeBytes += segment.byteSize;
        }
        candidate.segments[i] = segment;
    }

    for (std::size_t i = 0U; i < candidate.segments.size(); ++i) {
        const auto& a = candidate.segments[i];
        if (a.reservedBytes == 0U) continue;
        const std::uint64_t aEnd =
            static_cast<std::uint64_t>(a.virtualAddress) + a.reservedBytes;
        for (std::size_t j = i + 1U; j < candidate.segments.size(); ++j) {
            const auto& b = candidate.segments[j];
            if (b.reservedBytes == 0U) continue;
            const std::uint64_t bEnd =
                static_cast<std::uint64_t>(b.virtualAddress) + b.reservedBytes;
            if (a.virtualAddress < bEnd && b.virtualAddress < aEnd)
                return CxiProcessPlanStatus::kOverlappingSegments;
        }
    }

    if (codeBytes > std::numeric_limits<std::uint32_t>::max())
        return CxiProcessPlanStatus::kCodeSizeMismatch;
    if (candidate.compressedCode) {
        if (executable.code.sizeBytes() < 8U)
            return CxiProcessPlanStatus::kCodeSizeMismatch;
        std::array<std::uint8_t, 8U> footer{};
        const std::uint64_t footerOffset = executable.code.sizeBytes() - footer.size();
        if (!executable.code.read(footerOffset, footer.data(), footer.size()))
            return CxiProcessPlanStatus::kReadFailure;
        const std::uint32_t extra = readBackwardLzLe32(footer.data() + 4U);
        if (executable.code.sizeBytes() > std::numeric_limits<std::uint32_t>::max() ||
            extra > std::numeric_limits<std::uint32_t>::max() - executable.code.sizeBytes() ||
            executable.code.sizeBytes() + extra != codeBytes)
            return CxiProcessPlanStatus::kCodeSizeMismatch;
    } else if (codeBytes != executable.code.sizeBytes()) {
        return CxiProcessPlanStatus::kCodeSizeMismatch;
    }
    candidate.expandedCodeBytes = static_cast<std::uint32_t>(codeBytes);

    candidate.stackSizeBytes = readCxiPlanLe32(sci.data() + 0x1CU);
    candidate.bssSizeBytes = readCxiPlanLe32(sci.data() + 0x3CU);
    // Match the loader: BSS follows initialized data within reserved pages.
    const auto& data = candidate.segments[2U];
    if (candidate.bssSizeBytes != 0U &&
        (data.byteSize == 0U || data.byteSize > data.reservedBytes ||
         candidate.bssSizeBytes > data.reservedBytes - data.byteSize ||
         static_cast<std::uint64_t>(data.virtualAddress) + data.byteSize >
             std::numeric_limits<std::uint32_t>::max()))
        return CxiProcessPlanStatus::kInvalidSegment;
    if (candidate.stackSizeBytes == 0U ||
        (candidate.stackSizeBytes & 0x0FU) != 0U)
        return CxiProcessPlanStatus::kInvalidStack;
    if (total > std::numeric_limits<std::uint64_t>::max() -
                    candidate.stackSizeBytes ||
        total + candidate.stackSizeBytes >
                    std::numeric_limits<std::uint64_t>::max() -
                    candidate.bssSizeBytes)
        return CxiProcessPlanStatus::kInvalidSegment;

    candidate.totalReservedBytes =
        total + candidate.stackSizeBytes + candidate.bssSizeBytes;
    out = candidate;
    return CxiProcessPlanStatus::kValid;
}

} // namespace cyber3ds
