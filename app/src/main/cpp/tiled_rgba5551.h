#pragma once
#include "texture_sampler.h"

namespace cyber3ds {
// Decode little-endian RGBA5551, 8x8 Morton tiles into RGBA8888.
// Input and output buffers must not overlap. The low bit controls alpha.
inline bool decodeTiledRgba5551(const std::uint8_t* src, std::size_t srcBytes,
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
            const unsigned r = (p >> 11U) & 31U, g = (p >> 6U) & 31U, b = (p >> 1U) & 31U;
            const auto o = y * stride + x * 4U;
            dst[o] = (r << 3U) | (r >> 2U);
            dst[o+1U] = (g << 3U) | (g >> 2U);
            dst[o+2U] = (b << 3U) | (b >> 2U);
            dst[o+3U] = (p & 1U) ? 255U : 0U;
        }
    }
    return true;
}
// The caller owns the decoded storage; keep it alive while the view is bound.
inline bool decodeTiledRgba5551View(const std::uint8_t* src, std::size_t srcBytes,
        std::size_t width, std::size_t height, std::uint8_t* dst,
        std::size_t dstBytes, std::size_t stride, TextureView& view) noexcept {
    if (!decodeTiledRgba5551(src, srcBytes, width, height, dst, dstBytes, stride))
        return false;
    view = TextureView{dst, dstBytes, width, height, stride};
    return true;
}
} // namespace cyber3ds
