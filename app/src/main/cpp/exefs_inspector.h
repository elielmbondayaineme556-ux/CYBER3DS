#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include "bounded_reader.h"

namespace cyber3ds {

enum class ExeFsStatus : std::uint8_t {
    kValid, kInvalidBuffer, kTruncatedHeader, kInvalidEntry,
    kEntryOutOfBounds, kOverlappingEntries, kDuplicateName
};

struct ExeFsFile {
    std::array<char, 8U> name{};
    std::uint32_t offsetBytes{0U};
    std::uint32_t sizeBytes{0U};
    bool present{false};
};

struct ExeFsInfo {
    std::array<ExeFsFile, 10U> files{};
    std::size_t fileCount{0U};
    std::uint64_t dataSizeBytes{0U};
};

inline std::uint32_t readExeFsLe32(const std::uint8_t* p) noexcept {
    return static_cast<std::uint32_t>(p[0]) |
           (static_cast<std::uint32_t>(p[1]) << 8U) |
           (static_cast<std::uint32_t>(p[2]) << 16U) |
           (static_cast<std::uint32_t>(p[3]) << 24U);
}

// Inspects an already-readable ExeFS section. File offsets are relative to
// the data area immediately after the 0x200-byte ExeFS header.
inline ExeFsStatus inspectExeFsHeader(const std::uint8_t* bytes, std::uint64_t length,
                                      ExeFsInfo& out) noexcept {
    constexpr std::size_t kHeaderSize = 0x200U;
    constexpr std::size_t kEntrySize = 0x10U;
    constexpr std::size_t kEntryCount = 10U;
    if (bytes == nullptr) return ExeFsStatus::kInvalidBuffer;
    if (length < kHeaderSize) return ExeFsStatus::kTruncatedHeader;

    ExeFsInfo info{};
    info.dataSizeBytes = static_cast<std::uint64_t>(length - kHeaderSize);
    for (std::size_t i = 0U; i < kEntryCount; ++i) {
        const std::uint8_t* entry = bytes + i * kEntrySize;
        bool emptyName = true;
        for (std::size_t n = 0U; n < 8U; ++n)
            if (entry[n] != 0U) emptyName = false;
        const std::uint32_t offset = readExeFsLe32(entry + 8U);
        const std::uint32_t size = readExeFsLe32(entry + 12U);
        if (emptyName) {
            if (offset != 0U || size != 0U) return ExeFsStatus::kInvalidEntry;
            continue;
        }
        if (size == 0U) return ExeFsStatus::kInvalidEntry;
        const std::uint64_t limit = info.dataSizeBytes;
        if (offset > limit || size > limit - offset)
            return ExeFsStatus::kEntryOutOfBounds;

        ExeFsFile file{};
        std::memcpy(file.name.data(), entry, file.name.size());
        file.offsetBytes = offset;
        file.sizeBytes = size;
        file.present = true;
        for (const auto& prior : info.files) {
            if (!prior.present) continue;
            if (prior.name == file.name) return ExeFsStatus::kDuplicateName;
            const std::uint64_t aEnd = static_cast<std::uint64_t>(offset) + size;
            const std::uint64_t bEnd =
                static_cast<std::uint64_t>(prior.offsetBytes) + prior.sizeBytes;
            if (offset < bEnd && prior.offsetBytes < aEnd)
                return ExeFsStatus::kOverlappingEntries;
        }
        info.files[i] = file;
        ++info.fileCount;
    }
    out = info;
    return ExeFsStatus::kValid;
}

// Buffer-based compatibility entry point.
inline ExeFsStatus inspectExeFs(const std::uint8_t* bytes, std::size_t length,
                                ExeFsInfo& out) noexcept {
    return inspectExeFsHeader(bytes, static_cast<std::uint64_t>(length), out);
}

// Reads only the fixed ExeFS header; the section body remains on the source.
inline ExeFsStatus inspectExeFs(const BoundedReader& section,
                                ExeFsInfo& out) noexcept {
    constexpr std::size_t kHeaderSize = 0x200U;
    if (!section.valid()) return ExeFsStatus::kInvalidBuffer;
    if (section.sizeBytes() < kHeaderSize)
        return ExeFsStatus::kTruncatedHeader;
    std::array<std::uint8_t, kHeaderSize> header{};
    if (!section.read(0U, header.data(), header.size()))
        return ExeFsStatus::kInvalidBuffer;
    return inspectExeFsHeader(header.data(), section.sizeBytes(), out);
}


// Creates a bounded zero-copy view of one validated ExeFS file. The file's
// offset is relative to the data area following the fixed 0x200-byte header.
inline bool createExeFsFileReader(const BoundedReader& section,
                                 const ExeFsInfo& info,
                                 const ExeFsFile& file,
                                 BoundedReader& out) noexcept {
    constexpr std::uint64_t kHeaderSize = 0x200U;
    if (!section.valid() || section.source() == nullptr ||
        section.sizeBytes() < kHeaderSize || !file.present ||
        file.sizeBytes == 0U ||
        info.dataSizeBytes > section.sizeBytes() - kHeaderSize ||
        file.offsetBytes > info.dataSizeBytes ||
        file.sizeBytes > info.dataSizeBytes - file.offsetBytes)
        return false;

    // Accept only an entry produced by the validated ExeFS inspection result.
    // A caller-created in-range descriptor must not expose an arbitrary slice.
    bool belongsToInfo = false;
    for (const auto& inspected : info.files) {
        if (inspected.present && inspected.name == file.name &&
            inspected.offsetBytes == file.offsetBytes &&
            inspected.sizeBytes == file.sizeBytes) {
            belongsToInfo = true;
            break;
        }
    }
    if (!belongsToInfo) return false;

    const std::uint64_t absoluteOffset =
        section.baseOffset() + kHeaderSize + file.offsetBytes;
    BoundedReader result(*section.source(), absoluteOffset, file.sizeBytes);
    if (!result.valid()) return false;
    out = result;
    return true;
}

} // namespace cyber3ds
