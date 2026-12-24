#pragma once
#include "tiled_texture.h"
#include "tiled_rgb8.h"
#include "tiled_rgb565.h"
#include "tiled_rgba5551.h"
#include "tiled_rgba4444.h"

namespace cyber3ds {
// Software texture upload adapter. The caller owns the destination storage.
// Source and destination must not overlap. This is not a PICA register decoder.
enum class TiledFormat : std::uint8_t { Rgba8, Rgb8, Rgb565, Rgba5551, Rgba4444 };
inline bool decodeTiledTextureView(TiledFormat format, const std::uint8_t* src,
        std::size_t srcBytes, std::size_t width, std::size_t height,
        std::uint8_t* dst, std::size_t dstBytes, std::size_t stride,
        TextureView& view) noexcept {
    switch (format) {
        case TiledFormat::Rgba8:
            return decodeTiledRgba8View(src,srcBytes,width,height,dst,dstBytes,stride,view);
        case TiledFormat::Rgb8:
            return decodeTiledRgb8View(src,srcBytes,width,height,dst,dstBytes,stride,view);
        case TiledFormat::Rgb565:
            return decodeTiledRgb565View(src,srcBytes,width,height,dst,dstBytes,stride,view);
        case TiledFormat::Rgba5551:
            return decodeTiledRgba5551View(src,srcBytes,width,height,dst,dstBytes,stride,view);
        case TiledFormat::Rgba4444:
            return decodeTiledRgba4444View(src,srcBytes,width,height,dst,dstBytes,stride,view);
    }
    return false;
}
} // namespace cyber3ds
