#pragma once

#include "bounded_reader.h"
#include "backward_lz_decompressor.h"
#include "cxi_process_image_planner.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>

namespace cyber3ds {

struct CxiLoadedSegment {
    std::uint32_t virtualAddress{0U};
    std::uint32_t byteSize{0U};
    std::size_t imageOffsetBytes{0U};
};

struct CxiLoadedProcessImage {
    std::array<CxiLoadedSegment, 3U> segments{};
    std::size_t codeBytes{0U};
    std::size_t bssOffsetBytes{0U};
    std::size_t bssBytes{0U};
    std::uint32_t bssVirtualAddress{0U};
};

enum class CxiImageLoadStatus : std::uint8_t {
    kLoaded, kInvalidInput, kInsufficientScratch, kInsufficientDestination,
    kSizeOverflow, kReadFailure
};

// Stages the uncompressed .code payload and zero-initialized BSS into caller-
// owned buffers. This is not a guest virtual-memory mapper or process launcher.
// Scratch makes destination publication atomic with respect to read failures.
inline CxiImageLoadStatus loadPlannedCxiImage(
        const CxiProcessImagePlan& plan, const BoundedReader& code,
        std::uint8_t* scratch, std::size_t scratchCapacity,
        std::uint8_t* destination, std::size_t destinationCapacity,
        CxiLoadedProcessImage& out) noexcept {
    if (!code.valid() || scratch == nullptr || destination == nullptr ||
        code.sizeBytes() == 0U)
        return CxiImageLoadStatus::kInvalidInput;

    const std::uintptr_t scratchAddress =
        reinterpret_cast<std::uintptr_t>(scratch);
    const std::uintptr_t destinationAddress =
        reinterpret_cast<std::uintptr_t>(destination);
    if ((scratchCapacity != 0U &&
         scratchCapacity - 1U > UINTPTR_MAX - scratchAddress) ||
        (destinationCapacity != 0U &&
         destinationCapacity - 1U > UINTPTR_MAX - destinationAddress))
        return CxiImageLoadStatus::kInvalidInput;
    if (scratchCapacity != 0U && destinationCapacity != 0U) {
        const bool overlaps = scratchAddress <= destinationAddress
            ? destinationAddress - scratchAddress < scratchCapacity
            : scratchAddress - destinationAddress < destinationCapacity;
        if (overlaps) return CxiImageLoadStatus::kInvalidInput;
    }

    std::uint64_t declaredCodeBytes = 0U;
    std::uint64_t declaredReservedBytes = 0U;
    for (std::size_t i = 0U; i < plan.segments.size(); ++i) {
        const CxiCodeSegment& segment = plan.segments[i];
        const std::uint64_t expectedReserved =
            static_cast<std::uint64_t>(segment.pageCount) * 0x1000U;
        if ((segment.byteSize == 0U) != (segment.pageCount == 0U) ||
            segment.byteSize > segment.reservedBytes ||
            segment.reservedBytes != expectedReserved ||
            (segment.byteSize != 0U &&
             (segment.virtualAddress == 0U ||
              (segment.virtualAddress & 0xFFFU) != 0U)) ||
            (segment.reservedBytes != 0U &&
             static_cast<std::uint64_t>(segment.virtualAddress) +
                 segment.reservedBytes > 0x100000000ULL))
            return CxiImageLoadStatus::kInvalidInput;

        if (segment.reservedBytes != 0U) {
            const std::uint64_t start = segment.virtualAddress;
            const std::uint64_t end = start + segment.reservedBytes;
            for (std::size_t j = 0U; j < i; ++j) {
                const CxiCodeSegment& previous = plan.segments[j];
                if (previous.reservedBytes == 0U) continue;
                const std::uint64_t previousStart = previous.virtualAddress;
                const std::uint64_t previousEnd =
                    previousStart + previous.reservedBytes;
                if (start < previousEnd && previousStart < end)
                    return CxiImageLoadStatus::kInvalidInput;
            }
        }

        if (declaredCodeBytes > std::numeric_limits<std::uint64_t>::max() -
                                    segment.byteSize ||
            declaredReservedBytes >
                std::numeric_limits<std::uint64_t>::max() -
                    segment.reservedBytes)
            return CxiImageLoadStatus::kSizeOverflow;
        declaredCodeBytes += segment.byteSize;
        declaredReservedBytes += segment.reservedBytes;
    }
    if (plan.stackSizeBytes == 0U ||
        (plan.stackSizeBytes & 0x0FU) != 0U ||
        declaredReservedBytes >
            std::numeric_limits<std::uint64_t>::max() - plan.stackSizeBytes ||
        declaredReservedBytes + plan.stackSizeBytes >
            std::numeric_limits<std::uint64_t>::max() - plan.bssSizeBytes ||
        plan.totalReservedBytes != declaredReservedBytes +
            plan.stackSizeBytes + plan.bssSizeBytes)
        return CxiImageLoadStatus::kInvalidInput;

    if (declaredCodeBytes > std::numeric_limits<std::size_t>::max() ||
        declaredCodeBytes != plan.expandedCodeBytes)
        return CxiImageLoadStatus::kInvalidInput;
    const std::size_t codeBytes = static_cast<std::size_t>(declaredCodeBytes);
    const std::size_t sourceCodeBytes = code.sizeBytes();
    if ((!plan.compressedCode && sourceCodeBytes != codeBytes) ||
        (plan.compressedCode && sourceCodeBytes >= codeBytes))
        return CxiImageLoadStatus::kInvalidInput;
    if (codeBytes > scratchCapacity)
        return CxiImageLoadStatus::kInsufficientScratch;
    if (plan.bssSizeBytes > std::numeric_limits<std::size_t>::max() - codeBytes)
        return CxiImageLoadStatus::kSizeOverflow;
    const std::size_t bssBytes = plan.bssSizeBytes;
    const CxiCodeSegment& dataSegment = plan.segments[2U];
    if (bssBytes != 0U &&
        (dataSegment.byteSize == 0U ||
         dataSegment.byteSize > dataSegment.reservedBytes ||
         bssBytes > dataSegment.reservedBytes - dataSegment.byteSize ||
         dataSegment.virtualAddress >
             std::numeric_limits<std::uint32_t>::max() - dataSegment.byteSize))
        return CxiImageLoadStatus::kInvalidInput;
    const std::size_t totalBytes = codeBytes + bssBytes;
    if (totalBytes > destinationCapacity)
        return CxiImageLoadStatus::kInsufficientDestination;
    if (plan.totalReservedBytes != 0U &&
        totalBytes > plan.totalReservedBytes)
        return CxiImageLoadStatus::kInvalidInput;

    if (!code.read(0U, scratch, sourceCodeBytes))
        return CxiImageLoadStatus::kReadFailure;
    if (plan.compressedCode) {
        std::size_t decodedBytes = 0U;
        const BackwardLzStatus decodeStatus = decompressBackwardLz(
            scratch, sourceCodeBytes, scratch, scratchCapacity, decodedBytes);
        if (decodeStatus != BackwardLzStatus::kDecompressed ||
            decodedBytes != codeBytes)
            return CxiImageLoadStatus::kInvalidInput;
    }

    CxiLoadedProcessImage candidate{};
    std::size_t offset = 0U;
    for (std::size_t i = 0U; i < plan.segments.size(); ++i) {
        candidate.segments[i] = CxiLoadedSegment{
            plan.segments[i].virtualAddress, plan.segments[i].byteSize, offset};
        offset += plan.segments[i].byteSize;
    }
    candidate.codeBytes = codeBytes;
    candidate.bssOffsetBytes = codeBytes;
    candidate.bssBytes = bssBytes;
    candidate.bssVirtualAddress = bssBytes == 0U ? 0U :
        dataSegment.virtualAddress + dataSegment.byteSize;

    // No destination or output state changes until all validation and reads pass.
    std::memcpy(destination, scratch, codeBytes);
    if (bssBytes != 0U) std::memset(destination + codeBytes, 0, bssBytes);
    out = candidate;
    return CxiImageLoadStatus::kLoaded;
}

} // namespace cyber3ds
