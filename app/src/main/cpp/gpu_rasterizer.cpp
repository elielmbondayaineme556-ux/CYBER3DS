#include "gpu_rasterizer.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace cyber3ds {
namespace {
float edge(const RasterVertex& a, const RasterVertex& b,
           float x, float y) noexcept {
    return (x - a.x) * (b.y - a.y) - (y - a.y) * (b.x - a.x);
}
// Screen coordinates grow downwards. Normalize the edge direction so
// adjacent triangles own exactly one copy of their shared boundary.
bool topLeft(const RasterVertex& a, const RasterVertex& b, float area) noexcept {
    const float dx = area < 0.0F ? b.x - a.x : a.x - b.x;
    const float dy = area < 0.0F ? b.y - a.y : a.y - b.y;
    return dy < 0.0F || (dy == 0.0F && dx > 0.0F);
}
std::uint8_t channel(std::uint32_t color, unsigned shift) noexcept {
    return static_cast<std::uint8_t>(color >> shift);
}
}
bool rasterizeTriangle(Framebuffer& target, std::size_t width,
        std::size_t height, float* depthBuffer, std::size_t depthCount,
        const RasterVertex& a, const RasterVertex& b,
        const RasterVertex& c, DepthCompare compare, bool writeDepth, std::uint32_t colorMask, RasterScissor scissor, RasterAlphaTest alphaTest, RasterBlend blend, CullMode cull, const TextureView* texture, TextureWrap wrap) noexcept {
    if (!width || !height || width > std::numeric_limits<std::size_t>::max() / height ||
        width > target.width() || height > target.height() ||
        !depthBuffer || depthCount < width * height) return false;
    if (compare != DepthCompare::Less && compare != DepthCompare::LessEqual &&
        compare != DepthCompare::Always && compare != DepthCompare::Never &&
        compare != DepthCompare::Equal && compare != DepthCompare::NotEqual &&
        compare != DepthCompare::Greater && compare != DepthCompare::GreaterEqual) return false;
    if (alphaTest.enabled && alphaTest.compare != DepthCompare::Less &&
        alphaTest.compare != DepthCompare::LessEqual && alphaTest.compare != DepthCompare::Always &&
        alphaTest.compare != DepthCompare::Never && alphaTest.compare != DepthCompare::Equal &&
        alphaTest.compare != DepthCompare::NotEqual && alphaTest.compare != DepthCompare::Greater &&
        alphaTest.compare != DepthCompare::GreaterEqual) return false;
    if (blend.enabled && blend.mode != BlendMode::SourceOver && blend.mode != BlendMode::Additive) return false;
    if (cull != CullMode::None && cull != CullMode::Positive && cull != CullMode::Negative) return false;
    std::uint32_t sample = 0U;
    if (texture && !sampleNearest(*texture, 0.0, 0.0, wrap, sample)) return false;
    const RasterVertex vertices[] = {a, b, c};
    for (const auto& v : vertices) {
        if (texture && (!std::isfinite(v.u) || !std::isfinite(v.v))) return false;
        if (!std::isfinite(v.x) || !std::isfinite(v.y) ||
            !std::isfinite(v.depth) || v.depth < 0.0F || v.depth > 1.0F)
            return false;
    }
    const float area = edge(a, b, c.x, c.y);
    if (!std::isfinite(area)) return false;
    if (std::fabs(area) < 0.000001F) return true;
    if ((cull == CullMode::Positive && area > 0.0F) ||
        (cull == CullMode::Negative && area < 0.0F)) return true;
    const float minX = std::min({a.x, b.x, c.x});
    const float maxX = std::max({a.x, b.x, c.x});
    const float minY = std::min({a.y, b.y, c.y});
    const float maxY = std::max({a.y, b.y, c.y});
    if (maxX < 0.0F || maxY < 0.0F ||
        minX >= static_cast<float>(width) || minY >= static_cast<float>(height))
        return true;
    const auto x0 = static_cast<std::size_t>(std::max(0.0F, std::floor(minX)));
    const auto y0 = static_cast<std::size_t>(std::max(0.0F, std::floor(minY)));
    const auto x1 = static_cast<std::size_t>(std::min(static_cast<float>(width - 1U), std::ceil(maxX)));
    const auto y1 = static_cast<std::size_t>(std::min(static_cast<float>(height - 1U), std::ceil(maxY)));
    std::size_t firstX = x0, firstY = y0, lastX = x1, lastY = y1;
    if (scissor.enabled) {
        if (!scissor.width || !scissor.height || scissor.x >= width || scissor.y >= height) return true;
        firstX = std::max(firstX, scissor.x);
        firstY = std::max(firstY, scissor.y);
        lastX = std::min(lastX, scissor.x + std::min(scissor.width, width - scissor.x) - 1U);
        lastY = std::min(lastY, scissor.y + std::min(scissor.height, height - scissor.y) - 1U);
        if (firstX > lastX || firstY > lastY) return true;
    }
    for (std::size_t y = firstY; y <= lastY; ++y) {
        for (std::size_t x = firstX; x <= lastX; ++x) {
            const float px = static_cast<float>(x) + 0.5F;
            const float py = static_cast<float>(y) + 0.5F;
            const float wa = edge(b, c, px, py) / area;
            const float wb = edge(c, a, px, py) / area;
            const float wc = edge(a, b, px, py) / area;
            if (!std::isfinite(wa) || !std::isfinite(wb) || !std::isfinite(wc)) continue;
            if (wa < 0.0F || wb < 0.0F || wc < 0.0F ||
                (wa == 0.0F && !topLeft(b, c, area)) ||
                (wb == 0.0F && !topLeft(c, a, area)) ||
                (wc == 0.0F && !topLeft(a, b, area))) continue;
            const float z = a.depth + wb * (b.depth - a.depth) + wc * (c.depth - a.depth);
            const std::size_t index = y * width + x;
            if (!std::isfinite(z) || !std::isfinite(depthBuffer[index]) ||
                (compare == DepthCompare::Less && z >= depthBuffer[index]) ||
                (compare == DepthCompare::LessEqual && z > depthBuffer[index]) ||
                compare == DepthCompare::Never ||
                (compare == DepthCompare::Equal && z != depthBuffer[index]) ||
                (compare == DepthCompare::NotEqual && z == depthBuffer[index]) ||
                (compare == DepthCompare::Greater && z <= depthBuffer[index]) ||
                (compare == DepthCompare::GreaterEqual && z < depthBuffer[index])) continue;
            const unsigned shifts[] = {24U, 16U, 8U, 0U};
            std::uint32_t rgba = 0U;
            for (const unsigned shift : shifts) {
                const float ca = channel(a.rgba, shift);
                const float value = ca + wb * (channel(b.rgba, shift) - ca) +
                        wc * (channel(c.rgba, shift) - ca);
                rgba = (rgba << 8U) | static_cast<std::uint8_t>(
                        std::max(0.0F, std::min(255.0F, std::round(value))));
            }
            if (texture) {
                const double u = (1.0 - wb - wc) * a.u + wb * b.u + wc * c.u;
                const double v = (1.0 - wb - wc) * a.v + wb * b.v + wc * c.v;
                if (!sampleNearest(*texture, u, v, wrap, sample)) return false;
                std::uint32_t modulated = 0U;
                for (const unsigned shift : {24U, 16U, 8U, 0U}) {
                    const unsigned value = (unsigned(channel(rgba, shift)) * channel(sample, shift) + 127U) / 255U;
                    modulated = (modulated << 8U) | value;
                }
                rgba = modulated;
            }
            if (alphaTest.enabled) {
                const auto alpha = channel(rgba, 0U);
                const auto ref = alphaTest.reference;
                const auto op = alphaTest.compare;
                if (op == DepthCompare::Never ||
                    (op == DepthCompare::Less && alpha >= ref) ||
                    (op == DepthCompare::LessEqual && alpha > ref) ||
                    (op == DepthCompare::Equal && alpha != ref) ||
                    (op == DepthCompare::NotEqual && alpha == ref) ||
                    (op == DepthCompare::Greater && alpha <= ref) ||
                    (op == DepthCompare::GreaterEqual && alpha < ref)) continue;
            }
            if (colorMask != 0U) {
                if (blend.enabled || colorMask != 0xFFFFFFFFU) {
                    std::uint32_t previous = 0U;
                    if (!target.getPixel(x, y, previous)) return false;
                    if (blend.enabled) {
                        const unsigned alpha = channel(rgba, 0U);
                        std::uint32_t blended = 0U;
                        for (const unsigned shift : {24U, 16U, 8U}) {
                            const unsigned value = blend.mode == BlendMode::Additive
                                ? std::min(255U, static_cast<unsigned>(channel(previous, shift)) +
                                    (channel(rgba, shift) * alpha + 127U) / 255U)
                                : (channel(rgba, shift) * alpha +
                                    channel(previous, shift) * (255U - alpha) + 127U) / 255U;
                            blended = (blended << 8U) | value;
                        }
                        const unsigned outAlpha = blend.mode == BlendMode::Additive
                            ? std::min(255U, alpha + static_cast<unsigned>(channel(previous, 0U)))
                            : alpha + (channel(previous, 0U) * (255U - alpha) + 127U) / 255U;
                        rgba = (blended << 8U) | outAlpha;
                    }
                    rgba = (rgba & colorMask) | (previous & ~colorMask);
                }
                if (!target.setPixel(x, y, rgba)) return false;
            }
            if (writeDepth) depthBuffer[index] = z;
        }
    }
    return true;
}
} // namespace cyber3ds
