#include "romfs_inspector.h"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <vector>

using namespace cyber3ds;

static void put32(std::vector<std::uint8_t>& b, std::size_t p, std::uint32_t v) {
    for (unsigned i = 0U; i < 4U; ++i)
        b[p + i] = static_cast<std::uint8_t>(v >> (i * 8U));
}

static void put64(std::vector<std::uint8_t>& b, std::size_t p, std::uint64_t v) {
    put32(b, p, static_cast<std::uint32_t>(v));
    put32(b, p + 4U, static_cast<std::uint32_t>(v >> 32U));
}

class FailingRomFsSource final : public ByteSource {
public:
    std::uint64_t sizeBytes() const noexcept override { return 0x2000U; }
    bool readAt(std::uint64_t, std::uint8_t*, std::size_t) const noexcept override {
        return false;
    }
};

static std::vector<std::uint8_t> validRomFs() {
    std::vector<std::uint8_t> image(0x2000U, 0U);
    image[0] = 'I'; image[1] = 'V'; image[2] = 'F'; image[3] = 'C';
    put32(image, 4U, 0x10000U);
    put32(image, 8U, 0x20U);
    put64(image, 0x0CU, 0x60U);
    put64(image, 0x14U, 0x20U);
    put32(image, 0x1CU, 12U);
    put64(image, 0x24U, 0x100U);
    put64(image, 0x2CU, 0x40U);
    put32(image, 0x34U, 12U);
    put64(image, 0x3CU, 0x1000U);
    put64(image, 0x44U, 0x1000U);
    put32(image, 0x4CU, 12U);

    const std::size_t h = 0x1000U;
    put32(image, h, 0x28U);
    put32(image, h + 4U, 0x28U);
    put32(image, h + 8U, 0x10U);
    put32(image, h + 0xCU, 0x38U);
    put32(image, h + 0x10U, 0x1AU);
    put32(image, h + 0x14U, 0x52U);
    put32(image, h + 0x18U, 0x10U);
    put32(image, h + 0x1CU, 0x62U);
    put32(image, h + 0x20U, 0x24U);
    put32(image, h + 0x24U, 0x86U);
    put32(image, h + 0x38U + 0x14U, 2U);
    image[h + 0x38U + 0x18U] = 'd';
    image[h + 0x38U + 0x19U] = 0U;
    put32(image, h + 0x62U + 0x1CU, 4U);
    image[h + 0x62U + 0x20U] = 'f';
    image[h + 0x62U + 0x21U] = 0U;
    image[h + 0x62U + 0x22U] = 'i';
    image[h + 0x62U + 0x23U] = 0U;
    put64(image, h + 0x62U + 8U, 0U);
    put64(image, h + 0x62U + 0x10U, 0x10U);
    return image;
}

