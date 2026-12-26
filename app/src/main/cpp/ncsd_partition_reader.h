#pragma once

#include "bounded_reader.h"
#include "three_ds_container_inspector.h"

#include <cstddef>
#include <cstdint>

namespace cyber3ds {

enum class NcsdPartitionReaderStatus : std::uint8_t {
    kValid,
    kInvalidContainer,
    kPartitionMissing,
    kInvalidMetadata
};

// Creates a bounded, zero-copy view of one partition in an already-readable
// NCSD image. This does not decrypt NCCH content or create a game process.
inline NcsdPartitionReaderStatus createNcsdPartitionReader(
        const BoundedReader& image, const NcsdInfo& info,
        std::size_t partitionIndex, BoundedReader& out) noexcept {
    if (!image.valid() || image.source() == nullptr)
        return NcsdPartitionReaderStatus::kInvalidContainer;
    if (info.mediaSizeBytes == 0U || info.mediaSizeBytes > image.sizeBytes())
        return NcsdPartitionReaderStatus::kInvalidMetadata;
    if (partitionIndex >= info.partitions.size())
        return NcsdPartitionReaderStatus::kPartitionMissing;

    const auto& partition = info.partitions[partitionIndex];
    if (!partition.present) return NcsdPartitionReaderStatus::kPartitionMissing;
    if (partition.sizeBytes == 0U ||
        !threeDsRangeFits(partition.offsetBytes, partition.sizeBytes,
                          info.mediaSizeBytes) ||
        !threeDsRangeFits(partition.offsetBytes, partition.sizeBytes,
                          image.sizeBytes()))
        return NcsdPartitionReaderStatus::kInvalidMetadata;

    // The parent reader's constructor proves base + offset remains in source.
    BoundedReader candidate(*image.source(),
        image.baseOffset() + partition.offsetBytes, partition.sizeBytes);
    if (!candidate.valid()) return NcsdPartitionReaderStatus::kInvalidMetadata;
    out = candidate;
    return NcsdPartitionReaderStatus::kValid;
}

} // namespace cyber3ds
