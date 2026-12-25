#include "three_ds_container_inspector.h"
#include "exheader_inspector.h"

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

    auto badBounds = card;
    put32(badBounds, 0x124U, 8U);
    assert(inspectNcsd(badBounds.data(), badBounds.size(), ncsd) ==
           ThreeDsContainerStatus::kPartitionOutOfBounds);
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

    MemoryByteSource ncchSource(content.data(), content.size());
    BoundedReader ncchRegion(ncchSource, 0U, content.size());
    NcchInfo streamedNcch{};
    assert(inspectNcch(ncchRegion, streamedNcch) == ThreeDsContainerStatus::kValid);
    assert(streamedNcch.exeFsOffsetBytes == 0x600U);
    ExHeaderViews exHeader{};
    assert(inspectExHeader(ncchRegion, streamedNcch, exHeader) == ExHeaderStatus::kValid);
    assert(exHeader.totalSizeBytes == 0x400U);
    assert(exHeader.systemControlInfo.sizeBytes() == 0x200U);
    assert(exHeader.accessControlInfo.sizeBytes() == 0x200U);
    BoundedReader exeFsView(ncchSource, 0U, 0U);
    assert(makeNcchExeFsReader(ncchRegion, streamedNcch, exeFsView));
    assert(exeFsView.sizeBytes() == 0x400U && exeFsView.baseOffset() == 0x600U);
    BoundedReader romFsView(ncchSource, 0U, 0U);
    assert(makeNcchRomFsReader(ncchRegion, streamedNcch, romFsView));
    assert(romFsView.sizeBytes() == 0x400U && romFsView.baseOffset() == 0xA00U);

    auto overlapsExHeader = content;
    put32(overlapsExHeader, 0x1A0U, 2U);
    assert(inspectNcch(overlapsExHeader.data(), overlapsExHeader.size(), ncch) ==
           ThreeDsContainerStatus::kInvalidSection);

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
