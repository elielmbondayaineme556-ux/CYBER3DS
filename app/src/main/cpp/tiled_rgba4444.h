#pragma once
#include "texture_sampler.h"

namespace cyber3ds {
// Little-endian RGBA4444 in 8x8 Morton tiles. Buffers must not overlap.
inline bool decodeTiledRgba4444(const std::uint8_t* src, std::size_t srcBytes,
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
    if (tx > max / 128U || ty > max / (tx * 128U) ||
        srcBytes < tx * ty * 128U) return false;
    for (std::size_t y = 0; y < height; ++y) {
        for (std::size_t x = 0; x < width; ++x) {
            const auto m = (x & 1U) | ((y & 1U) << 1U) |
                ((x & 2U) << 1U) | ((y & 2U) << 2U) |
                ((x & 4U) << 2U) | ((y & 4U) << 3U);
            const auto i = ((y / 8U) * tx + x / 8U) * 128U + m * 2U;
            const unsigned p = unsigned(src[i]) | (unsigned(src[i+1U]) << 8U);
            const auto o = y * stride + x * 4U;
            dst[o] = ((p >> 12U) & 15U) * 17U;
            dst[o+1U] = ((p >> 8U) & 15U) * 17U;
            dst[o+2U] = ((p >> 4U) & 15U) * 17U;
            dst[o+3U] = (p & 15U) * 17U;
        }
    }
    return true;
}
// The caller owns the linear storage and must keep it alive while the view is used.
inline bool decodeTiledRgba4444View(const std::uint8_t* src, std::size_t srcBytes,
        std::size_t width, std::size_t height, std::uint8_t* dst,
        std::size_t dstBytes, std::size_t stride, TextureView& view) noexcept {
    if (!decodeTiledRgba4444(src, srcBytes, width, height, dst, dstBytes, stride))
        return false;
    view = TextureView{dst, dstBytes, width, height, stride};
    return true;
}
} // namespace cyber3ds
