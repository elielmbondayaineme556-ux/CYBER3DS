#include "ncsd_partition_reader.h"

#include <array>
#include <cassert>
#include <cstdint>

using namespace cyber3ds;

static void put32(std::uint8_t* p, std::uint32_t value) {
    p[0] = static_cast<std::uint8_t>(value);
    p[1] = static_cast<std::uint8_t>(value >> 8U);
    p[2] = static_cast<std::uint8_t>(value >> 16U);
    p[3] = static_cast<std::uint8_t>(value >> 24U);
}

int main() {
    std::array<std::uint8_t, 0x1000U> bytes{};
    bytes[0x100U] = 'N'; bytes[0x101U] = 'C';
    bytes[0x102U] = 'S'; bytes[0x103U] = 'D';
    put32(bytes.data() + 0x104U, 8U);
    put32(bytes.data() + 0x120U, 1U);
    put32(bytes.data() + 0x124U, 2U);
    bytes[0x300U] = 'N'; bytes[0x301U] = 'C';
    bytes[0x302U] = 'C'; bytes[0x303U] = 'H';
    bytes[0x400U] = 0xA5U;

    MemoryByteSource source(bytes.data(), bytes.size());
    BoundedReader image(source, 0U, bytes.size());
    NcsdInfo info{};
    assert(inspectNcsd(bytes.data(), bytes.size(), info) ==
           ThreeDsContainerStatus::kValid);

    BoundedReader partition;
    assert(createNcsdPartitionReader(image, info, 0U, partition) ==
           NcsdPartitionReaderStatus::kValid);
    assert(partition.valid() && partition.sizeBytes() == 0x400U);
    std::array<std::uint8_t, 4U> magic{};
    assert(partition.read(0x100U, magic.data(), magic.size()));
    assert(magic[0] == 'N' && magic[1] == 'C' &&
           magic[2] == 'C' && magic[3] == 'H');
    std::uint8_t marker = 0U;
    assert(partition.read(0x200U, &marker, 1U) && marker == 0xA5U);
    assert(!partition.read(0x400U, &marker, 1U));

    assert(createNcsdPartitionReader(image, info, 1U, partition) ==
           NcsdPartitionReaderStatus::kPartitionMissing);
    assert(createNcsdPartitionReader(image, info, 8U, partition) ==
           NcsdPartitionReaderStatus::kPartitionMissing);

    // Invalid metadata must not replace the previously published view.
    const auto previousBase = partition.baseOffset();
    NcsdInfo invalid = info;
    invalid.mediaSizeBytes = image.sizeBytes() + 1U;
    assert(createNcsdPartitionReader(image, invalid, 0U, partition) ==
           NcsdPartitionReaderStatus::kInvalidMetadata);
    assert(partition.baseOffset() == previousBase &&
           partition.sizeBytes() == 0x400U);

    invalid = info;
    invalid.partitions[0].offsetBytes = invalid.mediaSizeBytes;
    assert(createNcsdPartitionReader(image, invalid, 0U, partition) ==
           NcsdPartitionReaderStatus::kInvalidMetadata);
    assert(partition.baseOffset() == previousBase);
    return 0;
}
