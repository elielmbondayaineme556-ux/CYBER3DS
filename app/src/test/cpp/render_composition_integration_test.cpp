#include "gpu_command_processor.h"
#include "dual_screen_display.h"
#include <cassert>
#include <vector>
#include <cstdint>
#include <limits>

int main() {
    using namespace cyber3ds;
    constexpr std::size_t ts = 400U * 4U, bs = 320U * 4U, os = 400U * 4U;
    std::vector<std::uint8_t> top(ts * 240U), bottom(bs * 240U), out(os * 480U);
    std::vector<float> depth(400U * 240U), bottomDepth(320U * 240U);
    Framebuffer t, b;
    assert(t.bind(top.data(), top.size(), 400U, 240U, ts));
    assert(b.bind(bottom.data(), bottom.size(), 320U, 240U, bs));
    GpuCommandProcessor gpu;
    assert(gpu.enqueueClear(0x123456FFU));
    assert(gpu.execute(t, 400U, 240U, depth.data(), depth.size()));
    assert(gpu.pending() == 0U);
    const RasterVertex a{10.0F, 10.0F, 0.5F, 0xFF0000FFU};
    const RasterVertex c{10.0F, 50.0F, 0.5F, 0xFF0000FFU};
    const RasterVertex d{50.0F, 10.0F, 0.5F, 0xFF0000FFU};
    assert(gpu.enqueueTriangle(a, d, c));
    assert(gpu.execute(t, 400U, 240U, depth.data(), depth.size()));
    assert(depth[15U * 400U + 15U] < 0.6F);
    // A farther triangle must not overwrite the nearer one.
    const RasterVertex farA{10.0F, 10.0F, 0.8F, 0x00FF00FFU};
    const RasterVertex farB{50.0F, 10.0F, 0.8F, 0x00FF00FFU};
    const RasterVertex farC{10.0F, 50.0F, 0.8F, 0x00FF00FFU};
    assert(gpu.enqueueTriangle(farA, farB, farC));
    assert(gpu.execute(t, 400U, 240U, depth.data(), depth.size()));
    std::uint32_t nearPixel = 0U;
    assert(t.getPixel(15U, 15U, nearPixel));
    assert((nearPixel >> 24U) > 250U);
    assert(depth[15U * 400U + 15U] < 0.6F);
    // A nearer triangle must replace the previously drawn surface.
    const RasterVertex frontA{10.0F, 10.0F, 0.2F, 0x0000FFFFU};
    const RasterVertex frontB{50.0F, 10.0F, 0.2F, 0x0000FFFFU};
    const RasterVertex frontC{10.0F, 50.0F, 0.2F, 0x0000FFFFU};
    assert(gpu.enqueueTriangle(frontA, frontB, frontC));
    assert(gpu.execute(t, 400U, 240U, depth.data(), depth.size()));
    assert(t.getPixel(15U, 15U, nearPixel));
    assert((nearPixel & 0x0000FF00U) > 0x0000FA00U);
    assert(depth[15U * 400U + 15U] < 0.3F);
    // Invalid commands must not partially clear the framebuffer.
    RasterVertex invalid = frontA;
    invalid.depth = std::numeric_limits<float>::quiet_NaN();
    assert(gpu.enqueueClear(0xFFFFFFFFU));
    assert(gpu.enqueueTriangle(invalid, frontB, frontC));
    assert(!gpu.execute(t, 400U, 240U, depth.data(), depth.size()));
    assert(gpu.pending() == 2U);
    assert(t.getPixel(15U, 15U, nearPixel));
    assert((nearPixel & 0x0000FF00U) > 0x0000FA00U);
    assert(depth[15U * 400U + 15U] < 0.3F);
    gpu.reset();
    assert(gpu.pending() == 0U);
    assert(gpu.enqueueClear(0xABCDEFffU));
    assert(gpu.execute(b, 320U, 240U, bottomDepth.data(), bottomDepth.size()));
    // Clearing resets depth, so a previously occluded triangle can draw.
    assert(bottomDepth[15U * 320U + 15U] == 1.0F);
    assert(gpu.enqueueTriangle(farA, farB, farC));
    assert(gpu.execute(b, 320U, 240U, bottomDepth.data(), bottomDepth.size()));
    std::uint32_t bottomPixel = 0U;
    assert(b.getPixel(15U, 15U, bottomPixel));
    assert((bottomPixel & 0x00FF0000U) > 0x00FA0000U);
    assert(bottomDepth[15U * 320U + 15U] < 0.9F);
    // Rendering the bottom screen must not alter the top screen depth.
    assert(depth[15U * 400U + 15U] < 0.3F);
    assert(composeDualScreens(top.data(), top.size(), ts, bottom.data(),
                              bottom.size(), bs, out.data(), out.size(), os));
    auto pixel = [&](std::size_t x, std::size_t y) {
        const auto i = y * os + x * 4U;
        return (std::uint32_t(out[i]) << 24U) |
               (std::uint32_t(out[i+1U]) << 16U) |
               (std::uint32_t(out[i+2U]) << 8U) | out[i+3U];
    };
    assert(pixel(0U, 0U) == 0x123456FFU);
    assert((pixel(15U, 15U) & 0x0000FF00U) > 0x0000FA00U);
    assert(pixel(399U, 239U) == 0x123456FFU);
    assert(pixel(40U, 240U) == 0xABCDEFFFU);
    assert((pixel(55U, 255U) & 0x00FF0000U) > 0x00FA0000U);
    assert(pixel(359U, 479U) == 0xABCDEFFFU);
    assert(pixel(0U, 240U) == 0x101820FFU);
    // A full command queue must reject additional commands without
    // changing the queued batch; reset must make it reusable.
    for (std::size_t i = 0U; i < GpuCommandProcessor::kMaxCommands; ++i)
        assert(gpu.enqueueClear(0x112233FFU));
    assert(!gpu.enqueueClear(0xFFFFFFFFU));
    assert(!gpu.enqueueTriangle(a, d, c));
    assert(gpu.pending() == GpuCommandProcessor::kMaxCommands);
    gpu.reset();
    assert(gpu.pending() == 0U);
    assert(gpu.enqueueClear(0x556677FFU));
    // An undersized depth buffer must leave both the frame and queue intact.
    assert(!gpu.execute(t, 400U, 240U, depth.data(), depth.size() - 1U));
    assert(gpu.pending() == 1U);
    assert(t.getPixel(0U, 0U, nearPixel) && nearPixel == 0x123456FFU);
    assert(gpu.execute(t, 400U, 240U, depth.data(), depth.size()));
    assert(gpu.pending() == 0U);
    assert(t.getPixel(0U, 0U, nearPixel) && nearPixel == 0x556677FFU);
    // A corrupt depth sample must not be overwritten by a triangle.
    depth[15U * 400U + 15U] = std::numeric_limits<float>::quiet_NaN();
    assert(gpu.enqueueTriangle(a, d, c));
    assert(gpu.execute(t, 400U, 240U, depth.data(), depth.size()));
    assert(t.getPixel(15U, 15U, nearPixel) && nearPixel == 0x556677FFU);
    assert(depth[15U * 400U + 15U] != depth[15U * 400U + 15U]);
    // Two triangles sharing a diagonal must cover it only once, independent
    // of submission order (pixel centers lie exactly on the shared edge).
    const RasterVertex p0{0.0F, 0.0F, 0.5F, 0xFF0000FFU};
    const RasterVertex p1{4.0F, 0.0F, 0.5F, 0xFF0000FFU};
    const RasterVertex p2{4.0F, 4.0F, 0.5F, 0xFF0000FFU};
    const RasterVertex q0{0.0F, 0.0F, 0.5F, 0x00FF00FFU};
    const RasterVertex q1{4.0F, 4.0F, 0.5F, 0x00FF00FFU};
    const RasterVertex q2{0.0F, 4.0F, 0.5F, 0x00FF00FFU};
    for (int order = 0; order < 2; ++order) {
        assert(gpu.enqueueClear(0x000000FFU));
        assert(gpu.execute(t, 400U, 240U, depth.data(), depth.size()));
        if (order == 0) {
            assert(gpu.enqueueTriangle(p0, p1, p2));
            assert(gpu.enqueueTriangle(q0, q1, q2));
        } else {
            assert(gpu.enqueueTriangle(q0, q1, q2));
            assert(gpu.enqueueTriangle(p0, p1, p2));
        }
        assert(gpu.execute(t, 400U, 240U, depth.data(), depth.size()));
        for (std::size_t i = 0; i < 4U; ++i) {
            assert(t.getPixel(i, i, nearPixel));
            assert((nearPixel & 0xFF000000U) > 0xFA000000U);
        }
    }
    // Reversing both windings must preserve shared-edge coverage.
    assert(gpu.enqueueClear(0x000000FFU));
    assert(gpu.enqueueTriangle(p2, p1, p0));
    assert(gpu.enqueueTriangle(q2, q1, q0));
    assert(gpu.execute(t, 400U, 240U, depth.data(), depth.size()));
    for (std::size_t i = 0; i < 4U; ++i) {
        assert(t.getPixel(i, i, nearPixel));
        assert((nearPixel & 0xFF000000U) > 0xFA000000U);
    }
    // Interpolated vertex colors should vary across a triangle.
    const RasterVertex red{0.0F, 0.0F, 0.5F, 0xFF0000FFU};
    const RasterVertex green{8.0F, 0.0F, 0.5F, 0x00FF00FFU};
    const RasterVertex blue{0.0F, 8.0F, 0.5F, 0x0000FFFFU};
    assert(gpu.enqueueClear(0x000000FFU));
    assert(gpu.enqueueTriangle(red, green, blue));
    assert(gpu.execute(t, 400U, 240U, depth.data(), depth.size()));
    std::uint32_t left = 0U, right = 0U;
    assert(t.getPixel(0U, 0U, left));
    assert(t.getPixel(6U, 0U, right));
    assert((left >> 24U) > (right >> 24U));
    assert(((left >> 16U) & 255U) < ((right >> 16U) & 255U));
    // A constant color must survive interpolation without channel darkening.
    const RasterVertex solidA{0.0F, 0.0F, 0.4F, 0x7F80C8FFU};
    const RasterVertex solidB{11.0F, 0.0F, 0.4F, 0x7F80C8FFU};
    const RasterVertex solidC{0.0F, 11.0F, 0.4F, 0x7F80C8FFU};
    assert(gpu.enqueueClear(0U));
    assert(gpu.enqueueTriangle(solidA, solidB, solidC));
    assert(gpu.execute(t, 400U, 240U, depth.data(), depth.size()));
    assert(t.getPixel(2U, 3U, nearPixel) && nearPixel == 0x7F80C8FFU);
    // Equal-depth overlapping surfaces must not overwrite the first surface,
    // even where barycentric weights do not sum to exactly one in float.
    const RasterVertex flatA{0.0F, 0.0F, 0.4F, 0xFF0000FFU};
    const RasterVertex flatB{11.0F, 0.0F, 0.4F, 0xFF0000FFU};
    const RasterVertex flatC{0.0F, 11.0F, 0.4F, 0xFF0000FFU};
    const RasterVertex otherA{0.0F, 0.0F, 0.4F, 0x00FF00FFU};
    const RasterVertex otherB{11.0F, 0.0F, 0.4F, 0x00FF00FFU};
    const RasterVertex otherC{0.0F, 11.0F, 0.4F, 0x00FF00FFU};
    assert(gpu.enqueueClear(0U));
    assert(gpu.enqueueTriangle(flatA, flatB, flatC));
    assert(gpu.enqueueTriangle(otherA, otherB, otherC));
    assert(gpu.execute(t, 400U, 240U, depth.data(), depth.size()));
    for (std::size_t y = 0; y < 5; ++y) {
        for (std::size_t x = 0; x < 5; ++x) {
            assert(t.getPixel(x, y, nearPixel) && nearPixel == 0xFF0000FFU);
            assert(depth[y * 400U + x] == 0.4F);
        }
    }
    // Depth-only clear preserves color and permits subsequent geometry.
    assert(gpu.enqueueClear(0x123456FFU));
    assert(gpu.enqueueClearDepth(0.25F));
    assert(gpu.execute(t, 400U, 240U, depth.data(), depth.size()));
    assert(t.getPixel(2U, 2U, nearPixel) && nearPixel == 0x123456FFU);
    assert(depth[2U * 400U + 2U] == 0.25F);
    assert(gpu.enqueueTriangle(flatA, flatB, flatC));
    assert(gpu.execute(t, 400U, 240U, depth.data(), depth.size()));
    assert(t.getPixel(2U, 2U, nearPixel) && nearPixel == 0x123456FFU);
    assert(gpu.enqueueClearDepth(1.0F));
    assert(gpu.enqueueTriangle(flatA, flatB, flatC));
    assert(gpu.execute(t, 400U, 240U, depth.data(), depth.size()));
    assert(t.getPixel(2U, 2U, nearPixel) && nearPixel == 0xFF0000FFU);
    assert(!gpu.enqueueClearDepth(-0.1F));
    assert(!gpu.enqueueClearDepth(1.1F));
    assert(!gpu.enqueueClearDepth(std::numeric_limits<float>::quiet_NaN()));
    assert(gpu.pending() == 0U);
    // Color-only clear must preserve depth and subsequent occlusion.
    assert(gpu.enqueueClear(0x000000FFU));
    assert(gpu.enqueueTriangle(flatA, flatB, flatC));
    assert(gpu.enqueueClearColor(0x123456FFU));
    assert(gpu.enqueueTriangle(otherA, otherB, otherC));
    assert(gpu.execute(t, 400U, 240U, depth.data(), depth.size()));
    assert(t.getPixel(2U, 2U, nearPixel) && nearPixel == 0x123456FFU);
    assert(depth[2U * 400U + 2U] == 0.4F);
    assert(gpu.pending() == 0U);
    // Depth comparison state persists across batches until reset.
    assert(gpu.enqueueClear(0x000000FFU));
    assert(gpu.enqueueTriangle(flatA, flatB, flatC));
    assert(gpu.enqueueDepthCompare(DepthCompare::LessEqual));
    assert(gpu.enqueueTriangle(otherA, otherB, otherC));
    assert(gpu.execute(t, 400U, 240U, depth.data(), depth.size()));
    assert(t.getPixel(2U, 2U, nearPixel) && nearPixel == 0x00FF00FFU);
    assert(gpu.enqueueTriangle(flatA, flatB, flatC));
    assert(gpu.execute(t, 400U, 240U, depth.data(), depth.size()));
    assert(t.getPixel(2U, 2U, nearPixel) && nearPixel == 0xFF0000FFU);
    gpu.reset();
    assert(gpu.enqueueTriangle(otherA, otherB, otherC));
    assert(gpu.execute(t, 400U, 240U, depth.data(), depth.size()));
    assert(t.getPixel(2U, 2U, nearPixel) && nearPixel == 0xFF0000FFU);
    assert(gpu.enqueueDepthCompare(DepthCompare::Always));
    assert(gpu.enqueueTriangle(otherA, otherB, otherC));
    assert(gpu.execute(t, 400U, 240U, depth.data(), depth.size()));
    assert(t.getPixel(2U, 2U, nearPixel) && nearPixel == 0x00FF00FFU);
    assert(!gpu.enqueueDepthCompare(static_cast<DepthCompare>(255)));

    // Depth writes can be disabled without disabling depth testing.
    gpu.reset();
    assert(gpu.enqueueClear(0x000000FFU));
    assert(gpu.enqueueDepthWrite(false));
    assert(gpu.enqueueTriangle(flatA, flatB, flatC));
    assert(gpu.execute(t, 400U, 240U, depth.data(), depth.size()));
    assert(t.getPixel(2U, 2U, nearPixel) && nearPixel == 0xFF0000FFU);
    assert(depth[2U * 400U + 2U] == 1.0F);
    assert(gpu.enqueueTriangle(otherA, otherB, otherC));
    assert(gpu.execute(t, 400U, 240U, depth.data(), depth.size()));
    assert(t.getPixel(2U, 2U, nearPixel) && nearPixel == 0x00FF00FFU);
    assert(depth[2U * 400U + 2U] == 1.0F);
    assert(gpu.enqueueDepthWrite(true));
    assert(gpu.enqueueTriangle(flatA, flatB, flatC));
    assert(gpu.execute(t, 400U, 240U, depth.data(), depth.size()));
    assert(depth[2U * 400U + 2U] == 0.4F);
    assert(gpu.enqueueDepthWrite(false));
    assert(gpu.enqueueTriangle(otherA, otherB, otherC));
    assert(gpu.execute(t, 400U, 240U, depth.data(), depth.size()));
    assert(t.getPixel(2U, 2U, nearPixel) && nearPixel == 0xFF0000FFU);


    // Exercise every depth comparison at less, equal and greater values.
    const DepthCompare modes[] = {DepthCompare::Never, DepthCompare::Less,
        DepthCompare::LessEqual, DepthCompare::Equal, DepthCompare::NotEqual,
        DepthCompare::Greater, DepthCompare::GreaterEqual, DepthCompare::Always};
    const bool expected[][3] = {{false,false,false}, {true,false,false},
        {true,true,false}, {false,true,false}, {true,false,true},
        {false,false,true}, {false,true,true}, {true,true,true}};
    const float samples[] = {0.2F, 0.4F, 0.8F};
    for (std::size_t m = 0; m < 8; ++m) {
        for (std::size_t j = 0; j < 3; ++j) {
            gpu.reset();
            RasterVertex va = flatA, vb = flatB, vc = flatC;
            va.depth = vb.depth = vc.depth = samples[j];
            assert(gpu.enqueueClear(0x123456FFU));
            assert(gpu.enqueueClearDepth(0.4F));
            assert(gpu.enqueueDepthCompare(modes[m]));
            assert(gpu.enqueueTriangle(va, vb, vc));
            assert(gpu.execute(t, 400U, 240U, depth.data(), depth.size()));
            assert(t.getPixel(2U, 2U, nearPixel));
            assert(nearPixel == (expected[m][j] ? 0xFF0000FFU : 0x123456FFU));
            assert(depth[2U * 400U + 2U] == (expected[m][j] ? samples[j] : 0.4F));
        }
    }

    // Channel masks preserve disabled channels independently of depth writes.
    gpu.reset();
    assert(gpu.enqueueClear(0x12345678U));
    assert(gpu.enqueueColorMask(0xFF000000U));
    assert(gpu.enqueueTriangle(flatA, flatB, flatC));
    assert(gpu.execute(t, 400U, 240U, depth.data(), depth.size()));
    assert(t.getPixel(2U, 2U, nearPixel) && nearPixel == 0xFF345678U);
    assert(depth[2U * 400U + 2U] == 0.4F);
    assert(gpu.enqueueColorMask(0U));
    assert(gpu.enqueueDepthCompare(DepthCompare::Always));
    assert(gpu.enqueueTriangle(otherA, otherB, otherC));
    assert(gpu.execute(t, 400U, 240U, depth.data(), depth.size()));
    assert(t.getPixel(2U, 2U, nearPixel) && nearPixel == 0xFF345678U);
    gpu.reset();
    assert(gpu.enqueueTriangle(otherA, otherB, otherC));
    assert(gpu.enqueueDepthCompare(DepthCompare::Always));
    assert(gpu.enqueueTriangle(otherA, otherB, otherC));
    assert(gpu.execute(t, 400U, 240U, depth.data(), depth.size()));
    assert(t.getPixel(2U, 2U, nearPixel) && nearPixel == 0x00FF00FFU);
}
