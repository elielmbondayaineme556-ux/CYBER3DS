#pragma once
#include "framebuffer.h"
#include "texture_sampler.h"
#include <cstddef>
#include <cstdint>

namespace cyber3ds {
// Minimal screen-space triangle rasterizer; this is a renderer foundation,
// not a PICA200 command processor or a complete 3DS GPU implementation.
enum class DepthCompare : std::uint8_t { Less, LessEqual, Always, Never, Equal, NotEqual, Greater, GreaterEqual };

// Basic software blend modes; not a complete PICA200 blend unit.
enum class BlendMode : std::uint8_t { SourceOver, Additive };
struct RasterBlend final {
    bool enabled = false;
    BlendMode mode = BlendMode::SourceOver;
};

struct RasterAlphaTest final {
    bool enabled = false;
    DepthCompare compare = DepthCompare::Always;
    std::uint8_t reference = 0U;
};

struct RasterScissor final {
    std::size_t x = 0U, y = 0U, width = 0U, height = 0U;
    bool enabled = false;
};

// Screen-space winding: positive signed area in the rasterizer's edge convention.
enum class CullMode : std::uint8_t { None, Positive, Negative };
struct RasterVertex final {
    float x;
    float y;
    float depth;
    std::uint32_t rgba;
    double u = 0.0, v = 0.0;
};

bool rasterizeTriangle(Framebuffer& target, std::size_t width,
        std::size_t height, float* depthBuffer, std::size_t depthCount,
        const RasterVertex& a, const RasterVertex& b,
        const RasterVertex& c, DepthCompare compare = DepthCompare::Less,
        bool writeDepth = true, std::uint32_t colorMask = 0xFFFFFFFFU,
        RasterScissor scissor = {}, RasterAlphaTest alphaTest = {}, RasterBlend blend = {}, CullMode cull = CullMode::None,
        const TextureView* texture = nullptr, TextureWrap wrap = TextureWrap::Clamp) noexcept;
} // namespace cyber3ds
