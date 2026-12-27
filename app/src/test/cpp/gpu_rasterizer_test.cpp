#include "gpu_rasterizer.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <limits>
#include <vector>

int main() {
    constexpr std::size_t width = 8U, height = 8U;
    std::vector<std::uint8_t> pixels(width * height * 4U, 0U);
    std::vector<float> depth(width * height, 1.0F);
    cyber3ds::Framebuffer frame;
    assert(frame.bind(pixels.data(), pixels.size(), width, height, width * 4U));
    const cyber3ds::RasterVertex a{1.0F, 1.0F, 0.4F, 0xFF0000FFU};
    const cyber3ds::RasterVertex b{7.0F, 1.0F, 0.4F, 0xFF0000FFU};
    const cyber3ds::RasterVertex c{1.0F, 7.0F, 0.4F, 0xFF0000FFU};
    assert(cyber3ds::rasterizeTriangle(frame, width, height, depth.data(), depth.size(), a, b, c));
    std::uint32_t color = 0U;
    assert(frame.getPixel(2U, 2U, color) && color == 0xFF0000FFU);
    assert(frame.getPixel(7U, 7U, color) && color == 0U);
    const cyber3ds::RasterVertex nearA{1.0F, 1.0F, 0.2F, 0x00FF00FFU};
    const cyber3ds::RasterVertex nearB{7.0F, 1.0F, 0.2F, 0x00FF00FFU};
    const cyber3ds::RasterVertex nearC{1.0F, 7.0F, 0.2F, 0x00FF00FFU};
    assert(cyber3ds::rasterizeTriangle(frame, width, height, depth.data(), depth.size(), nearA, nearB, nearC));
    assert(frame.getPixel(2U, 2U, color) && color == 0x00FF00FFU);

    // A farther primitive must not overwrite the nearer fragment.
    const cyber3ds::RasterVertex farA{1.0F, 1.0F, 0.8F, 0xFFFF00FFU};
    const cyber3ds::RasterVertex farB{7.0F, 1.0F, 0.8F, 0xFFFF00FFU};
    const cyber3ds::RasterVertex farC{1.0F, 7.0F, 0.8F, 0xFFFF00FFU};
    assert(cyber3ds::rasterizeTriangle(frame, width, height, depth.data(), depth.size(), farA, farB, farC));
    assert(frame.getPixel(2U, 2U, color) && color == 0x00FF00FFU);

    // Reversed winding and partial clipping should still rasterize safely.
    std::fill(pixels.begin(), pixels.end(), 0U);
    std::fill(depth.begin(), depth.end(), 1.0F);
    const cyber3ds::RasterVertex clipA{-2.0F, -2.0F, 0.3F, 0xFFFFFFFFU};
    const cyber3ds::RasterVertex clipB{-2.0F, 5.0F, 0.3F, 0xFFFFFFFFU};
    const cyber3ds::RasterVertex clipC{5.0F, -2.0F, 0.3F, 0xFFFFFFFFU};
    assert(cyber3ds::rasterizeTriangle(frame, width, height, depth.data(), depth.size(), clipA, clipB, clipC));
    assert(frame.getPixel(0U, 0U, color) && color == 0xFFFFFFFFU);
    assert(frame.getPixel(7U, 7U, color) && color == 0U);
    assert(!cyber3ds::rasterizeTriangle(frame, width, height, depth.data(), 1U, a, b, c));
    std::vector<float> oversizedDepth((width + 1U) * height, 1.0F);
    assert(!cyber3ds::rasterizeTriangle(frame, width + 1U, height,
            oversizedDepth.data(), oversizedDepth.size(), a, b, c));
    const cyber3ds::RasterVertex invalid{1.0F, 1.0F, 2.0F, 0xFFFFFFFFU};
    assert(!cyber3ds::rasterizeTriangle(frame, width, height, depth.data(), depth.size(), invalid, b, c));
    const cyber3ds::RasterVertex nanVertex{
        std::numeric_limits<float>::quiet_NaN(), 1.0F, 0.2F, 0xFFFFFFFFU};
    const cyber3ds::RasterVertex infiniteVertex{
        1.0F, std::numeric_limits<float>::infinity(), 0.2F, 0xFFFFFFFFU};
    assert(!cyber3ds::rasterizeTriangle(frame, width, height, depth.data(),
            depth.size(), nanVertex, b, c));
    assert(!cyber3ds::rasterizeTriangle(frame, width, height, depth.data(),
            depth.size(), infiniteVertex, b, c));

    // Vertex RGBA values are interpolated across the triangle.
    std::fill(pixels.begin(), pixels.end(), 0U);
    std::fill(depth.begin(), depth.end(), 1.0F);
    const cyber3ds::RasterVertex red{1.0F, 1.0F, 0.4F, 0xFF0000FFU};
    const cyber3ds::RasterVertex green{7.0F, 1.0F, 0.4F, 0x00FF00FFU};
    const cyber3ds::RasterVertex blue{1.0F, 7.0F, 0.4F, 0x0000FFFFU};
    assert(cyber3ds::rasterizeTriangle(frame, width, height, depth.data(),
            depth.size(), red, green, blue));
    assert(frame.getPixel(2U, 2U, color) && color == 0x804040FFU);

    // Channel masks preserve disabled channels, independently of depth writes.
    std::fill(pixels.begin(), pixels.end(), 0U);
    std::fill(depth.begin(), depth.end(), 1.0F);
    assert(frame.setPixel(2U, 2U, 0x12345678U));
    assert(cyber3ds::rasterizeTriangle(frame, width, height, depth.data(),
            depth.size(), a, b, c, cyber3ds::DepthCompare::Always, false,
            0xFF00FF00U));
    assert(frame.getPixel(2U, 2U, color) && color == 0xFF340078U);
    assert(depth[2U * width + 2U] == 1.0F);
    assert(cyber3ds::rasterizeTriangle(frame, width, height, depth.data(),
            depth.size(), a, b, c, cyber3ds::DepthCompare::Always, true, 0U));
    assert(frame.getPixel(2U, 2U, color) && color == 0xFF340078U);
    assert(depth[2U * width + 2U] == 0.4F);

    // Degenerate and fully off-screen triangles must be harmless no-ops.
    std::fill(pixels.begin(), pixels.end(), 0U);
    std::fill(depth.begin(), depth.end(), 1.0F);
    const cyber3ds::RasterVertex lineA{1.0F, 1.0F, 0.2F, 0xFFFFFFFFU};
    const cyber3ds::RasterVertex lineB{3.0F, 3.0F, 0.2F, 0xFFFFFFFFU};
    const cyber3ds::RasterVertex lineC{5.0F, 5.0F, 0.2F, 0xFFFFFFFFU};
    assert(cyber3ds::rasterizeTriangle(frame, width, height, depth.data(),
            depth.size(), lineA, lineB, lineC));
    assert(std::all_of(pixels.begin(), pixels.end(),
            [](std::uint8_t value) { return value == 0U; }));
    assert(std::all_of(depth.begin(), depth.end(),
            [](float value) { return value == 1.0F; }));

    const cyber3ds::RasterVertex offA{20.0F, 20.0F, 0.2F, 0xFFFFFFFFU};
    const cyber3ds::RasterVertex offB{24.0F, 20.0F, 0.2F, 0xFFFFFFFFU};
    const cyber3ds::RasterVertex offC{20.0F, 24.0F, 0.2F, 0xFFFFFFFFU};
    assert(cyber3ds::rasterizeTriangle(frame, width, height, depth.data(),
            depth.size(), offA, offB, offC));
    assert(std::all_of(pixels.begin(), pixels.end(),
            [](std::uint8_t value) { return value == 0U; }));
    assert(std::all_of(depth.begin(), depth.end(),
            [](float value) { return value == 1.0F; }));

    // Alpha testing rejects fragments before color or depth is committed.
    std::fill(pixels.begin(), pixels.end(), 0U);
    std::fill(depth.begin(), depth.end(), 1.0F);
    const cyber3ds::RasterAlphaTest rejectOpaque{
        true, cyber3ds::DepthCompare::Less, 0xFFU};
    assert(cyber3ds::rasterizeTriangle(frame, width, height, depth.data(),
            depth.size(), a, b, c, cyber3ds::DepthCompare::Less, true,
            0xFFFFFFFFU, {}, rejectOpaque));
    assert(frame.getPixel(2U, 2U, color) && color == 0U);
    assert(depth[2U * width + 2U] == 1.0F);

    // Scissor bounds constrain both color and depth writes.
    const cyber3ds::RasterScissor smallScissor{2U, 2U, 2U, 2U, true};
    assert(cyber3ds::rasterizeTriangle(frame, width, height, depth.data(),
            depth.size(), a, b, c, cyber3ds::DepthCompare::Less, true,
            0xFFFFFFFFU, smallScissor));
    assert(frame.getPixel(2U, 2U, color) && color == 0xFF0000FFU);
    assert(frame.getPixel(4U, 2U, color) && color == 0U);
    assert(depth[2U * width + 2U] == 0.4F);
    assert(depth[2U * width + 4U] == 1.0F);

    // Texture sampling modulates interpolated vertex color with RGBA texels.
    std::fill(pixels.begin(), pixels.end(), 0U);
    std::fill(depth.begin(), depth.end(), 1.0F);
    const std::array<std::uint8_t, 4> texel{{128U, 64U, 32U, 255U}};
    const cyber3ds::TextureView texture{
        texel.data(), texel.size(), 1U, 1U, 4U};
    const cyber3ds::RasterVertex ta{1.0F, 1.0F, 0.3F, 0xFFFFFFFFU, 0.0, 0.0};
    const cyber3ds::RasterVertex tb{7.0F, 1.0F, 0.3F, 0xFFFFFFFFU, 1.0, 0.0};
    const cyber3ds::RasterVertex tc{1.0F, 7.0F, 0.3F, 0xFFFFFFFFU, 0.0, 1.0};
    assert(cyber3ds::rasterizeTriangle(frame, width, height, depth.data(),
            depth.size(), ta, tb, tc, cyber3ds::DepthCompare::Less, true,
            0xFFFFFFFFU, {}, {}, {}, cyber3ds::CullMode::None, &texture));
    assert(frame.getPixel(2U, 2U, color) && color == 0x804020FFU);

    // Source-over blending combines translucent source with destination.
    std::fill(pixels.begin(), pixels.end(), 0U);
    std::fill(depth.begin(), depth.end(), 1.0F);
    const cyber3ds::RasterBlend sourceOver{true, cyber3ds::BlendMode::SourceOver};
    const cyber3ds::RasterVertex ba{1.0F, 1.0F, 0.3F, 0xFF000080U};
    const cyber3ds::RasterVertex bb{7.0F, 1.0F, 0.3F, 0xFF000080U};
    const cyber3ds::RasterVertex bc{1.0F, 7.0F, 0.3F, 0xFF000080U};
    assert(cyber3ds::rasterizeTriangle(frame, width, height, depth.data(),
            depth.size(), ba, bb, bc, cyber3ds::DepthCompare::Less, true,
            0xFFFFFFFFU, {}, {}, sourceOver));
    assert(frame.getPixel(2U, 2U, color) && color == 0x80000080U);

    // Back-face culling rejects the selected winding without writes.
    std::fill(pixels.begin(), pixels.end(), 0U);
    std::fill(depth.begin(), depth.end(), 1.0F);
    assert(cyber3ds::rasterizeTriangle(frame, width, height, depth.data(),
            depth.size(), a, b, c, cyber3ds::DepthCompare::Less, true,
            0xFFFFFFFFU, {}, {}, {}, cyber3ds::CullMode::Positive));
    assert(std::all_of(pixels.begin(), pixels.end(),
            [](std::uint8_t value) { return value == 0U; }));
    assert(std::all_of(depth.begin(), depth.end(),
            [](float value) { return value == 1.0F; }));
    return 0;
}
