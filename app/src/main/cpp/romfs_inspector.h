#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "bounded_reader.h"

namespace cyber3ds {

enum class RomFsStatus : std::uint8_t {
    kValid,
    kInvalidReader,
    kTruncatedHeader,
    kBadMagic,
    kUnsupportedVersion,
    kInvalidIvfcLevel,
    kInvalidLevel3Header,
    kInvalidTableRange,
    kReadFailure
};

struct RomFsTable {
    std::uint32_t offsetBytes{0U};
    std::uint32_t sizeBytes{0U};
};

struct RomFsInfo {
    std::uint64_t level3OffsetBytes{0U};
    std::uint64_t level3SizeBytes{0U};
    std::uint32_t level3BlockSizeBytes{0U};
    std::uint32_t masterHashSizeBytes{0U};
    std::array<RomFsTable, 4U> tables{};
    std::uint32_t fileDataOffsetBytes{0U};
};

// RomFS IVFC + Level-3 metadata inspector. It validates bounds only;
// it does not calculate or authenticate the IVFC SHA-256 hash tree.
inline std::uint32_t readRomFsLe32(const std::uint8_t* p) noexcept {
    return static_cast<std::uint32_t>(p[0]) |
           (static_cast<std::uint32_t>(p[1]) << 8U) |
           (static_cast<std::uint32_t>(p[2]) << 16U) |
           (static_cast<std::uint32_t>(p[3]) << 24U);
}

inline std::uint64_t readRomFsLe64(const std::uint8_t* p) noexcept {
    return static_cast<std::uint64_t>(readRomFsLe32(p)) |
           (static_cast<std::uint64_t>(readRomFsLe32(p + 4U)) << 32U);
}

inline bool romFsRangeFits(std::uint64_t offset, std::uint64_t size,
                           std::uint64_t limit) noexcept {
    return offset <= limit && size <= limit - offset;
}

inline RomFsStatus inspectRomFs(const BoundedReader& section,
                                RomFsInfo& out) noexcept {
    constexpr std::size_t kIvfcHeaderSize = 0x5CU;
    constexpr std::size_t kLevel3HeaderSize = 0x28U;
    constexpr std::uint32_t kIvfcVersion = 0x00010000U;
    if (!section.valid()) return RomFsStatus::kInvalidReader;
    if (section.sizeBytes() < kIvfcHeaderSize)
        return RomFsStatus::kTruncatedHeader;

    std::array<std::uint8_t, kIvfcHeaderSize> ivfc{};
    if (!section.read(0U, ivfc.data(), ivfc.size()))
        return RomFsStatus::kReadFailure;
    if (ivfc[0] != 'I' || ivfc[1] != 'V' ||
        ivfc[2] != 'F' || ivfc[3] != 'C')
        return RomFsStatus::kBadMagic;
    if (readRomFsLe32(ivfc.data() + 4U) != kIvfcVersion)
        return RomFsStatus::kUnsupportedVersion;

    RomFsInfo info{};
    info.masterHashSizeBytes = readRomFsLe32(ivfc.data() + 8U);
    info.level3OffsetBytes = readRomFsLe64(ivfc.data() + 0x3CU);
    info.level3SizeBytes = readRomFsLe64(ivfc.data() + 0x44U);
    const std::uint32_t blockLog2 = readRomFsLe32(ivfc.data() + 0x4CU);
    if (blockLog2 < 9U || blockLog2 > 20U ||
        info.level3SizeBytes < kLevel3HeaderSize ||
        !romFsRangeFits(info.level3OffsetBytes, info.level3SizeBytes,
                        section.sizeBytes()) ||
        info.level3OffsetBytes < kIvfcHeaderSize)
        return RomFsStatus::kInvalidIvfcLevel;
    info.level3BlockSizeBytes = static_cast<std::uint32_t>(1U << blockLog2);

    std::array<std::uint8_t, kLevel3HeaderSize> level3{};
    if (!section.read(info.level3OffsetBytes, level3.data(), level3.size()))
        return RomFsStatus::kReadFailure;
    if (readRomFsLe32(level3.data()) != kLevel3HeaderSize)
        return RomFsStatus::kInvalidLevel3Header;

    for (std::size_t i = 0U; i < info.tables.size(); ++i) {
        const std::size_t field = 4U + i * 8U;
        info.tables[i].offsetBytes = readRomFsLe32(level3.data() + field);
        info.tables[i].sizeBytes = readRomFsLe32(level3.data() + field + 4U);
        if (!romFsRangeFits(info.tables[i].offsetBytes,
                            info.tables[i].sizeBytes, info.level3SizeBytes))
            return RomFsStatus::kInvalidTableRange;
        if (info.tables[i].sizeBytes != 0U &&
            info.tables[i].offsetBytes < kLevel3HeaderSize)
            return RomFsStatus::kInvalidTableRange;
        if (i != 0U && info.tables[i].sizeBytes != 0U &&
            info.tables[i - 1U].sizeBytes != 0U &&
            info.tables[i].offsetBytes <
                static_cast<std::uint64_t>(info.tables[i - 1U].offsetBytes) +
                info.tables[i - 1U].sizeBytes)
            return RomFsStatus::kInvalidTableRange;
    }

    info.fileDataOffsetBytes = readRomFsLe32(level3.data() + 0x24U);
    const auto& fileMetadata = info.tables[3U];
    const std::uint64_t metadataEnd =
        static_cast<std::uint64_t>(fileMetadata.offsetBytes) +
        fileMetadata.sizeBytes;
    if (info.fileDataOffsetBytes < metadataEnd ||
        info.fileDataOffsetBytes > info.level3SizeBytes)
        return RomFsStatus::kInvalidTableRange;

    out = info;
    return RomFsStatus::kValid;
}

} // namespace cyber3ds
