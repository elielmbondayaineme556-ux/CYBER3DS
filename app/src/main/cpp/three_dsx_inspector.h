#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>

namespace cyber3ds {

enum class ThreeDsxStatus : std::uint8_t {
    kValid,
    kInvalidBuffer,
    kTruncatedHeader,
    kBadMagic,
    kInvalidHeaderSize,
    kInvalidRelocationHeaderSize,
    kInvalidSegmentSizes,
    kSizeOverflow,
    kTruncatedRelocationHeaders,
    kTruncatedRelocations,
    kInvalidExtendedHeader
};

struct ThreeDsxInfo {
    std::uint16_t headerSize{0U};
    std::uint16_t relocationHeaderSize{0U};
    std::uint32_t formatVersion{0U};
    std::uint32_t flags{0U};
    std::uint32_t codeSize{0U};
    std::uint32_t readOnlySize{0U};
    std::uint32_t dataSize{0U};
    std::uint32_t bssSize{0U};
    std::uint32_t smdhOffset{0U};
    std::uint32_t smdhSize{0U};
    std::uint32_t romfsOffset{0U};
    std::uint64_t segmentPayloadOffset{0U};
    std::uint64_t relocationTablesOffset{0U};
    std::uint64_t minimumFileSize{0U};
    std::uint64_t totalRelocationEntries{0U};
};

inline std::uint16_t readLe16(const std::uint8_t* p) noexcept {
    return static_cast<std::uint16_t>(p[0]) |
           static_cast<std::uint16_t>(static_cast<std::uint16_t>(p[1]) << 8U);
}

inline std::uint32_t readLe32(const std::uint8_t* p) noexcept {
    return static_cast<std::uint32_t>(p[0]) |
           (static_cast<std::uint32_t>(p[1]) << 8U) |
           (static_cast<std::uint32_t>(p[2]) << 16U) |
           (static_cast<std::uint32_t>(p[3]) << 24U);
}

inline bool addThreeDsxSize(std::uint64_t& value, std::uint64_t amount) noexcept {
    if (amount > std::numeric_limits<std::uint64_t>::max() - value) return false;
    value += amount;
    return true;
}

// Validates 3DSX container metadata and file bounds only. It does not map
// segments, apply relocations, initialize a 3DS process, or execute a title.
inline ThreeDsxStatus inspectThreeDsx(
        const std::uint8_t* bytes, std::size_t length,
        ThreeDsxInfo& out) noexcept {
    if (bytes == nullptr) return ThreeDsxStatus::kInvalidBuffer;
    if (length < 32U) return ThreeDsxStatus::kTruncatedHeader;
    if (bytes[0] != '3' || bytes[1] != 'D' || bytes[2] != 'S' || bytes[3] != 'X')
        return ThreeDsxStatus::kBadMagic;

    ThreeDsxInfo info{};
    info.headerSize = readLe16(bytes + 4U);
    info.relocationHeaderSize = readLe16(bytes + 6U);
    info.formatVersion = readLe32(bytes + 8U);
    info.flags = readLe32(bytes + 12U);
    info.codeSize = readLe32(bytes + 16U);
    info.readOnlySize = readLe32(bytes + 20U);
    info.dataSize = readLe32(bytes + 24U);
    info.bssSize = readLe32(bytes + 28U);
    // The 3DSX data segment size includes its zero-initialized BSS tail.
    // Internally dataSize denotes only the bytes stored in the file.
    if (info.bssSize > info.dataSize) return ThreeDsxStatus::kInvalidSegmentSizes;
    info.dataSize -= info.bssSize;

    if (info.headerSize < 32U || info.headerSize > length ||
        (info.headerSize > 32U && info.headerSize < 44U))
        return ThreeDsxStatus::kInvalidHeaderSize;
    if (info.relocationHeaderSize < 8U ||
        (info.relocationHeaderSize % 4U) != 0U)
        return ThreeDsxStatus::kInvalidRelocationHeaderSize;
    if (info.codeSize == 0U)
        return ThreeDsxStatus::kInvalidSegmentSizes;

    if (info.headerSize >= 44U) {
        info.smdhOffset = readLe32(bytes + 32U);
        info.smdhSize = readLe32(bytes + 36U);
        info.romfsOffset = readLe32(bytes + 40U);
        if ((info.smdhSize == 0U && info.smdhOffset != 0U) ||
            (info.smdhSize != 0U &&
             (info.smdhOffset > length ||
              info.smdhSize > length - info.smdhOffset)) ||
            (info.romfsOffset != 0U && info.romfsOffset > length))
            return ThreeDsxStatus::kInvalidExtendedHeader;
    }

    std::uint64_t offset = info.headerSize;
    if (!addThreeDsxSize(offset, 3ULL * info.relocationHeaderSize))
        return ThreeDsxStatus::kSizeOverflow;
    info.segmentPayloadOffset = offset;
    // The three relocation headers must be present before reading their counts.
    if (offset > length) return ThreeDsxStatus::kTruncatedRelocationHeaders;
    if (!addThreeDsxSize(offset, info.codeSize) ||
        !addThreeDsxSize(offset, info.readOnlySize) ||
        !addThreeDsxSize(offset, info.dataSize))
        return ThreeDsxStatus::kSizeOverflow;
    info.relocationTablesOffset = offset;

    const std::size_t countFields = info.relocationHeaderSize / 4U;
    std::uint64_t relocationEntries = 0U;
    for (std::size_t segment = 0U; segment < 3U; ++segment) {
        const std::size_t headerOffset = info.headerSize +
                segment * static_cast<std::size_t>(info.relocationHeaderSize);
        for (std::size_t field = 0U; field < countFields; ++field) {
            const std::uint32_t count = readLe32(bytes + headerOffset + field * 4U);
            if (!addThreeDsxSize(relocationEntries, count))
                return ThreeDsxStatus::kSizeOverflow;
        }
    }
    info.totalRelocationEntries = relocationEntries;
    if (relocationEntries > (std::numeric_limits<std::uint64_t>::max() - offset) / 4U)
        return ThreeDsxStatus::kSizeOverflow;
    offset += relocationEntries * 4U;
    info.minimumFileSize = offset;
    if (offset > length) return ThreeDsxStatus::kTruncatedRelocations;

    // Optional metadata must live after the segment and relocation payload.
    // SMDH precedes RomFS when both are embedded in the file.
    if (info.headerSize >= 44U) {
        const std::uint64_t smdhEnd =
                static_cast<std::uint64_t>(info.smdhOffset) + info.smdhSize;
        if ((info.smdhSize != 0U && info.smdhOffset < info.minimumFileSize) ||
            (info.romfsOffset != 0U && info.romfsOffset < info.minimumFileSize) ||
            (info.smdhSize != 0U && info.romfsOffset != 0U &&
             smdhEnd > info.romfsOffset))
            return ThreeDsxStatus::kInvalidExtendedHeader;
    }

    out = info;
    return ThreeDsxStatus::kValid;
}

} // namespace cyber3ds
