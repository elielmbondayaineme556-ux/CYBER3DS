#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include "bounded_reader.h"

namespace cyber3ds {

enum class ThreeDsContainerStatus : std::uint8_t {
    kValid, kInvalidBuffer, kTruncatedHeader, kBadMagic,
    kInvalidMediaSize, kInvalidPartition, kPartitionOutOfBounds,
    kOverlappingPartitions, kInvalidContentSize, kInvalidSection
};

struct ThreeDsPartition {
    std::uint64_t offsetBytes{0U};
    std::uint64_t sizeBytes{0U};
    bool present{false};
};

struct NcsdInfo {
    std::uint64_t mediaSizeBytes{0U};
    std::array<ThreeDsPartition, 8U> partitions{};
    std::size_t partitionCount{0U};
};

struct NcchInfo {
    std::uint64_t contentSizeBytes{0U};
    std::uint64_t exHeaderSizeBytes{0U};
    std::uint64_t exeFsOffsetBytes{0U};
    std::uint64_t exeFsSizeBytes{0U};
    std::uint64_t romFsOffsetBytes{0U};
    std::uint64_t romFsSizeBytes{0U};
};

inline std::uint32_t readThreeDsLe32(const std::uint8_t* p) noexcept {
    return static_cast<std::uint32_t>(p[0]) |
           (static_cast<std::uint32_t>(p[1]) << 8U) |
           (static_cast<std::uint32_t>(p[2]) << 16U) |
           (static_cast<std::uint32_t>(p[3]) << 24U);
}

inline bool threeDsRangeFits(std::uint64_t offset, std::uint64_t size,
                             std::uint64_t limit) noexcept {
    return offset <= limit && size <= limit - offset;
}

// Metadata-only NCSD parser. Does not decrypt, mount, or execute partitions.
inline ThreeDsContainerStatus inspectNcsd(const std::uint8_t* bytes,
        std::size_t length, NcsdInfo& out) noexcept {
    if (bytes == nullptr) return ThreeDsContainerStatus::kInvalidBuffer;
    if (length < 0x200U) return ThreeDsContainerStatus::kTruncatedHeader;
    if (bytes[0x100] != 'N' || bytes[0x101] != 'C' ||
        bytes[0x102] != 'S' || bytes[0x103] != 'D')
        return ThreeDsContainerStatus::kBadMagic;

    constexpr std::uint64_t kMediaUnit = 0x200U;
    NcsdInfo info{};
    const std::uint64_t mediaUnits = readThreeDsLe32(bytes + 0x104U);
    if (mediaUnits == 0U || mediaUnits >
        std::numeric_limits<std::uint64_t>::max() / kMediaUnit)
        return ThreeDsContainerStatus::kInvalidMediaSize;
    info.mediaSizeBytes = mediaUnits * kMediaUnit;
    if (info.mediaSizeBytes > length)
        return ThreeDsContainerStatus::kPartitionOutOfBounds;

    for (std::size_t i = 0U; i < info.partitions.size(); ++i) {
        const std::size_t entry = 0x120U + i * 8U;
        const std::uint64_t start = readThreeDsLe32(bytes + entry);
        const std::uint64_t units = readThreeDsLe32(bytes + entry + 4U);
        if (start == 0U && units == 0U) continue;
        if (start == 0U || units == 0U)
            return ThreeDsContainerStatus::kInvalidPartition;
        if (start > std::numeric_limits<std::uint64_t>::max() / kMediaUnit ||
            units > std::numeric_limits<std::uint64_t>::max() / kMediaUnit)
            return ThreeDsContainerStatus::kInvalidPartition;
        const std::uint64_t offset = start * kMediaUnit;
        const std::uint64_t size = units * kMediaUnit;
        if (!threeDsRangeFits(offset, size, info.mediaSizeBytes) ||
            !threeDsRangeFits(offset, size, length))
            return ThreeDsContainerStatus::kPartitionOutOfBounds;
        for (const auto& prior : info.partitions) {
            if (!prior.present) continue;
            const bool overlaps = offset < prior.offsetBytes + prior.sizeBytes &&
                                  prior.offsetBytes < offset + size;
            if (overlaps) return ThreeDsContainerStatus::kOverlappingPartitions;
        }
        info.partitions[i] = {offset, size, true};
        ++info.partitionCount;
    }
    out = info;
    return ThreeDsContainerStatus::kValid;
}

// Metadata-only NCCH parser for a partition buffer. It validates section boundaries
// before exposing metadata; it does not decrypt or interpret section contents.
// Section offsets and sizes
// are expressed in 0x200-byte media units relative to the NCCH header.
inline ThreeDsContainerStatus inspectNcchHeader(const std::uint8_t* bytes,
        std::size_t headerLength, std::uint64_t availableContentLength,
        NcchInfo& out) noexcept {
    if (bytes == nullptr) return ThreeDsContainerStatus::kInvalidBuffer;
    if (headerLength < 0x200U) return ThreeDsContainerStatus::kTruncatedHeader;
    if (bytes[0x100] != 'N' || bytes[0x101] != 'C' ||
        bytes[0x102] != 'C' || bytes[0x103] != 'H')
        return ThreeDsContainerStatus::kBadMagic;

    constexpr std::uint64_t kMediaUnit = 0x200U;
    NcchInfo info{};
    const std::uint64_t contentUnits = readThreeDsLe32(bytes + 0x104U);
    if (contentUnits == 0U || contentUnits >
        std::numeric_limits<std::uint64_t>::max() / kMediaUnit)
        return ThreeDsContainerStatus::kInvalidContentSize;
    info.contentSizeBytes = contentUnits * kMediaUnit;
    if (info.contentSizeBytes > availableContentLength)
        return ThreeDsContainerStatus::kPartitionOutOfBounds;

    info.exHeaderSizeBytes = readThreeDsLe32(bytes + 0x180U);
    // NCCH ExHeader metadata has a fixed maximum size of 0x400 bytes.
    if (info.exHeaderSizeBytes > 0x400U)
        return ThreeDsContainerStatus::kInvalidSection;
    const std::uint64_t exeOffset = readThreeDsLe32(bytes + 0x1A0U);
    const std::uint64_t exeSize = readThreeDsLe32(bytes + 0x1A4U);
    const std::uint64_t romOffset = readThreeDsLe32(bytes + 0x1B0U);
    const std::uint64_t romSize = readThreeDsLe32(bytes + 0x1B4U);
    if (info.exHeaderSizeBytes != 0U &&
        !threeDsRangeFits(0x200U, info.exHeaderSizeBytes, info.contentSizeBytes))
        return ThreeDsContainerStatus::kInvalidSection;

    if ((exeOffset == 0U) != (exeSize == 0U) ||
        (romOffset == 0U) != (romSize == 0U))
        return ThreeDsContainerStatus::kInvalidSection;

    if (exeSize != 0U) {
        if (exeOffset > std::numeric_limits<std::uint64_t>::max() / kMediaUnit ||
            exeSize > std::numeric_limits<std::uint64_t>::max() / kMediaUnit)
            return ThreeDsContainerStatus::kInvalidSection;
        info.exeFsOffsetBytes = exeOffset * kMediaUnit;
        info.exeFsSizeBytes = exeSize * kMediaUnit;
        if (!threeDsRangeFits(info.exeFsOffsetBytes, info.exeFsSizeBytes,
                              info.contentSizeBytes))
            return ThreeDsContainerStatus::kInvalidSection;
    }
    if (romSize != 0U) {
        if (romOffset > std::numeric_limits<std::uint64_t>::max() / kMediaUnit ||
            romSize > std::numeric_limits<std::uint64_t>::max() / kMediaUnit)
            return ThreeDsContainerStatus::kInvalidSection;
        info.romFsOffsetBytes = romOffset * kMediaUnit;
        info.romFsSizeBytes = romSize * kMediaUnit;
        if (!threeDsRangeFits(info.romFsOffsetBytes, info.romFsSizeBytes,
                              info.contentSizeBytes))
            return ThreeDsContainerStatus::kInvalidSection;
    }
    // The NCCH header itself occupies [0, 0x200), and the ExHeader
    // immediately follows it. File-system sections must begin after both.
    const std::uint64_t sectionDataStart = 0x200U + info.exHeaderSizeBytes;
    if ((info.exeFsSizeBytes != 0U && info.exeFsOffsetBytes < sectionDataStart) ||
        (info.romFsSizeBytes != 0U && info.romFsOffsetBytes < sectionDataStart))
        return ThreeDsContainerStatus::kInvalidSection;

    if (info.exeFsSizeBytes != 0U && info.romFsSizeBytes != 0U &&
        info.exeFsOffsetBytes < info.romFsOffsetBytes + info.romFsSizeBytes &&
        info.romFsOffsetBytes < info.exeFsOffsetBytes + info.exeFsSizeBytes)
        return ThreeDsContainerStatus::kInvalidSection;

    // ExHeader occupies the region immediately following the NCCH header.
    // Executable and filesystem sections must not alias that metadata.
    if (info.exHeaderSizeBytes != 0U) {
        const std::uint64_t exHeaderStart = 0x200U;
        const std::uint64_t exHeaderEnd = exHeaderStart + info.exHeaderSizeBytes;
        const bool exeOverlaps = info.exeFsSizeBytes != 0U &&
            info.exeFsOffsetBytes < exHeaderEnd &&
            exHeaderStart < info.exeFsOffsetBytes + info.exeFsSizeBytes;
        const bool romOverlaps = info.romFsSizeBytes != 0U &&
            info.romFsOffsetBytes < exHeaderEnd &&
            exHeaderStart < info.romFsOffsetBytes + info.romFsSizeBytes;
        if (exeOverlaps || romOverlaps)
            return ThreeDsContainerStatus::kInvalidSection;
    }

    out = info;
    return ThreeDsContainerStatus::kValid;
}

// Full-buffer compatibility entry point.
inline ThreeDsContainerStatus inspectNcch(const std::uint8_t* bytes,
        std::size_t length, NcchInfo& out) noexcept {
    return inspectNcchHeader(bytes, length,
        static_cast<std::uint64_t>(length), out);
}

} // namespace cyber3ds
