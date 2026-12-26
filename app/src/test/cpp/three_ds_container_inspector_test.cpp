#include "three_ds_container_inspector.h"
#include "exheader_inspector.h"
#include "ncch_section_readers.h"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <vector>

using namespace cyber3ds;

static void put32(std::vector<std::uint8_t>& b, std::size_t p, std::uint32_t v) {
    for (unsigned i = 0; i < 4U; ++i)
        b[p + i] = static_cast<std::uint8_t>(v >> (i * 8U));
}

int main() {
    NcsdInfo ncsd{};
    assert(inspectNcsd(nullptr, 0U, ncsd) == ThreeDsContainerStatus::kInvalidBuffer);
    std::vector<std::uint8_t> card(0x800U, 0U);
    card[0x100] = 'N'; card[0x101] = 'C'; card[0x102] = 'S'; card[0x103] = 'D';
    put32(card, 0x104U, 4U);
    put32(card, 0x120U, 1U);
    put32(card, 0x124U, 1U);
    assert(inspectNcsd(card.data(), card.size(), ncsd) == ThreeDsContainerStatus::kValid);
    assert(ncsd.mediaSizeBytes == 0x800U && ncsd.partitionCount == 1U);
    assert(ncsd.partitions[0].offsetBytes == 0x200U);
    assert(ncsd.partitions[0].sizeBytes == 0x200U);

    // Failed NCSD inspection must leave the previous valid result intact.
    const auto savedPartitionCount = ncsd.partitionCount;
    const auto savedMediaSize = ncsd.mediaSizeBytes;
    auto badBounds = card;
    put32(badBounds, 0x124U, 8U);
    assert(inspectNcsd(badBounds.data(), badBounds.size(), ncsd) ==
           ThreeDsContainerStatus::kPartitionOutOfBounds);
    assert(ncsd.partitionCount == savedPartitionCount);
    assert(ncsd.mediaSizeBytes == savedMediaSize);
    auto overlap = card;
    put32(overlap, 0x128U, 1U);
    put32(overlap, 0x12CU, 1U);
    assert(inspectNcsd(overlap.data(), overlap.size(), ncsd) ==
           ThreeDsContainerStatus::kOverlappingPartitions);

    NcchInfo ncch{};
    std::vector<std::uint8_t> content(0x1000U, 0U);
    content[0x100] = 'N'; content[0x101] = 'C'; content[0x102] = 'C'; content[0x103] = 'H';
    put32(content, 0x104U, 8U);
    put32(content, 0x180U, 0x400U);
    put32(content, 0x1A0U, 3U);
    put32(content, 0x1A4U, 2U);
    put32(content, 0x1B0U, 5U);
    put32(content, 0x1B4U, 2U);
    assert(inspectNcch(content.data(), content.size(), ncch) == ThreeDsContainerStatus::kValid);
    assert(ncch.contentSizeBytes == 0x1000U);
    assert(ncch.exeFsOffsetBytes == 0x600U && ncch.exeFsSizeBytes == 0x400U);
    assert(ncch.romFsOffsetBytes == 0xA00U && ncch.romFsSizeBytes == 0x400U);

    // Reject ExHeader declarations larger than the NCCH-defined maximum.
    auto oversizedExHeader = content;
    put32(oversizedExHeader, 0x180U, 0x401U);
    assert(inspectNcch(oversizedExHeader.data(), oversizedExHeader.size(), ncch) ==
           ThreeDsContainerStatus::kInvalidSection);

    // A section starting at 0x200 overlaps the declared ExHeader [0x200, 0x600).
    auto exeOverlapsExHeader = content;
    put32(exeOverlapsExHeader, 0x180U, 0x400U);
    put32(exeOverlapsExHeader, 0x1A0U, 1U);
    put32(exeOverlapsExHeader, 0x1A4U, 1U);
    put32(exeOverlapsExHeader, 0x1B0U, 0U);
    put32(exeOverlapsExHeader, 0x1B4U, 0U);
    assert(inspectNcch(exeOverlapsExHeader.data(), exeOverlapsExHeader.size(), ncch) ==
           ThreeDsContainerStatus::kInvalidSection);

    auto romOverlapsExHeader = content;
    put32(romOverlapsExHeader, 0x180U, 0x400U);
    put32(romOverlapsExHeader, 0x1A0U, 0U);
    put32(romOverlapsExHeader, 0x1A4U, 0U);
    put32(romOverlapsExHeader, 0x1B0U, 1U);
    put32(romOverlapsExHeader, 0x1B4U, 1U);
    assert(inspectNcch(romOverlapsExHeader.data(), romOverlapsExHeader.size(), ncch) ==
           ThreeDsContainerStatus::kInvalidSection);

    // ExeFS and RomFS are exposed as bounded zero-copy views of the partition.
    content[0x600U] = 0xA5U;
    content[0xA00U] = 0x5AU;
    MemoryByteSource sectionSource(content.data(), content.size());
    BoundedReader wholePartition(sectionSource, 0U, content.size());
    NcchSectionReaders sectionReaders{};
    assert(createNcchSectionReaders(wholePartition, ncch, sectionReaders) ==
           NcchSectionReaderStatus::kValid);
    assert(sectionReaders.hasExeFs && sectionReaders.hasRomFs);
    assert(sectionReaders.exefs.sizeBytes() == 0x400U);
    assert(sectionReaders.romfs.sizeBytes() == 0x400U);
    std::uint8_t sectionByte = 0U;
    assert(sectionReaders.exefs.read(0U, &sectionByte, 1U) && sectionByte == 0xA5U);
    assert(sectionReaders.romfs.read(0U, &sectionByte, 1U) && sectionByte == 0x5AU);

    const auto savedExeSize = sectionReaders.exefs.sizeBytes();
    auto invalidNcchInfo = ncch;
    invalidNcchInfo.romFsOffsetBytes = invalidNcchInfo.contentSizeBytes;
    assert(createNcchSectionReaders(wholePartition, invalidNcchInfo, sectionReaders) ==
           NcchSectionReaderStatus::kInvalidMetadata);
    assert(sectionReaders.exefs.sizeBytes() == savedExeSize);

    MemoryByteSource ncchSource(content.data(), content.size());
    BoundedReader ncchRegion(ncchSource, 0U, content.size());
    ExHeaderViews exHeader{};
    assert(inspectExHeader(ncchRegion, ncch, exHeader) == ExHeaderStatus::kValid);
    assert(exHeader.totalSizeBytes == 0x400U);
    assert(exHeader.systemControlInfo.sizeBytes() == 0x200U);
    assert(exHeader.accessControlInfo.sizeBytes() == 0x200U);

    // A partition may be larger than the declared NCCH content. ExHeader
    // views must stay inside the NCCH content boundary, not just the buffer.
    auto truncatedNcchMetadata = ncch;
    truncatedNcchMetadata.contentSizeBytes = 0x5FFU;
    assert(inspectExHeader(ncchRegion, truncatedNcchMetadata, exHeader) ==
           ExHeaderStatus::kInvalidDeclaredSize);
    truncatedNcchMetadata.contentSizeBytes = 0U;
    assert(inspectExHeader(ncchRegion, truncatedNcchMetadata, exHeader) ==
           ExHeaderStatus::kInvalidDeclaredSize);

    // Failed NCCH inspection must not partially overwrite valid metadata.
    const auto savedContentSize = ncch.contentSizeBytes;
    const auto savedExeFsOffset = ncch.exeFsOffsetBytes;
    auto overlapsExHeader = content;
    put32(overlapsExHeader, 0x1A0U, 2U);
    assert(inspectNcch(overlapsExHeader.data(), overlapsExHeader.size(), ncch) ==
           ThreeDsContainerStatus::kInvalidSection);
    assert(ncch.contentSizeBytes == savedContentSize);
    assert(ncch.exeFsOffsetBytes == savedExeFsOffset);

    auto invalidSection = content;
    put32(invalidSection, 0x1B0U, 7U);
    assert(inspectNcch(invalidSection.data(), invalidSection.size(), ncch) ==
           ThreeDsContainerStatus::kInvalidSection);
    auto truncated = content;
    put32(truncated, 0x104U, 16U);
    assert(inspectNcch(truncated.data(), truncated.size(), ncch) ==
           ThreeDsContainerStatus::kPartitionOutOfBounds);
    return 0;
}
