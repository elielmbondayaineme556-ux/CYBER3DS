#pragma once

#include "three_dsx_inspector.h"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace cyber3ds {

enum class ThreeDsxLoadStatus : std::uint8_t {
    kLoaded,
    kInvalidOutputBuffer,
    kInsufficientCapacity,
    kInvalidFile
};

struct ThreeDsxSegmentBuffers {
    std::uint8_t* code{nullptr};
    std::size_t codeCapacity{0U};
    std::uint8_t* readOnly{nullptr};
    std::size_t readOnlyCapacity{0U};
    std::uint8_t* data{nullptr};
    std::size_t dataCapacity{0U};
};

// Copies the three loadable 3DSX segments into caller-owned, non-overlapping
// buffers. The source file and destination buffers must not overlap.
// Relocations are deliberately not applied by this first-stage loader.
inline ThreeDsxLoadStatus loadThreeDsxSegments(
        const std::uint8_t* bytes, std::size_t length,
        const ThreeDsxSegmentBuffers& buffers,
        ThreeDsxInfo* loadedInfo = nullptr) noexcept {
    ThreeDsxInfo info{};
    if (inspectThreeDsx(bytes, length, info) != ThreeDsxStatus::kValid)
        return ThreeDsxLoadStatus::kInvalidFile;

    const std::size_t codeSize = static_cast<std::size_t>(info.codeSize);
    const std::size_t readOnlySize = static_cast<std::size_t>(info.readOnlySize);
    const std::size_t initializedDataSize = static_cast<std::size_t>(info.dataSize);
    const std::uint64_t dataMemorySize64 =
            static_cast<std::uint64_t>(info.dataSize) + info.bssSize;
    if (dataMemorySize64 > static_cast<std::uint64_t>(SIZE_MAX))
        return ThreeDsxLoadStatus::kInsufficientCapacity;
    const std::size_t dataMemorySize = static_cast<std::size_t>(dataMemorySize64);

    // Validate every destination before writing to any of them.
    if ((codeSize != 0U && buffers.code == nullptr) ||
        (readOnlySize != 0U && buffers.readOnly == nullptr) ||
        (dataMemorySize != 0U && buffers.data == nullptr))
        return ThreeDsxLoadStatus::kInvalidOutputBuffer;

    if (buffers.codeCapacity < codeSize ||
        buffers.readOnlyCapacity < readOnlySize ||
        buffers.dataCapacity < dataMemorySize)
        return ThreeDsxLoadStatus::kInsufficientCapacity;

    // memcpy requires disjoint source and destination; reject aliasing before
    // any writes, including overlapping destination segments.
    const std::uint8_t* pointers[3] = {buffers.code, buffers.readOnly, buffers.data};
    const std::size_t sizes[3] = {codeSize, readOnlySize, dataMemorySize};
    const auto overlaps = [](const std::uint8_t* a, std::size_t an,
                             const std::uint8_t* b, std::size_t bn) noexcept {
        if (an == 0U || bn == 0U) return false;
        const auto x = reinterpret_cast<std::uintptr_t>(a);
        const auto y = reinterpret_cast<std::uintptr_t>(b);
        if (an > UINTPTR_MAX - x || bn > UINTPTR_MAX - y) return true;
        return x < y + bn && y < x + an;
    };
    for (std::size_t i = 0U; i < 3U; ++i) {
        if (overlaps(bytes, length, pointers[i], sizes[i]))
            return ThreeDsxLoadStatus::kInvalidOutputBuffer;
        for (std::size_t j = i + 1U; j < 3U; ++j)
            if (overlaps(pointers[i], sizes[i], pointers[j], sizes[j]))
                return ThreeDsxLoadStatus::kInvalidOutputBuffer;
    }

    const std::size_t codeOffset =
            static_cast<std::size_t>(info.segmentPayloadOffset);
    const std::size_t readOnlyOffset = codeOffset + codeSize;
    const std::size_t dataOffset = readOnlyOffset + readOnlySize;

    std::memcpy(buffers.code, bytes + codeOffset, codeSize);
    if (readOnlySize != 0U)
        std::memcpy(buffers.readOnly, bytes + readOnlyOffset, readOnlySize);
    if (initializedDataSize != 0U)
        std::memcpy(buffers.data, bytes + dataOffset, initializedDataSize);
        if (info.bssSize != 0U)
        std::memset(buffers.data + initializedDataSize, 0, info.bssSize);

    if (loadedInfo != nullptr) *loadedInfo = info;
    return ThreeDsxLoadStatus::kLoaded;
}

} // namespace cyber3ds
