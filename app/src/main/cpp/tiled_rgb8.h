#pragma once
#include "texture_sampler.h"

namespace cyber3ds {
// Decode BGR byte order RGB8 from 8x8 Morton tiles to linear RGBA8888.
// Source and destination must not overlap; output alpha is opaque.
inline bool decodeTiledRgb8(const std::uint8_t* src, std::size_t srcBytes,
        std::size_t width, std::size_t height, std::uint8_t* dst,
        std::size_t dstBytes, std::size_t stride) noexcept {
    if (!src || !dst || !width || !height) return false;
    const auto max = std::numeric_limits<std::size_t>::max();
    if (width > max / 4U) return false;
    const auto row = width * 4U;
    if (stride < row || dstBytes < row ||
        height - 1U > (dstBytes - row) / stride) return false;
    const auto tx = (width - 1U) / 8U + 1U;
    const auto ty = (height - 1U) / 8U + 1U;
    if (tx > max / 192U || ty > max / (tx * 192U) ||
        srcBytes < tx * ty * 192U) return false;
    for (std::size_t y = 0; y < height; ++y) {
        for (std::size_t x = 0; x < width; ++x) {
            const auto m = (x & 1U) | ((y & 1U) << 1U) |
                ((x & 2U) << 1U) | ((y & 2U) << 2U) |
                ((x & 4U) << 2U) | ((y & 4U) << 3U);
            const auto i = ((y / 8U) * tx + x / 8U) * 192U + m * 3U;
            const auto o = y * stride + x * 4U;
            dst[o] = src[i+2U]; dst[o+1U] = src[i+1U];
            dst[o+2U] = src[i]; dst[o+3U] = 255U;
        }
    }
    return true;
}
inline bool decodeTiledRgb8View(const std::uint8_t* src, std::size_t srcBytes,
        std::size_t width, std::size_t height, std::uint8_t* dst,
        std::size_t dstBytes, std::size_t stride, TextureView& view) noexcept {
    if (!decodeTiledRgb8(src,srcBytes,width,height,dst,dstBytes,stride)) return false;
    view = TextureView{dst,dstBytes,width,height,stride};
    return true;
}
} // namespace cyber3ds
