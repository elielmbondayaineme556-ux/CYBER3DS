#pragma once

#include <cstdint>

#include "bounded_reader.h"
#include "three_ds_container_inspector.h"

namespace cyber3ds {

enum class NcchSectionReaderStatus : std::uint8_t {
    kValid,
    kInvalidPartition,
    kInvalidMetadata,
    kSectionMissing
};

struct NcchSectionReaders {
    BoundedReader exefs{};
    BoundedReader romfs{};
    bool hasExeFs{false};
    bool hasRomFs{false};
};

// Creates bounded, zero-copy views into an already-readable NCCH partition.
// Offsets are relative to the beginning of the NCCH partition. This helper
// neither decrypts sections nor interprets their internal filesystem formats.
inline NcchSectionReaderStatus createNcchSectionReaders(
        const BoundedReader& partition, const NcchInfo& info,
        NcchSectionReaders& out) noexcept {
    if (!partition.valid()) return NcchSectionReaderStatus::kInvalidPartition;
    if (info.contentSizeBytes == 0U ||
        info.contentSizeBytes > partition.sizeBytes())
        return NcchSectionReaderStatus::kInvalidMetadata;

    NcchSectionReaders result{};
    if (info.exeFsSizeBytes != 0U) {
        if (!threeDsRangeFits(info.exeFsOffsetBytes, info.exeFsSizeBytes,
                              info.contentSizeBytes))
            return NcchSectionReaderStatus::kInvalidMetadata;
        result.exefs = BoundedReader(*partition.source(),
            partition.baseOffset() + info.exeFsOffsetBytes, info.exeFsSizeBytes);
        if (!result.exefs.valid())
            return NcchSectionReaderStatus::kInvalidMetadata;
        result.hasExeFs = true;
    } else if (info.exeFsOffsetBytes != 0U) {
        return NcchSectionReaderStatus::kInvalidMetadata;
    }

    if (info.romFsSizeBytes != 0U) {
        if (!threeDsRangeFits(info.romFsOffsetBytes, info.romFsSizeBytes,
                              info.contentSizeBytes))
            return NcchSectionReaderStatus::kInvalidMetadata;
        result.romfs = BoundedReader(*partition.source(),
            partition.baseOffset() + info.romFsOffsetBytes, info.romFsSizeBytes);
        if (!result.romfs.valid())
            return NcchSectionReaderStatus::kInvalidMetadata;
        result.hasRomFs = true;
    } else if (info.romFsOffsetBytes != 0U) {
        return NcchSectionReaderStatus::kInvalidMetadata;
    }

    if (result.hasExeFs && result.hasRomFs) {
        const std::uint64_t exeEnd = info.exeFsOffsetBytes + info.exeFsSizeBytes;
        const std::uint64_t romEnd = info.romFsOffsetBytes + info.romFsSizeBytes;
        if (info.exeFsOffsetBytes < romEnd && info.romFsOffsetBytes < exeEnd)
            return NcchSectionReaderStatus::kInvalidMetadata;
    }
    if (!result.hasExeFs && !result.hasRomFs)
        return NcchSectionReaderStatus::kSectionMissing;

    out = result;
    return NcchSectionReaderStatus::kValid;
}

} // namespace cyber3ds
