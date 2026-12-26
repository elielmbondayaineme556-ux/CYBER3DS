#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace cyber3ds {
// Decode a raw backwards-LZ (BLZ) .code payload into a separate buffer.
// This helper is not yet wired into the CXI loader. Input and output must
// be disjoint; output contents are unspecified on failure.
inline bool decodeCxiBlz(const std::uint8_t* src, std::size_t size,
                         std::uint8_t* dst, std::size_t capacity,
                         std::size_t& written) noexcept {
    written = 0;
    if (!src || !dst || size < 8) return false;
    const auto a = reinterpret_cast<std::uintptr_t>(src);
    const auto b = reinterpret_cast<std::uintptr_t>(dst);
    if (size - 1 > UINTPTR_MAX - a ||
        (capacity && capacity - 1 > UINTPTR_MAX - b)) return false;
    if (capacity && (a <= b ? b - a < size : a - b < capacity)) return false;
    const auto le32 = [](const std::uint8_t* p) -> std::uint32_t {
        return std::uint32_t(p[0]) | (std::uint32_t(p[1]) << 8) |
               (std::uint32_t(p[2]) << 16) | (std::uint32_t(p[3]) << 24);
    };
    const std::uint32_t footer = le32(src + size - 8);
    const std::size_t compressed = footer & 0xFFFFFFU;
    const std::size_t header = footer >> 24;
    const std::uint32_t extra = le32(src + size - 4);
    if (header < 8 || header > compressed || compressed > size ||
        size > capacity || extra > capacity - size) return false;
    const std::size_t end = size + extra;
    const std::size_t prefix = size - compressed;
    std::size_t in = size - header, out = end;
    std::memcpy(dst, src, size);
    while (out > prefix) {
        if (in <= prefix) return false;
        const std::uint8_t flags = src[--in];
        for (unsigned bit = 0; bit < 8 && out > prefix; ++bit) {
            if (flags & (0x80U >> bit)) {
                if (in - prefix < 2) return false;
                const std::uint8_t hi = src[--in];
                const std::uint8_t lo = src[--in];
                const std::size_t length = (hi >> 4) + 3U;
                const std::size_t distance = ((hi & 15U) << 8) + lo + 3U;
                if (length > out - prefix) return false;
                for (std::size_t i = 0; i < length; ++i) {
                    --out;
                    if (distance >= end - out) return false;
                    dst[out] = dst[out + distance];
                }
            } else {
                if (in <= prefix) return false;
                dst[--out] = src[--in];
            }
        }
    }
    if (in != prefix) return false;
    written = end;
    return true;
}
} // namespace cyber3ds
