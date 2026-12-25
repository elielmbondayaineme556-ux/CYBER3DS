#pragma once

#include <cstddef>
#include <cstdint>

#include "romfs_file_access.h"

namespace cyber3ds {

enum class RomFsLookupStatus : std::uint8_t {
    kFound,
    kNotFound,
    kInvalidReader,
    kInvalidMetadata,
    kReadFailure,
    kTraversalLimit
};

inline bool romFsNameEqualsUtf16(
    const BoundedReader& section, const RomFsInfo& info,
    std::uint64_t storedNameOffset, std::uint32_t storedNameLength,
    const char16_t* requestedName, std::size_t requestedCodeUnits,
    bool& equal) noexcept {
    equal = false;
    if ((storedNameLength & 1U) != 0U ||
        (requestedCodeUnits != 0U && requestedName == nullptr) ||
        !romFsRangeFits(info.level3OffsetBytes, info.level3SizeBytes,
                        section.sizeBytes()) ||
        !romFsRangeFits(storedNameOffset, storedNameLength,
                        info.level3SizeBytes))
        return false;
    // A different valid name length is an ordinary non-match, not an I/O error.
    if (storedNameLength / 2U != requestedCodeUnits) return true;

    std::size_t done = 0U;
    while (done < requestedCodeUnits) {
        const std::size_t count =
            (requestedCodeUnits - done) > 32U ? 32U :
            (requestedCodeUnits - done);
        std::uint8_t raw[64]{};
        const std::uint64_t offset =
            info.level3OffsetBytes + storedNameOffset + done * 2U;
        if (!section.read(offset, raw, count * 2U)) return false;
        for (std::size_t i = 0U; i < count; ++i) {
            const char16_t value = static_cast<char16_t>(
                static_cast<std::uint16_t>(raw[i * 2U]) |
                (static_cast<std::uint16_t>(raw[i * 2U + 1U]) << 8U));
            if (value != requestedName[done + i]) return true;
        }
        done += count;
    }
    equal = true;
    return true;
}

// Resolves a direct child directory by exact UTF-16 code-unit name.
inline RomFsLookupStatus findRomFsDirectoryInDirectory(
    const BoundedReader& section, const RomFsInfo& info,
    std::uint32_t directoryRecordOffset,
    const char16_t* requestedName, std::size_t requestedCodeUnits,
    RomFsDirectoryRecord& out) noexcept {
    constexpr std::uint32_t kNoEntry = 0xFFFFFFFFU;
    if (!section.valid()) return RomFsLookupStatus::kInvalidReader;
    if ((requestedCodeUnits != 0U && requestedName == nullptr) ||
        !romFsRangeFits(info.level3OffsetBytes, info.level3SizeBytes,
                        section.sizeBytes()))
        return RomFsLookupStatus::kInvalidMetadata;

    RomFsDirectoryRecord parent{};
    if (!readRomFsDirectoryRecord(section, info, directoryRecordOffset, parent))
        return RomFsLookupStatus::kInvalidMetadata;

    std::uint32_t current = parent.firstChildDirectoryOffset;
    const std::uint64_t maxEntries = info.tables[1U].sizeBytes / 0x18U + 1U;
    std::uint64_t visited = 0U;
    while (current != kNoEntry) {
        if (visited++ >= maxEntries) return RomFsLookupStatus::kTraversalLimit;
        RomFsDirectoryRecord child{};
        if (!readRomFsDirectoryRecord(section, info, current, child))
            return RomFsLookupStatus::kInvalidMetadata;
        if (child.parentOffset != directoryRecordOffset)
            return RomFsLookupStatus::kInvalidMetadata;
        bool equal = false;
        if (!romFsNameEqualsUtf16(section, info, child.nameOffsetInLevel3,
                                  child.nameLengthBytes, requestedName,
                                  requestedCodeUnits, equal))
            return RomFsLookupStatus::kReadFailure;
        if (equal) {
            out = child;
            return RomFsLookupStatus::kFound;
        }
        current = child.siblingOffset;
    }
    return RomFsLookupStatus::kNotFound;
}

// Resolves a direct child file by exact UTF-16 code-unit name. The bounded
// traversal count prevents malformed sibling cycles from looping forever.
inline RomFsLookupStatus findRomFsFileInDirectory(
    const BoundedReader& section, const RomFsInfo& info,
    std::uint32_t directoryRecordOffset,
    const char16_t* requestedName, std::size_t requestedCodeUnits,
    RomFsFileRecord& out) noexcept {
    constexpr std::uint32_t kNoEntry = 0xFFFFFFFFU;
    if (!section.valid()) return RomFsLookupStatus::kInvalidReader;
    if ((requestedCodeUnits != 0U && requestedName == nullptr) ||
        !romFsRangeFits(info.level3OffsetBytes, info.level3SizeBytes,
                        section.sizeBytes()))
        return RomFsLookupStatus::kInvalidMetadata;

    RomFsDirectoryRecord directory{};
    if (!readRomFsDirectoryRecord(section, info, directoryRecordOffset,
                                  directory))
        return RomFsLookupStatus::kInvalidMetadata;

    std::uint32_t current = directory.firstChildFileOffset;
    const std::uint64_t maxEntries = info.tables[3U].sizeBytes / 0x20U + 1U;
    std::uint64_t visited = 0U;
    while (current != kNoEntry) {
        if (visited++ >= maxEntries) return RomFsLookupStatus::kTraversalLimit;
        RomFsFileRecord file{};
        if (!readRomFsFileRecord(section, info, current, file))
            return RomFsLookupStatus::kInvalidMetadata;
        if (file.parentDirectoryOffset != directoryRecordOffset)
            return RomFsLookupStatus::kInvalidMetadata;
        bool equal = false;
        if (!romFsNameEqualsUtf16(section, info, file.nameOffsetInLevel3,
                                  file.nameLengthBytes, requestedName,
                                  requestedCodeUnits, equal))
            return RomFsLookupStatus::kReadFailure;
        if (equal) {
            out = file;
            return RomFsLookupStatus::kFound;
        }
        current = file.siblingOffset;
    }
    return RomFsLookupStatus::kNotFound;
}

} // namespace cyber3ds
