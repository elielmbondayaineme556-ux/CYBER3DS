#pragma once

#include "three_dsx_inspector.h"
#include "three_dsx_segment_loader.h"

#include <cstddef>
#include <cstdint>
#include <limits>

namespace cyber3ds {

enum class ThreeDsxRelocationStatus : std::uint8_t {
    kApplied,
    kInvalidFile,
    kInvalidBuffers,
    kInsufficientCapacity,
    kInvalidSegmentBases,
    kUnsupportedRelocationHeader,
    kInvalidRelocationTable,
    kInvalidRelocationType,
    kTargetOutsideSegments,
    kRelativeOffsetOutOfRange,
    kOverlappingRelocations
};

struct ThreeDsxSegmentBases {
    std::uint32_t code{0U};
    std::uint32_t readOnly{0U};
    std::uint32_t data{0U};
};

inline bool threeDsxAlignPage(std::uint32_t size, std::uint64_t& aligned) noexcept {
    const std::uint64_t value = size;
    aligned = (value + 0xFFFULL) & ~0xFFFULL;
    return aligned >= value;
}

inline bool threeDsxRangesOverlap(std::uintptr_t a, std::size_t aSize,
                                  std::uintptr_t b, std::size_t bSize) noexcept {
    if (aSize == 0U || bSize == 0U) return false;
    if (a > std::numeric_limits<std::uintptr_t>::max() - aSize ||
        b > std::numeric_limits<std::uintptr_t>::max() - bSize)
        return true;
    return a < b + bSize && b < a + aSize;
}

inline void writeThreeDsxLe32(std::uint8_t* p, std::uint32_t value) noexcept {
    p[0] = static_cast<std::uint8_t>(value);
    p[1] = static_cast<std::uint8_t>(value >> 8U);
    p[2] = static_cast<std::uint8_t>(value >> 16U);
    p[3] = static_cast<std::uint8_t>(value >> 24U);
}

struct ThreeDsxRelocationDiagnostic {
    std::uint32_t segment{0U}, word{0U}, raw{0U}, imageOffset{0U};
};

struct ThreeDsxRelocationContext {
    const std::uint8_t* file;
    const ThreeDsxInfo* info;
    ThreeDsxSegmentBuffers buffers;
    ThreeDsxSegmentBases bases;
    std::uint64_t alignedSizes[3];
    std::uint32_t logicalSizes[3];
    std::uint32_t segmentBases[3];
    ThreeDsxRelocationDiagnostic* diagnostic;
};

inline bool threeDsxTranslateOffset(const ThreeDsxRelocationContext& c,
                                    std::uint32_t imageOffset,
                                    std::uint32_t& address) noexcept {
    const std::uint64_t codeEnd = c.alignedSizes[0];
    const std::uint64_t readOnlyEnd = codeEnd + c.alignedSizes[1];
    const std::uint64_t imageEnd = readOnlyEnd + c.alignedSizes[2];
    std::size_t segment = 0U;
    std::uint64_t local = 0U;
    if (imageOffset < codeEnd) {
        segment = 0U;
        local = imageOffset;
    } else if (imageOffset < readOnlyEnd) {
        segment = 1U;
        local = static_cast<std::uint64_t>(imageOffset) - codeEnd;
    } else if (imageOffset < imageEnd) {
        segment = 2U;
        local = static_cast<std::uint64_t>(imageOffset) - readOnlyEnd;
    } else {
        return false;
    }
    // A relocation may legally refer to the one-past-end address of a segment
    // (for example, an end pointer). Keep it within the page-aligned mapping.
    if (local > c.logicalSizes[segment]) return false;
    const std::uint64_t translated =
            static_cast<std::uint64_t>(c.segmentBases[segment]) + local;
    if (translated > std::numeric_limits<std::uint32_t>::max()) return false;
    address = static_cast<std::uint32_t>(translated);
    return true;
}

inline ThreeDsxRelocationStatus threeDsxWalkRelocationTable(
        const ThreeDsxRelocationContext& c, std::size_t segment,
        std::uint64_t tableOffset, std::uint32_t entryCount,
        std::size_t relocationKind, bool apply) noexcept {
    const std::uint32_t segmentSize = c.logicalSizes[segment];
    const std::uint32_t wordCount = segmentSize / 4U;
    std::uint64_t wordCursor = 0U;
    std::uint64_t cursor = tableOffset;
    std::uint64_t tableEnd = cursor + static_cast<std::uint64_t>(entryCount) * 4U;
    if (tableEnd > c.info->minimumFileSize) return ThreeDsxRelocationStatus::kInvalidRelocationTable;

    for (std::uint32_t entry = 0U; entry < entryCount; ++entry) {
        const std::uint16_t skip = readLe16(c.file + cursor);
        const std::uint16_t patch = readLe16(c.file + cursor + 2U);
        cursor += 4U;
        wordCursor += skip;
        if (wordCursor > wordCount || patch > wordCount - wordCursor)
            return ThreeDsxRelocationStatus::kInvalidRelocationTable;

        for (std::uint16_t p = 0U; p < patch; ++p) {
            const std::uint64_t byteOffset = (wordCursor + p) * 4U;
            std::uint8_t* segmentBytes = segment == 0U ? c.buffers.code :
                    (segment == 1U ? c.buffers.readOnly : c.buffers.data);
            const std::uint32_t oldValue = readLe32(segmentBytes + byteOffset);
            const std::uint32_t subtype = oldValue >> 28U;
            const std::uint32_t imageOffset = oldValue & 0x0FFFFFFFU;
            std::uint32_t targetAddress = 0U;
            if (!threeDsxTranslateOffset(c, imageOffset, targetAddress)) {
                if (c.diagnostic != nullptr) {
                    *c.diagnostic = {static_cast<std::uint32_t>(segment),
                        static_cast<std::uint32_t>(wordCursor + p), oldValue, imageOffset};
                }
                return ThreeDsxRelocationStatus::kTargetOutsideSegments;
            }

            std::uint32_t patchedValue = targetAddress;
            if (relocationKind == 0U) {
                if (subtype != 0U) return ThreeDsxRelocationStatus::kInvalidRelocationType;
            } else {
                if (subtype > 1U) return ThreeDsxRelocationStatus::kInvalidRelocationType;
                const std::uint64_t patchAddress64 =
                        static_cast<std::uint64_t>(c.segmentBases[segment]) + byteOffset;
                if (patchAddress64 > std::numeric_limits<std::uint32_t>::max())
                    return ThreeDsxRelocationStatus::kInvalidSegmentBases;
                const std::int64_t difference =
                        static_cast<std::int64_t>(targetAddress) -
                        static_cast<std::int64_t>(patchAddress64);
                if (subtype == 0U) {
                    if (difference < -2147483648LL || difference > 2147483647LL)
                        return ThreeDsxRelocationStatus::kRelativeOffsetOutOfRange;
                    patchedValue = static_cast<std::uint32_t>(
                            static_cast<std::int32_t>(difference));
                } else {
                    if (difference < -1073741824LL || difference > 1073741823LL)
                        return ThreeDsxRelocationStatus::kRelativeOffsetOutOfRange;
                    patchedValue = static_cast<std::uint32_t>(difference) & 0x7FFFFFFFU;
                }
            }
            if (apply) writeThreeDsxLe32(segmentBytes + byteOffset, patchedValue);
        }
        wordCursor += patch;
    }
    return ThreeDsxRelocationStatus::kApplied;
}

// Both tables visit words in increasing order. Merge their patch ranges
// without allocating memory; call only after both tables have been validated.
inline bool threeDsxRelocationsOverlap(const std::uint8_t* bytes,
        std::uint64_t first, std::uint32_t firstCount,
        std::uint64_t second, std::uint32_t secondCount) noexcept {
    std::uint64_t firstWord = 0U, secondWord = 0U;
    std::uint32_t i = 0U, j = 0U;
    while (i < firstCount && j < secondCount) {
        const std::uint16_t firstSkip = readLe16(bytes + first);
        const std::uint16_t firstPatch = readLe16(bytes + first + 2U);
        const std::uint16_t secondSkip = readLe16(bytes + second);
        const std::uint16_t secondPatch = readLe16(bytes + second + 2U);
        const std::uint64_t a = firstWord + firstSkip;
        const std::uint64_t b = secondWord + secondSkip;
        if (firstPatch == 0U) {
            firstWord = a; first += 4U; ++i;
        } else if (secondPatch == 0U) {
            secondWord = b; second += 4U; ++j;
        } else if (a + firstPatch <= b) {
            firstWord = a + firstPatch; first += 4U; ++i;
        } else if (b + secondPatch <= a) {
            secondWord = b + secondPatch; second += 4U; ++j;
        } else {
            return true;
        }
    }
    return false;
}

// Applies the first two standard 3DSX relocation tables (absolute, relative)
// in two passes: validate every patch first, then modify memory. The caller
// supplies page-aligned virtual bases and distinct writable segment buffers.
// Extra relocation-header words are bounds-checked and skipped, not interpreted.
inline ThreeDsxRelocationStatus applyThreeDsxRelocations(
        const std::uint8_t* bytes, std::size_t length,
        const ThreeDsxSegmentBuffers& buffers,
        const ThreeDsxSegmentBases& bases,
        ThreeDsxRelocationDiagnostic* diagnostic = nullptr) noexcept {
    ThreeDsxInfo info{};
    if (inspectThreeDsx(bytes, length, info) != ThreeDsxStatus::kValid)
        return ThreeDsxRelocationStatus::kInvalidFile;

    if (info.relocationHeaderSize < 8U || buffers.code == nullptr)
        return ThreeDsxRelocationStatus::kInvalidBuffers;

    ThreeDsxRelocationContext c{
        bytes, &info, buffers, bases, {0U, 0U, 0U},
        {info.codeSize, info.readOnlySize, info.dataSize + info.bssSize},
        {bases.code, bases.readOnly, bases.data}, diagnostic
    };

    const std::uint8_t* segmentPointers[3] = {
        buffers.code, buffers.readOnly, buffers.data
    };
    const std::size_t capacities[3] = {
        buffers.codeCapacity, buffers.readOnlyCapacity, buffers.dataCapacity
    };
    for (std::size_t i = 0U; i < 3U; ++i) {
        if (c.logicalSizes[i] != 0U && segmentPointers[i] == nullptr)
            return ThreeDsxRelocationStatus::kInvalidBuffers;
        if (capacities[i] < c.logicalSizes[i])
            return ThreeDsxRelocationStatus::kInsufficientCapacity;
        if ((c.logicalSizes[i] != 0U) &&
            threeDsxRangesOverlap(reinterpret_cast<std::uintptr_t>(bytes), length,
                                  reinterpret_cast<std::uintptr_t>(segmentPointers[i]),
                                  c.logicalSizes[i]))
            return ThreeDsxRelocationStatus::kInvalidBuffers;
        if ((c.logicalSizes[i] != 0U) && (c.segmentBases[i] & 0xFFFU) != 0U)
            return ThreeDsxRelocationStatus::kInvalidSegmentBases;
        if (!threeDsxAlignPage(c.logicalSizes[i], c.alignedSizes[i]))
            return ThreeDsxRelocationStatus::kInvalidSegmentBases;
        if (c.alignedSizes[i] > std::numeric_limits<std::size_t>::max())
            return ThreeDsxRelocationStatus::kInvalidSegmentBases;
        if (c.alignedSizes[i] != 0U &&
            static_cast<std::uint64_t>(c.segmentBases[i]) + c.alignedSizes[i] >
                    (1ULL << 32U))
            return ThreeDsxRelocationStatus::kInvalidSegmentBases;
    }
    for (std::size_t i = 0U; i < 3U; ++i) {
        for (std::size_t j = i + 1U; j < 3U; ++j) {
            if (threeDsxRangesOverlap(c.segmentBases[i], static_cast<std::size_t>(c.alignedSizes[i]),
                                      c.segmentBases[j], static_cast<std::size_t>(c.alignedSizes[j])))
                return ThreeDsxRelocationStatus::kInvalidSegmentBases;
            if (threeDsxRangesOverlap(reinterpret_cast<std::uintptr_t>(segmentPointers[i]),
                                      c.logicalSizes[i],
                                      reinterpret_cast<std::uintptr_t>(segmentPointers[j]),
                                      c.logicalSizes[j]))
                return ThreeDsxRelocationStatus::kInvalidBuffers;
        }
    }

    std::uint64_t tableOffset = info.relocationTablesOffset;
    const std::size_t countFields = info.relocationHeaderSize / 4U;
    for (std::size_t segment = 0U; segment < 3U; ++segment) {
        const std::uint64_t segmentTableStart = tableOffset;
        const std::size_t headerOffset = info.headerSize +
                segment * static_cast<std::size_t>(info.relocationHeaderSize);
        for (std::size_t field = 0U; field < countFields; ++field) {
            const std::uint32_t count = readLe32(bytes + headerOffset + field * 4U);
            // Unknown relocation kinds cannot safely be ignored: reject before
            // any segment is modified, even if the container is well formed.
            if (field >= 2U && count != 0U)
                return ThreeDsxRelocationStatus::kUnsupportedRelocationHeader;
            if (field < 2U) {
                const ThreeDsxRelocationStatus status =
                        threeDsxWalkRelocationTable(c, segment, tableOffset, count, field, false);
                if (status != ThreeDsxRelocationStatus::kApplied) return status;
            }
            tableOffset += static_cast<std::uint64_t>(count) * 4U;
        }
        const std::uint32_t absoluteCount = readLe32(bytes + headerOffset);
        const std::uint32_t relativeCount = readLe32(bytes + headerOffset + 4U);
        const std::uint64_t relativeStart = segmentTableStart +
                static_cast<std::uint64_t>(absoluteCount) * 4U;
        if (threeDsxRelocationsOverlap(bytes, segmentTableStart, absoluteCount,
                                       relativeStart, relativeCount))
            return ThreeDsxRelocationStatus::kOverlappingRelocations;
    }

    tableOffset = info.relocationTablesOffset;
    for (std::size_t segment = 0U; segment < 3U; ++segment) {
        const std::size_t headerOffset = info.headerSize +
                segment * static_cast<std::size_t>(info.relocationHeaderSize);
        for (std::size_t field = 0U; field < countFields; ++field) {
            const std::uint32_t count = readLe32(bytes + headerOffset + field * 4U);
            if (field < 2U) {
                const ThreeDsxRelocationStatus status =
                        threeDsxWalkRelocationTable(c, segment, tableOffset, count, field, true);
                if (status != ThreeDsxRelocationStatus::kApplied) return status;
            }
            tableOffset += static_cast<std::uint64_t>(count) * 4U;
        }
    }
    return ThreeDsxRelocationStatus::kApplied;
}

// Load and relocate a 3DSX image for a subsequent execution session.
// Output buffers may contain loaded segments if relocation fails; only use
// loadedInfo after kReady. The source and destination must be disjoint.
enum class ThreeDsxPrepareStatus { kReady, kLoadFailed, kRelocationFailed };
struct ThreeDsxPrepareResult {
    ThreeDsxPrepareStatus status;
    ThreeDsxLoadStatus loadStatus;
    ThreeDsxRelocationStatus relocationStatus;
};
inline ThreeDsxPrepareResult prepareThreeDsxImage(
        const std::uint8_t* bytes, std::size_t length,
        const ThreeDsxSegmentBuffers& buffers, const ThreeDsxSegmentBases& bases,
        ThreeDsxInfo& loadedInfo,
        ThreeDsxRelocationDiagnostic* diagnostic = nullptr) noexcept {
    ThreeDsxInfo info{};
    const auto load = loadThreeDsxSegments(bytes, length, buffers, &info);
    if (load != ThreeDsxLoadStatus::kLoaded)
        return {ThreeDsxPrepareStatus::kLoadFailed, load, ThreeDsxRelocationStatus::kInvalidFile};
    const auto relocation = applyThreeDsxRelocations(bytes, length, buffers, bases, diagnostic);
    if (relocation != ThreeDsxRelocationStatus::kApplied)
        return {ThreeDsxPrepareStatus::kRelocationFailed, load, relocation};
    loadedInfo = info;
    return {ThreeDsxPrepareStatus::kReady, load, relocation};
}
} // namespace cyber3ds