int main() {
    RomFsInfo info{};
    BoundedReader invalid;
    assert(inspectRomFs(invalid, info) == RomFsStatus::kInvalidReader);

    auto image = validRomFs();
    MemoryByteSource source(image.data(), image.size());
    BoundedReader section(source, 0U, image.size());
    assert(inspectRomFs(section, info) == RomFsStatus::kValid);
    assert(info.level3OffsetBytes == 0x1000U);
    assert(info.level3SizeBytes == 0x1000U);
    assert(info.level3BlockSizeBytes == 0x1000U);
    assert(info.tables[0].offsetBytes == 0x28U);
    assert(info.tables[3].offsetBytes == 0x62U);
    assert(info.fileDataOffsetBytes == 0x86U);
    RomFsDirectoryRecord directory{};
    assert(readRomFsDirectoryRecord(section, info, 0U, directory));
    assert(directory.nameLengthBytes == 2U);
    assert(directory.nameOffsetInLevel3 == 0x38U + 0x18U);
    RomFsFileRecord file{};
    assert(readRomFsFileRecord(section, info, 0U, file));
    assert(file.nameLengthBytes == 4U);
    assert(file.dataSizeBytes == 0x10U);
    assert(file.nameOffsetInLevel3 == 0x62U + 0x20U);

    // Record readers must reject caller-supplied table ranges outside Level-3.
    RomFsInfo forgedDirectoryInfo = info;
    forgedDirectoryInfo.tables[1].offsetBytes = UINT32_MAX;
    assert(!readRomFsDirectoryRecord(section, forgedDirectoryInfo, 0U, directory));
    RomFsInfo forgedFileInfo = info;
    forgedFileInfo.tables[3].offsetBytes = UINT32_MAX;
    assert(!readRomFsFileRecord(section, forgedFileInfo, 0U, file));

    const auto previousFileSize = file.dataSizeBytes;
    auto malformedName = image;
    put32(malformedName, 0x1000U + 0x62U + 0x1CU, 3U);
    MemoryByteSource malformedNameSource(malformedName.data(), malformedName.size());
    BoundedReader malformedNameReader(malformedNameSource, 0U, malformedName.size());
    RomFsInfo malformedNameInfo{};
    assert(inspectRomFs(malformedNameReader, malformedNameInfo) == RomFsStatus::kValid);
    assert(!readRomFsFileRecord(malformedNameReader, malformedNameInfo, 0U, file));
    assert(file.dataSizeBytes == previousFileSize);

    auto invalidFileData = image;
    put64(invalidFileData, 0x1000U + 0x62U + 8U, UINT64_MAX);
    MemoryByteSource invalidFileDataSource(invalidFileData.data(), invalidFileData.size());
    BoundedReader invalidFileDataReader(invalidFileDataSource, 0U, invalidFileData.size());
    RomFsInfo invalidFileDataInfo{};
    assert(inspectRomFs(invalidFileDataReader, invalidFileDataInfo) == RomFsStatus::kValid);
    assert(!readRomFsFileRecord(invalidFileDataReader, invalidFileDataInfo, 0U, file));
    assert(file.dataSizeBytes == previousFileSize);

    const auto previousOffset = info.level3OffsetBytes;
    auto badMagic = image;
    badMagic[0] = 'X';
    MemoryByteSource badMagicSource(badMagic.data(), badMagic.size());
    BoundedReader badMagicReader(badMagicSource, 0U, badMagic.size());
    assert(inspectRomFs(badMagicReader, info) == RomFsStatus::kBadMagic);
    assert(info.level3OffsetBytes == previousOffset);

    auto badTable = image;
    put32(badTable, 0x1000U + 0x18U, 0xFFFFFFF0U);
    MemoryByteSource badTableSource(badTable.data(), badTable.size());
    BoundedReader badTableReader(badTableSource, 0U, badTable.size());
    assert(inspectRomFs(badTableReader, info) == RomFsStatus::kInvalidTableRange);
    assert(info.level3OffsetBytes == previousOffset);

    // An empty intermediate table must not hide overlap with an earlier table.
    auto overlappingTable = image;
    put32(overlappingTable, 0x1000U + 0x18U, 0U);
    put32(overlappingTable, 0x1000U + 0x1CU, 0x40U);
    MemoryByteSource overlappingTableSource(overlappingTable.data(), overlappingTable.size());
    BoundedReader overlappingTableReader(overlappingTableSource, 0U, overlappingTable.size());
    assert(inspectRomFs(overlappingTableReader, info) == RomFsStatus::kInvalidTableRange);
    assert(info.level3OffsetBytes == previousOffset);

    // File payload may not overlap any metadata table, including a
    // directory/hash table that appears after the file-record table.
    auto fileDataOverlapsEarlierTable = image;
    put32(fileDataOverlapsEarlierTable, 0x1000U + 4U, 0x90U);
    put32(fileDataOverlapsEarlierTable, 0x1000U + 8U, 0x10U);
    MemoryByteSource overlapDataSource(fileDataOverlapsEarlierTable.data(),
                                       fileDataOverlapsEarlierTable.size());
    BoundedReader overlapDataReader(overlapDataSource, 0U,
                                    fileDataOverlapsEarlierTable.size());
    assert(inspectRomFs(overlapDataReader, info) ==
           RomFsStatus::kInvalidTableRange);
    assert(info.level3OffsetBytes == previousOffset);

    auto unsupported = image;
    put32(unsupported, 4U, 0x20000U);
    MemoryByteSource unsupportedSource(unsupported.data(), unsupported.size());
    BoundedReader unsupportedReader(unsupportedSource, 0U, unsupported.size());
    assert(inspectRomFs(unsupportedReader, info) == RomFsStatus::kUnsupportedVersion);
    assert(info.level3OffsetBytes == previousOffset);

    auto levelOutOfBounds = image;
    put64(levelOutOfBounds, 0x3CU, 0x1FF0U);
    MemoryByteSource levelSource(levelOutOfBounds.data(), levelOutOfBounds.size());
    BoundedReader levelReader(levelSource, 0U, levelOutOfBounds.size());
    assert(inspectRomFs(levelReader, info) == RomFsStatus::kInvalidIvfcLevel);
    assert(info.level3OffsetBytes == previousOffset);

    FailingRomFsSource failingSource;
    BoundedReader failingReader(failingSource, 0U, 0x2000U);
    assert(inspectRomFs(failingReader, info) == RomFsStatus::kReadFailure);
    assert(info.level3OffsetBytes == previousOffset);

    return 0;
}
