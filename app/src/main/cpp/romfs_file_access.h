#pragma once

#include <cstddef>
#include <cstdint>

#include "bounded_reader.h"
#include "romfs_inspector.h"

namespace cyber3ds {

enum class RomFsAccessStatus : std::uint8_t {
    kValid,
    kInvalidReader,
    kInvalidMetadata,
    kBufferTooSmall,
    kReadFailure
};

// Reads a UTF-16LE RomFS name without allocating. Reads are performed in
// bounded chunks; on an I/O failure, already copied code units remain written.
inline RomFsAccessStatus readRomFsNameUtf16(
    const BoundedReader& section, const RomFsInfo& info,
    std::uint64_t nameOffsetInLevel3, std::uint32_t nameLengthBytes,
    char16_t* destination, std::size_t destinationCodeUnits,
    std::size_t& writtenCodeUnits) noexcept {
    writtenCodeUnits = 0U;
    if (!section.valid()) return RomFsAccessStatus::kInvalidReader;
    if (!romFsRangeFits(info.level3OffsetBytes, info.level3SizeBytes,
                        section.sizeBytes()) ||
        !romFsRangeFits(nameOffsetInLevel3, nameLengthBytes,
                        info.level3SizeBytes) ||
        (nameLengthBytes & 1U) != 0U ||
        (nameLengthBytes != 0U && destination == nullptr))
        return RomFsAccessStatus::kInvalidMetadata;
    const std::size_t units = static_cast<std::size_t>(nameLengthBytes / 2U);
    if (units > destinationCodeUnits) return RomFsAccessStatus::kBufferTooSmall;
    // RomFS names are UTF-16LE. Read into a fixed-size temporary in bounded
    // chunks so long names never require an allocation proportional to input.
    std::size_t done = 0U;
    while (done < units) {
        const std::size_t chunkUnits =
            (units - done) > 32U ? 32U : (units - done);
        std::uint8_t raw[64]{};
        const std::uint64_t byteOffset =
            info.level3OffsetBytes + nameOffsetInLevel3 + done * 2U;
        if (!section.read(byteOffset, raw, chunkUnits * 2U))
            return RomFsAccessStatus::kReadFailure;
        for (std::size_t i = 0U; i < chunkUnits; ++i) {
            destination[done + i] = static_cast<char16_t>(
                static_cast<std::uint16_t>(raw[i * 2U]) |
                (static_cast<std::uint16_t>(raw[i * 2U + 1U]) << 8U));
        }
        done += chunkUnits;
    }
    writtenCodeUnits = units;
    return RomFsAccessStatus::kValid;
}

// Produces a zero-copy view of one file's payload. The caller must supply a
// file record previously obtained from readRomFsFileRecord.
inline RomFsAccessStatus createRomFsFileReader(
    const BoundedReader& section, const RomFsInfo& info,
    const RomFsFileRecord& file, BoundedReader& out) noexcept {
    if (!section.valid()) return RomFsAccessStatus::kInvalidReader;
    if (!section.source() ||
        !romFsRangeFits(info.level3OffsetBytes, info.level3SizeBytes,
                        section.sizeBytes()) ||
        info.fileDataOffsetBytes > info.level3SizeBytes ||
        !romFsRangeFits(file.dataOffsetBytes, file.dataSizeBytes,
                        info.level3SizeBytes - info.fileDataOffsetBytes))
        return RomFsAccessStatus::kInvalidMetadata;
    const std::uint64_t relative =
        info.level3OffsetBytes + info.fileDataOffsetBytes +
        file.dataOffsetBytes;
    if (!romFsRangeFits(relative, file.dataSizeBytes, section.sizeBytes()))
        return RomFsAccessStatus::kInvalidMetadata;
    BoundedReader candidate(*section.source(),
        section.baseOffset() + relative, file.dataSizeBytes);
    if (!candidate.valid()) return RomFsAccessStatus::kInvalidMetadata;
    out = candidate;
    return RomFsAccessStatus::kValid;
}

} // namespace cyber3ds
