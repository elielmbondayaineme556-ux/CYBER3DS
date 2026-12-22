#pragma once
#include "framebuffer.h"
#include <cstddef>
#include <cstdint>

namespace cyber3ds {
// Minimal screen-space triangle rasterizer; this is a renderer foundation,
// not a PICA200 command processor or a complete 3DS GPU implementation.
struct RasterVertex final {
    float x;
    float y;
    float depth;
    std::uint32_t rgba;
};

bool rasterizeTriangle(Framebuffer& target, std::size_t width,
        std::size_t height, float* depthBuffer, std::size_t depthCount,
        const RasterVertex& a, const RasterVertex& b,
        const RasterVertex& c) noexcept;
} // namespace cyber3ds
