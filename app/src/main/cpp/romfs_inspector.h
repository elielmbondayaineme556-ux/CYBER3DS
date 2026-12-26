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

struct RomFsDirectoryRecord {
    std::uint32_t recordOffset{0U};
    std::uint32_t parentOffset{0U};
    std::uint32_t siblingOffset{0U};
    std::uint32_t firstChildDirectoryOffset{0U};
    std::uint32_t firstChildFileOffset{0U};
    std::uint32_t nextHashSiblingOffset{0U};
    std::uint32_t nameLengthBytes{0U};
    std::uint64_t nameOffsetInLevel3{0U};
};

struct RomFsFileRecord {
    std::uint32_t parentDirectoryOffset{0U};
    std::uint32_t siblingOffset{0U};
    std::uint64_t dataOffsetBytes{0U};
    std::uint64_t dataSizeBytes{0U};
    std::uint32_t nextHashSiblingOffset{0U};
    std::uint32_t nameLengthBytes{0U};
    std::uint64_t nameOffsetInLevel3{0U};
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
        if (info.tables[i].sizeBytes != 0U) {
            const std::uint64_t currentEnd =
                static_cast<std::uint64_t>(info.tables[i].offsetBytes) +
                info.tables[i].sizeBytes;
            for (std::size_t previous = 0U; previous < i; ++previous) {
                if (info.tables[previous].sizeBytes == 0U) continue;
                const std::uint64_t previousBegin =
                    info.tables[previous].offsetBytes;
                const std::uint64_t previousEnd = previousBegin +
                    info.tables[previous].sizeBytes;
                if (info.tables[i].offsetBytes < previousEnd &&
                    previousBegin < currentEnd)
                    return RomFsStatus::kInvalidTableRange;
            }
        }
    }

    info.fileDataOffsetBytes = readRomFsLe32(level3.data() + 0x24U);
    std::uint64_t metadataEnd = kLevel3HeaderSize;
    for (const auto& table : info.tables) {
        const std::uint64_t tableEnd =
            static_cast<std::uint64_t>(table.offsetBytes) + table.sizeBytes;
        if (tableEnd > metadataEnd) metadataEnd = tableEnd;
    }
    // File payload must begin after every metadata table, not merely the
    // file-record table; otherwise malformed layouts can alias metadata.
    if (info.fileDataOffsetBytes < metadataEnd ||
        info.fileDataOffsetBytes > info.level3SizeBytes)
        return RomFsStatus::kInvalidTableRange;

    out = info;
    return RomFsStatus::kValid;
}

inline bool readRomFsDirectoryRecord(const BoundedReader& section,
                                     const RomFsInfo& info,
                                     std::uint32_t recordOffset,
                                     RomFsDirectoryRecord& out) noexcept {
    constexpr std::uint32_t kFixedSize = 0x18U;
    const auto& table = info.tables[1U];
    if (!section.valid() ||
        !romFsRangeFits(info.level3OffsetBytes, info.level3SizeBytes,
                        section.sizeBytes()) ||
        !romFsRangeFits(table.offsetBytes, table.sizeBytes,
                        info.level3SizeBytes) ||
        !romFsRangeFits(recordOffset, kFixedSize, table.sizeBytes))
        return false;
    std::array<std::uint8_t, kFixedSize> raw{};
    const std::uint64_t absolute =
        info.level3OffsetBytes + table.offsetBytes + recordOffset;
    if (!section.read(absolute, raw.data(), raw.size())) return false;
    RomFsDirectoryRecord record{};
    record.recordOffset = recordOffset;
    record.parentOffset = readRomFsLe32(raw.data());
    record.siblingOffset = readRomFsLe32(raw.data() + 4U);
    record.firstChildDirectoryOffset = readRomFsLe32(raw.data() + 8U);
    record.firstChildFileOffset = readRomFsLe32(raw.data() + 0x0CU);
    record.nextHashSiblingOffset = readRomFsLe32(raw.data() + 0x10U);
    record.nameLengthBytes = readRomFsLe32(raw.data() + 0x14U);
    if ((record.nameLengthBytes & 1U) != 0U ||
        !romFsRangeFits(recordOffset + kFixedSize, record.nameLengthBytes,
                        table.sizeBytes))
        return false;
    record.nameOffsetInLevel3 =
        static_cast<std::uint64_t>(table.offsetBytes) + recordOffset + kFixedSize;
    out = record;
    return true;
}

inline bool readRomFsFileRecord(const BoundedReader& section,
                                const RomFsInfo& info,
                                std::uint32_t recordOffset,
                                RomFsFileRecord& out) noexcept {
    constexpr std::uint32_t kFixedSize = 0x20U;
    const auto& table = info.tables[3U];
    if (!section.valid() ||
        !romFsRangeFits(info.level3OffsetBytes, info.level3SizeBytes,
                        section.sizeBytes()) ||
        !romFsRangeFits(recordOffset, kFixedSize, table.sizeBytes))
        return false;
    std::array<std::uint8_t, kFixedSize> raw{};
    const std::uint64_t absolute =
        info.level3OffsetBytes + table.offsetBytes + recordOffset;
    if (!section.read(absolute, raw.data(), raw.size())) return false;
    RomFsFileRecord record{};
    record.parentDirectoryOffset = readRomFsLe32(raw.data());
    record.siblingOffset = readRomFsLe32(raw.data() + 4U);
    record.dataOffsetBytes = readRomFsLe64(raw.data() + 8U);
    record.dataSizeBytes = readRomFsLe64(raw.data() + 0x10U);
    record.nextHashSiblingOffset = readRomFsLe32(raw.data() + 0x18U);
    record.nameLengthBytes = readRomFsLe32(raw.data() + 0x1CU);
    if ((record.nameLengthBytes & 1U) != 0U ||
        !romFsRangeFits(recordOffset + kFixedSize, record.nameLengthBytes,
                        table.sizeBytes) ||
        info.fileDataOffsetBytes > info.level3SizeBytes ||
        !romFsRangeFits(record.dataOffsetBytes, record.dataSizeBytes,
                        info.level3SizeBytes - info.fileDataOffsetBytes))
        return false;
    record.nameOffsetInLevel3 =
        static_cast<std::uint64_t>(table.offsetBytes) + recordOffset + kFixedSize;
    out = record;
    return true;
}

} // namespace cyber3ds
