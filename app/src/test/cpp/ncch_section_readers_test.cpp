#include "ncch_section_readers.h"

#include <array>
#include <cassert>
#include <cstdint>

using namespace cyber3ds;

int main() {
    std::array<std::uint8_t, 0x1200U> bytes{};
    MemoryByteSource source(bytes.data(), bytes.size());
    BoundedReader partition(source, 0x100U, 0x1000U);

    NcchInfo info{};
    info.contentSizeBytes = 0x1000U;
    info.exeFsOffsetBytes = 0x200U;
    info.exeFsSizeBytes = 0x200U;
    info.romFsOffsetBytes = 0x600U;
    info.romFsSizeBytes = 0x200U;

    NcchSectionReaders readers{};
    assert(createNcchSectionReaders(partition, info, readers) ==
           NcchSectionReaderStatus::kValid);
    assert(readers.hasExeFs && readers.hasRomFs);
    assert(readers.exefs.baseOffset() == 0x300U);
    assert(readers.romfs.baseOffset() == 0x700U);
    assert(readers.exefs.sizeBytes() == 0x200U);
    assert(readers.romfs.sizeBytes() == 0x200U);

    std::uint8_t byte = 0U;
    assert(!readers.exefs.read(0x200U, &byte, 1U));
    assert(!readers.romfs.read(0x200U, &byte, 1U));

    NcchSectionReaders preserved = readers;
    NcchInfo overlap = info;
    overlap.romFsOffsetBytes = 0x300U;
    assert(createNcchSectionReaders(partition, overlap, readers) ==
           NcchSectionReaderStatus::kInvalidMetadata);
    assert(readers.hasExeFs && readers.hasRomFs);
    assert(readers.exefs.baseOffset() == preserved.exefs.baseOffset());
    assert(readers.romfs.baseOffset() == preserved.romfs.baseOffset());

    NcchInfo outside = info;
    outside.romFsOffsetBytes = 0xF00U;
    outside.romFsSizeBytes = 0x200U;
    assert(createNcchSectionReaders(partition, outside, readers) ==
           NcchSectionReaderStatus::kInvalidMetadata);

    NcchInfo onlyExeFs{};
    onlyExeFs.contentSizeBytes = 0x1000U;
    onlyExeFs.exeFsOffsetBytes = 0x200U;
    onlyExeFs.exeFsSizeBytes = 0x200U;
    assert(createNcchSectionReaders(partition, onlyExeFs, readers) ==
           NcchSectionReaderStatus::kValid);
    assert(readers.hasExeFs && !readers.hasRomFs);

    NcchInfo empty{};
    empty.contentSizeBytes = 0x1000U;
    assert(createNcchSectionReaders(partition, empty, readers) ==
           NcchSectionReaderStatus::kSectionMissing);

    BoundedReader invalid;
    assert(createNcchSectionReaders(invalid, info, readers) ==
           NcchSectionReaderStatus::kInvalidPartition);
    return 0;
}
