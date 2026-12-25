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


struct RomFsPathComponent {
    const char16_t* name{nullptr};
    std::size_t codeUnits{0U};
};

// Resolves a path represented as UTF-16 components. Every component except
// the last names a directory; the last names a file. The root record offset
// is supplied by the caller (normally zero). No heap allocation is performed.
inline RomFsLookupStatus resolveRomFsFilePath(
    const BoundedReader& section, const RomFsInfo& info,
    std::uint32_t rootDirectoryRecordOffset,
    const RomFsPathComponent* components, std::size_t componentCount,
    RomFsFileRecord& out) noexcept {
    if (!section.valid()) return RomFsLookupStatus::kInvalidReader;
    if (components == nullptr || componentCount == 0U)
        return RomFsLookupStatus::kInvalidMetadata;

    std::uint32_t currentDirectory = rootDirectoryRecordOffset;
    for (std::size_t i = 0U; i + 1U < componentCount; ++i) {
        if (components[i].name == nullptr || components[i].codeUnits == 0U)
            return RomFsLookupStatus::kInvalidMetadata;
        RomFsDirectoryRecord next{};
        const RomFsLookupStatus status = findRomFsDirectoryInDirectory(
            section, info, currentDirectory, components[i].name,
            components[i].codeUnits, next);
        if (status != RomFsLookupStatus::kFound) return status;
        currentDirectory = static_cast<std::uint32_t>(
            next.nameOffsetInLevel3 - info.tables[1U].offsetBytes - 0x18U);
    }

    const RomFsPathComponent& leaf = components[componentCount - 1U];
    if (leaf.name == nullptr || leaf.codeUnits == 0U)
        return RomFsLookupStatus::kInvalidMetadata;
    return findRomFsFileInDirectory(section, info, currentDirectory,
                                    leaf.name, leaf.codeUnits, out);
}

} // namespace cyber3ds
