#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>

namespace cyber3ds {

enum class CiaStatus : std::uint8_t {
    kValid, kInvalidBuffer, kTruncatedHeader, kInvalidHeaderSize,
    kSizeOverflow, kTruncatedSection, kInvalidContentIndex
};

struct CiaInfo {
    std::uint32_t headerSizeBytes{0U};
    std::uint32_t certificateSizeBytes{0U};
    std::uint32_t ticketSizeBytes{0U};
    std::uint32_t tmdSizeBytes{0U};
    std::uint32_t metaSizeBytes{0U};
    std::uint64_t contentSizeBytes{0U};
    std::uint64_t certificateOffsetBytes{0U};
    std::uint64_t ticketOffsetBytes{0U};
    std::uint64_t tmdOffsetBytes{0U};
    std::uint64_t contentOffsetBytes{0U};
    std::uint64_t metaOffsetBytes{0U};
    std::uint64_t minimumFileSizeBytes{0U};
    std::uint32_t presentContentCount{0U};
};

inline std::uint16_t readCiaLe16(const std::uint8_t* p) noexcept {
    return static_cast<std::uint16_t>(p[0]) |
           static_cast<std::uint16_t>(static_cast<std::uint16_t>(p[1]) << 8U);
}
inline std::uint32_t readCiaLe32(const std::uint8_t* p) noexcept {
    return static_cast<std::uint32_t>(p[0]) |
           (static_cast<std::uint32_t>(p[1]) << 8U) |
           (static_cast<std::uint32_t>(p[2]) << 16U) |
           (static_cast<std::uint32_t>(p[3]) << 24U);
}
inline std::uint64_t readCiaLe64(const std::uint8_t* p) noexcept {
    return static_cast<std::uint64_t>(readCiaLe32(p)) |
           (static_cast<std::uint64_t>(readCiaLe32(p + 4U)) << 32U);
}
inline bool ciaAdd(std::uint64_t a, std::uint64_t b, std::uint64_t& out) noexcept {
    if (b > std::numeric_limits<std::uint64_t>::max() - a) return false;
    out = a + b;
    return true;
}
inline bool ciaAlign64(std::uint64_t value, std::uint64_t& out) noexcept {
    std::uint64_t padded = 0U;
    if (!ciaAdd(value, 0x3FU, padded)) return false;
    out = padded & ~static_cast<std::uint64_t>(0x3FU);
    return true;
}

// Reads CIA section metadata and content-index presence only. It does not
// install titles, decrypt content, or bypass platform security.
inline CiaStatus inspectCia(const std::uint8_t* bytes, std::size_t length,
                            CiaInfo& out) noexcept {
    constexpr std::uint64_t kMinimumHeader = 0x2020U;
    constexpr std::size_t kContentIndexOffset = 0x20U;
    constexpr std::size_t kContentIndexSize = 0x2000U;
    if (bytes == nullptr) return CiaStatus::kInvalidBuffer;
    if (length < kMinimumHeader) return CiaStatus::kTruncatedHeader;

    CiaInfo info{};
    info.headerSizeBytes = readCiaLe32(bytes);
    info.certificateSizeBytes = readCiaLe32(bytes + 8U);
    info.ticketSizeBytes = readCiaLe32(bytes + 0xCU);
    info.tmdSizeBytes = readCiaLe32(bytes + 0x10U);
    info.metaSizeBytes = readCiaLe32(bytes + 0x14U);
    info.contentSizeBytes = readCiaLe64(bytes + 0x18U);
    if (info.headerSizeBytes < kMinimumHeader ||
        info.headerSizeBytes > length)
        return CiaStatus::kInvalidHeaderSize;

    for (std::size_t i = 0U; i < kContentIndexSize; ++i) {
        std::uint8_t value = bytes[kContentIndexOffset + i];
        while (value != 0U) {
            info.presentContentCount += static_cast<std::uint32_t>(value & 1U);
            value = static_cast<std::uint8_t>(value >> 1U);
        }
    }
    if (info.presentContentCount == 0U && info.contentSizeBytes != 0U)
        return CiaStatus::kInvalidContentIndex;
    if (info.presentContentCount != 0U && info.contentSizeBytes == 0U)
        return CiaStatus::kInvalidContentIndex;

    std::uint64_t cursor = 0U;
    if (!ciaAlign64(info.headerSizeBytes, cursor))
        return CiaStatus::kSizeOverflow;
    info.certificateOffsetBytes = cursor;
    if (!ciaAdd(cursor, info.certificateSizeBytes, cursor) ||
        !ciaAlign64(cursor, cursor))
        return CiaStatus::kSizeOverflow;
    info.ticketOffsetBytes = cursor;
    if (!ciaAdd(cursor, info.ticketSizeBytes, cursor) ||
        !ciaAlign64(cursor, cursor))
        return CiaStatus::kSizeOverflow;
    info.tmdOffsetBytes = cursor;
    if (!ciaAdd(cursor, info.tmdSizeBytes, cursor) ||
        !ciaAlign64(cursor, cursor))
        return CiaStatus::kSizeOverflow;
    info.contentOffsetBytes = cursor;
    if (!ciaAdd(cursor, info.contentSizeBytes, cursor) ||
        !ciaAlign64(cursor, cursor))
        return CiaStatus::kSizeOverflow;
    info.metaOffsetBytes = cursor;
    if (!ciaAdd(cursor, info.metaSizeBytes, cursor))
        return CiaStatus::kSizeOverflow;
    info.minimumFileSizeBytes = cursor;
    if (cursor > length) return CiaStatus::kTruncatedSection;

    out = info;
    return CiaStatus::kValid;
}

} // namespace cyber3ds
