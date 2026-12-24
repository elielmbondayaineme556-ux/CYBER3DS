#pragma once
#include "texture_sampler.h"
#include <limits>

namespace cyber3ds {
// Decode 8x8 Morton-tiled, byte-order ABGR RGBA8 texture storage into
// linear RGBA8888. Other PICA texture formats are not supported here.
inline bool decodeTiledRgba8(const std::uint8_t* src, std::size_t srcBytes,
        std::size_t width, std::size_t height, std::uint8_t* dst,
        std::size_t dstBytes, std::size_t dstStride) noexcept {
    if (!src || !dst || !width || !height) return false;
    const auto max = std::numeric_limits<std::size_t>::max();
    if (width > max / 4U) return false;
    const auto row = width * 4U;
    if (dstStride < row || dstBytes < row ||
        height - 1U > (dstBytes - row) / dstStride) return false;
    const auto tilesX = (width - 1U) / 8U + 1U;
    const auto tilesY = (height - 1U) / 8U + 1U;
    if (tilesX > max / 256U || tilesY > max / (tilesX * 256U) ||
        srcBytes < tilesX * tilesY * 256U) return false;
    for (std::size_t y = 0; y < height; ++y) {
        for (std::size_t x = 0; x < width; ++x) {
            const auto morton = (x & 1U) | ((y & 1U) << 1U) |
                ((x & 2U) << 1U) | ((y & 2U) << 2U) |
                ((x & 4U) << 2U) | ((y & 4U) << 3U);
            const auto offset = ((y / 8U) * tilesX + x / 8U) * 256U + morton * 4U;
            const auto out = y * dstStride + x * 4U;
            dst[out] = src[offset + 3U]; dst[out + 1U] = src[offset + 2U];
            dst[out + 2U] = src[offset + 1U]; dst[out + 3U] = src[offset];
        }
    }
    return true;
}
// The caller owns the linear storage and must keep it alive while the view is used.
inline bool decodeTiledRgba8View(const std::uint8_t* src, std::size_t srcBytes,
        std::size_t width, std::size_t height, std::uint8_t* dst,
        std::size_t dstBytes, std::size_t dstStride, TextureView& view) noexcept {
    if (!decodeTiledRgba8(src, srcBytes, width, height, dst, dstBytes, dstStride))
        return false;
    view = TextureView{dst, dstBytes, width, height, dstStride};
    return true;
}
} // namespace cyber3ds
