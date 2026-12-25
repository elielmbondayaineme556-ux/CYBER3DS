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
    put32(image, h + 0x10U, 0x18U);
    put32(image, h + 0x14U, 0x50U);
    put32(image, h + 0x18U, 0x10U);
    put32(image, h + 0x1CU, 0x60U);
    put32(image, h + 0x20U, 0x20U);
    put32(image, h + 0x24U, 0x80U);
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
    assert(info.tables[3].offsetBytes == 0x60U);
    assert(info.fileDataOffsetBytes == 0x80U);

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
