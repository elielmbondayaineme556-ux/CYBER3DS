#include "tiled_texture.h"
#include "tiled_texture_upload.h"
#include "tiled_rgb565.h"
#include "tiled_rgba5551.h"
#include "tiled_rgb8.h"
#include "tiled_rgba4444.h"
#include "gpu_command_processor.h"
#include <cassert>
#include <cstdint>
#include <algorithm>
#include <vector>
#include <limits>

int main() {
    constexpr std::size_t w = 8U, h = 8U;
    std::vector<std::uint8_t> pixels(w * h * 4U, 0U);
    std::vector<float> depth(w * h, 0.0F);
    cyber3ds::Framebuffer fb;
    assert(fb.bind(pixels.data(), pixels.size(), w, h, w * 4U));
    cyber3ds::GpuCommandProcessor gpu;
    assert(gpu.enqueueClear(0x112233FFU));
    const cyber3ds::RasterVertex a{1,1,0.25F,0xFF0000FFU};
    const cyber3ds::RasterVertex b{7,1,0.25F,0xFF0000FFU};
    const cyber3ds::RasterVertex c{1,7,0.25F,0xFF0000FFU};
    assert(gpu.enqueueTriangle(a,b,c));
    assert(gpu.pending() == 2U);
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(gpu.pending() == 0U);
    std::uint32_t color = 0U;
    assert(fb.getPixel(0,0,color) && color == 0x112233FFU);
    assert(fb.getPixel(2,2,color) && color == 0xFF0000FFU);
    assert(depth[0] == 1.0F);
    assert(!gpu.execute(fb,w,h,depth.data(),depth.size()-1U));
    const cyber3ds::RasterVertex invalid{1,1,2.0F,0xFFFFFFFFU};
    assert(fb.setPixel(0,0,0xAABBCCDDU));
    std::fill(depth.begin(),depth.end(),0.5F);
    assert(gpu.enqueueClear(0U));
    assert(gpu.enqueueTriangle(invalid,b,c));
    assert(!gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(gpu.pending() == 2U);
    assert(fb.getPixel(0,0,color) && color == 0xAABBCCDDU);
    assert(depth[0] == 0.5F);
    gpu.reset();
    std::vector<std::uint8_t> smallPixels(4U * 4U * 4U, 0U);
    cyber3ds::Framebuffer smallTarget;
    assert(smallTarget.bind(smallPixels.data(), smallPixels.size(), 4U, 4U, 16U));
    assert(gpu.enqueueClear(0x556677FFU));
    assert(!gpu.execute(smallTarget,w,h,depth.data(),depth.size()));
    assert(gpu.pending() == 1U);
    assert(smallTarget.getPixel(0U,0U,color) && color == 0U);
    gpu.reset();
    for (std::size_t i=0;i<cyber3ds::GpuCommandProcessor::kMaxCommands;++i)
        assert(gpu.enqueueClear(0U));
    assert(!gpu.enqueueClear(0U));
    gpu.reset();
    assert(gpu.pending() == 0U);
    // Renderer state persists across successful batches and reset restores defaults.
    assert(gpu.enqueueClear(0x112233FFU));
    assert(gpu.enqueueDepthCompare(cyber3ds::DepthCompare::Always));
    assert(gpu.enqueueDepthWrite(false));
    assert(gpu.enqueueColorMask(0xFF000000U));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(gpu.enqueueTriangle(a,b,c));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(fb.getPixel(2,2,color) && color == 0xFF2233FFU);
    assert(depth[2U*w+2U] == 1.0F);
    gpu.reset();
    assert(gpu.enqueueTriangle(a,b,c));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(fb.getPixel(2,2,color) && color == 0xFF0000FFU);
    assert(depth[2U*w+2U] == 0.25F);
    // Independent color and depth clears must preserve the other buffer.
    assert(gpu.enqueueClearColor(0x12345678U));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(fb.getPixel(2,2,color) && color == 0x12345678U);
    assert(depth[2U*w+2U] == 0.25F);
    assert(gpu.enqueueClearDepth(0.75F));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(fb.getPixel(2,2,color) && color == 0x12345678U);
    assert(depth[2U*w+2U] == 0.75F);
    assert(!gpu.enqueueClearDepth(-0.1F));
    assert(!gpu.enqueueClearDepth(1.1F));
    assert(gpu.pending() == 0U);
    // A rejected batch must not commit state changes or touch either buffer.
    assert(gpu.enqueueColorMask(0x00000000U));
    assert(gpu.enqueueDepthWrite(false));
    assert(gpu.enqueueTriangle(invalid,b,c));
    assert(!gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(gpu.pending() == 3U);
    assert(fb.getPixel(2,2,color) && color == 0x12345678U);
    assert(depth[2U*w+2U] == 0.75F);
    gpu.reset();
    assert(gpu.enqueueTriangle(a,b,c));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(fb.getPixel(2,2,color) && color == 0xFF0000FFU);
    assert(depth[2U*w+2U] == 0.25F);
    // Depth comparisons must remain effective across command batches.
    assert(gpu.enqueueClear(0x000000FFU));
    assert(gpu.enqueueDepthCompare(cyber3ds::DepthCompare::Never));
    assert(gpu.enqueueTriangle(a,b,c));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(fb.getPixel(2,2,color) && color == 0x000000FFU);
    assert(depth[2U*w+2U] == 1.0F);
    assert(gpu.enqueueDepthCompare(cyber3ds::DepthCompare::Less));
    assert(gpu.enqueueTriangle(a,b,c));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(fb.getPixel(2,2,color) && color == 0xFF0000FFU);
    assert(depth[2U*w+2U] == 0.25F);
    assert(gpu.enqueueDepthCompare(cyber3ds::DepthCompare::Never));
    assert(gpu.enqueueTriangle(a,b,c));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(depth[2U*w+2U] == 0.25F);
    // Invalid depth values must never enter the command queue.
    assert(!gpu.enqueueClearDepth(std::numeric_limits<float>::quiet_NaN()));
    assert(!gpu.enqueueClearDepth(std::numeric_limits<float>::infinity()));
    assert(gpu.pending() == 0U);
    assert(gpu.enqueueDepthCompare(cyber3ds::DepthCompare::Always));
    assert(gpu.enqueueTriangle(a,b,c));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(fb.getPixel(2,2,color) && color == 0xFF0000FFU);
    assert(depth[2U*w+2U] == 0.25F);
    // Scissor clips triangles, persists across batches, and resets to disabled.
    gpu.reset();
    assert(gpu.enqueueClear(0x000000FFU));
    assert(gpu.enqueueScissor({2U, 2U, 2U, 2U, true}));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(gpu.enqueueTriangle(a,b,c));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(fb.getPixel(2,2,color) && color == 0xFF0000FFU);
    assert(fb.getPixel(1,1,color) && color == 0x000000FFU);
    assert(depth[1U*w+1U] == 1.0F);
    assert(gpu.enqueueScissor({0U, 0U, 0U, 0U, true}));
    assert(gpu.enqueueTriangle(a,b,c));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(fb.getPixel(1,1,color) && color == 0x000000FFU);
    gpu.reset();
    assert(gpu.enqueueTriangle(a,b,c));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(fb.getPixel(1,1,color) && color == 0xFF0000FFU);
    // Alpha rejection must leave both color and depth untouched.
    gpu.reset();
    assert(gpu.enqueueClear(0x000000FFU));
    assert(gpu.enqueueAlphaTest({true, cyber3ds::DepthCompare::Greater, 255U}));
    assert(gpu.enqueueTriangle(a,b,c));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(fb.getPixel(2,2,color) && color == 0x000000FFU);
    assert(depth[2U*w+2U] == 1.0F);
    assert(gpu.enqueueAlphaTest({true, cyber3ds::DepthCompare::Equal, 255U}));
    assert(gpu.enqueueTriangle(a,b,c));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(fb.getPixel(2,2,color) && color == 0xFF0000FFU);
    assert(depth[2U*w+2U] == 0.25F);
    assert(!gpu.enqueueAlphaTest({true, static_cast<cyber3ds::DepthCompare>(255), 0U}));
    // Source-over blends translucent fragments with the existing framebuffer.
    gpu.reset();
    assert(gpu.enqueueClear(0x0000FFFFU));
    assert(gpu.enqueueBlend({true}));
    const cyber3ds::RasterVertex translucentA{1,1,0.25F,0xFF000080U};
    const cyber3ds::RasterVertex translucentB{7,1,0.25F,0xFF000080U};
    const cyber3ds::RasterVertex translucentC{1,7,0.25F,0xFF000080U};
    assert(gpu.enqueueTriangle(translucentA,translucentB,translucentC));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(fb.getPixel(2,2,color) && color == 0x80007FFFU);
    assert(depth[2U*w+2U] == 0.25F);
    assert(gpu.enqueueClear(0x0000FFFFU));
    assert(gpu.enqueueBlend({false}));
    assert(gpu.enqueueTriangle(translucentA,translucentB,translucentC));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(fb.getPixel(2,2,color) && color == 0xFF000080U);
    // Additive blending saturates channels and rejects unknown enabled modes.
    gpu.reset();
    assert(!gpu.enqueueBlend({true, static_cast<cyber3ds::BlendMode>(255)}));
    assert(gpu.pending() == 0U);
    assert(gpu.enqueueClear(0xC00080FFU));
    assert(gpu.enqueueBlend({true, cyber3ds::BlendMode::Additive}));
    assert(gpu.enqueueTriangle(translucentA,translucentB,translucentC));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(fb.getPixel(2,2,color) && color == 0xFF0080FFU);
    assert(depth[2U*w+2U] == 0.25F);
    // Zero-alpha additive fragments leave the destination unchanged.
    gpu.reset();
    assert(gpu.enqueueClear(0x12345678U));
    assert(gpu.enqueueBlend({true, cyber3ds::BlendMode::Additive}));
    const cyber3ds::RasterVertex transparentA{1,1,0.25F,0xFF000000U};
    const cyber3ds::RasterVertex transparentB{7,1,0.25F,0xFF000000U};
    const cyber3ds::RasterVertex transparentC{1,7,0.25F,0xFF000000U};
    assert(gpu.enqueueDepthWrite(false));
    assert(gpu.enqueueTriangle(transparentA,transparentB,transparentC));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(fb.getPixel(2,2,color) && color == 0x12345678U);
    assert(depth[2U*w+2U] == 1.0F);
    // Overflow in triangle area must reject the entire batch before clearing.
    gpu.reset();
    assert(gpu.enqueueClear(0xFFFFFFFFU));
    const float huge = std::numeric_limits<float>::max();
    const cyber3ds::RasterVertex hugeA{0,0,0.25F,0U};
    const cyber3ds::RasterVertex hugeB{huge,0,0.25F,0U};
    const cyber3ds::RasterVertex hugeC{0,huge,0.25F,0U};
    assert(gpu.enqueueTriangle(hugeA,hugeB,hugeC));
    assert(!gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(gpu.pending() == 2U);
    assert(fb.getPixel(2,2,color) && color == 0x12345678U);
    assert(depth[2U*w+2U] == 1.0F);
    // Opposite winding is culled independently; state persists across batches.
    gpu.reset();
    assert(!gpu.enqueueCull(static_cast<cyber3ds::CullMode>(255)));
    assert(gpu.enqueueClear(0x000000FFU));
    assert(gpu.enqueueCull(cyber3ds::CullMode::Negative));
    assert(gpu.enqueueTriangle(a,b,c));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(fb.getPixel(2,2,color) && color == 0x000000FFU);
    assert(depth[2U*w+2U] == 1.0F);
    assert(gpu.enqueueTriangle(a,c,b));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(fb.getPixel(2,2,color) && color == 0xFF0000FFU);
    assert(gpu.enqueueClear(0x000000FFU));
    assert(gpu.enqueueCull(cyber3ds::CullMode::Positive));
    assert(gpu.enqueueTriangle(a,c,b));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(fb.getPixel(2,2,color) && color == 0x000000FFU);
    assert(gpu.enqueueTriangle(a,b,c));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(fb.getPixel(2,2,color) && color == 0xFF0000FFU);
    gpu.reset();
    assert(gpu.enqueueClear(0x000000FFU));
    assert(gpu.enqueueTriangle(a,c,b));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(fb.getPixel(2,2,color) && color == 0xFF0000FFU);
    // Textured triangles use affine UVs and modulate vertex color.
    const std::uint8_t texels[] = {255,0,0,255, 0,255,0,255,
                                   0,0,255,255, 255,255,255,255};
    const cyber3ds::TextureView texture{texels,sizeof(texels),2,2,8};
    cyber3ds::RasterVertex ta{1,1,0.25F,0xFFFFFFFFU,0,0};
    cyber3ds::RasterVertex tb{7,1,0.25F,0xFFFFFFFFU,1,0};
    cyber3ds::RasterVertex tc{1,7,0.25F,0xFFFFFFFFU,0,1};
    fb.fillRect(0,0,w,h,0x000000FFU);
    std::fill(depth.begin(),depth.end(),1.0F);
    assert(cyber3ds::rasterizeTriangle(fb,w,h,depth.data(),depth.size(),
        ta,tb,tc,cyber3ds::DepthCompare::Less,true,0xFFFFFFFFU,{},{},{},
        cyber3ds::CullMode::None,&texture));
    assert(fb.getPixel(1,1,color) && color == 0xFF0000FFU);
    assert(fb.getPixel(4,1,color) && color == 0x00FF00FFU);
    assert(fb.getPixel(1,4,color) && color == 0x0000FFFFU);
    // Texture binding persists across batches and can be disabled or reset.
    gpu.reset();
    assert(gpu.enqueueClear(0x000000FFU));
    assert(gpu.enqueueTexture(texture, cyber3ds::TextureWrap::Repeat));
    assert(gpu.enqueueTriangle(ta,tb,tc));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(fb.getPixel(4,1,color) && color == 0x00FF00FFU);
    assert(gpu.enqueueClear(0x000000FFU));
    assert(gpu.enqueueTriangle(ta,tb,tc));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(fb.getPixel(1,4,color) && color == 0x0000FFFFU);
    assert(gpu.enqueueNoTexture());
    assert(gpu.enqueueClear(0x000000FFU));
    assert(gpu.enqueueTriangle(ta,tb,tc));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(fb.getPixel(1,4,color) && color == 0xFFFFFFFFU);
    assert(!gpu.enqueueTexture({nullptr,0,0,0,0}));
    assert(!gpu.enqueueTexture(texture,static_cast<cyber3ds::TextureWrap>(255)));
    assert(gpu.pending() == 0U);
    // Two adjacent 8x8 tiles, with distinct Morton positions and ABGR bytes.
    std::vector<std::uint8_t> tiled(512U, 0U), linear(16U * 8U * 4U, 0U);
    tiled[0]=255; tiled[3]=11; // (0,0)
    tiled[4]=255; tiled[7]=22; // (1,0)
    tiled[8]=255; tiled[11]=33; // (0,1)
    tiled[256]=255; tiled[259]=44; // (8,0)
    assert(cyber3ds::decodeTiledRgba8(tiled.data(),tiled.size(),16,8,
        linear.data(),linear.size(),64));
    assert(linear[0]==11 && linear[3]==255);
    assert(linear[4]==22 && linear[7]==255);
    assert(linear[64]==33 && linear[67]==255);
    assert(linear[32]==44 && linear[35]==255);
    assert(!cyber3ds::decodeTiledRgba8(tiled.data(),511,16,8,
        linear.data(),linear.size(),64));
    assert(!cyber3ds::decodeTiledRgba8(tiled.data(),tiled.size(),16,8,
        linear.data(),linear.size()-1,64));
    // Decode directly into a view, then render through the command processor.
    cyber3ds::TextureView decoded{};
    assert(cyber3ds::decodeTiledRgba8View(tiled.data(),tiled.size(),16,8,
        linear.data(),linear.size(),64,decoded));
    assert(decoded.data == linear.data() && decoded.width == 16 && decoded.stride == 64);
    std::uint32_t sampled = 0;
    assert(cyber3ds::sampleNearest(decoded,0.0,0.0,cyber3ds::TextureWrap::Clamp,sampled));
    assert(sampled == 0x0B0000FFU);
    gpu.reset();
    assert(gpu.enqueueClear(0x000000FFU));
    assert(gpu.enqueueTexture(decoded));
    assert(gpu.enqueueTriangle(ta,tb,tc));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    // Pixel center (1.5,1.5) maps to texel (1,0) in the 16x8 texture.
    assert(fb.getPixel(1,1,color) && color == 0x160000FFU);
    gpu.reset(); // release borrowed view before linear storage is destroyed
    // RGB565: red, green, blue and white across tile boundaries.
    std::vector<std::uint8_t> rgb565(256U, 0U), rgba565(16U * 8U * 4U, 0U);
    rgb565[0]=0x00; rgb565[1]=0xF8;
    rgb565[2]=0xE0; rgb565[3]=0x07;
    rgb565[4]=0x1F; rgb565[5]=0x00;
    rgb565[128]=0xFF; rgb565[129]=0xFF;
    assert(cyber3ds::decodeTiledRgb565(rgb565.data(),rgb565.size(),16,8,
        rgba565.data(),rgba565.size(),64));
    assert(rgba565[0]==255 && rgba565[1]==0 && rgba565[2]==0 && rgba565[3]==255);
    assert(rgba565[4]==0 && rgba565[5]==255 && rgba565[6]==0 && rgba565[7]==255);
    assert(rgba565[64]==0 && rgba565[65]==0 && rgba565[66]==255 && rgba565[67]==255);
    assert(rgba565[32]==255 && rgba565[33]==255 && rgba565[34]==255 && rgba565[35]==255);
    assert(!cyber3ds::decodeTiledRgb565(rgb565.data(),255,16,8,rgba565.data(),rgba565.size(),64));
    assert(!cyber3ds::decodeTiledRgb565(rgb565.data(),rgb565.size(),16,8,rgba565.data(),511,64));
    assert(!cyber3ds::decodeTiledRgb565(rgb565.data(),rgb565.size(),16,8,rgba565.data(),rgba565.size(),63));
    // RGBA5551: alpha bit and tile boundary.
    std::vector<std::uint8_t> src5551(256U,0U), dst5551(512U,0U);
    src5551[0]=0x01; src5551[1]=0xF8;
    src5551[2]=0xC0; src5551[3]=0x07;
    src5551[4]=0x3F; src5551[5]=0x00;
    src5551[128]=0xFF; src5551[129]=0xFF;
    assert(cyber3ds::decodeTiledRgba5551(src5551.data(),src5551.size(),16,8,dst5551.data(),dst5551.size(),64));
    assert(dst5551[0]==255 && dst5551[3]==255);
    assert(dst5551[5]==255 && dst5551[7]==0);
    assert(dst5551[66]==255 && dst5551[67]==255);
    assert(dst5551[32]==255 && dst5551[33]==255 && dst5551[34]==255 && dst5551[35]==255);
    assert(!cyber3ds::decodeTiledRgba5551(src5551.data(),255,16,8,dst5551.data(),dst5551.size(),64));
    assert(!cyber3ds::decodeTiledRgba5551(src5551.data(),src5551.size(),16,8,dst5551.data(),511,64));
    // RGBA4444: channel order, alpha, Morton layout and tile boundary.
    std::vector<std::uint8_t> src4444(256U,0U), dst4444(512U,0U);
    src4444[0]=0x4F; src4444[1]=0x12;
    src4444[2]=0x00; src4444[3]=0xF0;
    src4444[4]=0xF0; src4444[5]=0x00;
    src4444[128]=0xFF; src4444[129]=0xFF;
    assert(cyber3ds::decodeTiledRgba4444(src4444.data(),src4444.size(),16,8,dst4444.data(),dst4444.size(),64));
    assert(dst4444[0]==17 && dst4444[1]==34 && dst4444[2]==68 && dst4444[3]==255);
    assert(dst4444[4]==255 && dst4444[5]==0 && dst4444[7]==0);
    assert(dst4444[64]==0 && dst4444[65]==0 && dst4444[66]==255 && dst4444[67]==0);
    assert(dst4444[32]==255 && dst4444[33]==255 && dst4444[34]==255 && dst4444[35]==255);
    assert(!cyber3ds::decodeTiledRgba4444(src4444.data(),255,16,8,dst4444.data(),dst4444.size(),64));
    assert(!cyber3ds::decodeTiledRgba4444(src4444.data(),src4444.size(),16,8,dst4444.data(),511,64));
    assert(!cyber3ds::decodeTiledRgba4444(src4444.data(),src4444.size(),16,8,dst4444.data(),dst4444.size(),63));
    assert(!cyber3ds::decodeTiledRgba4444(nullptr,0,16,8,dst4444.data(),dst4444.size(),64));
    // Decode RGBA4444 and bind the resulting view to the renderer.
    cyber3ds::TextureView view4444{};
    assert(cyber3ds::decodeTiledRgba4444View(src4444.data(),src4444.size(),16,8,
        dst4444.data(),dst4444.size(),64,view4444));
    assert(view4444.data == dst4444.data() && view4444.width == 16);
    assert(cyber3ds::sampleNearest(view4444,0.0,0.0,cyber3ds::TextureWrap::Clamp,sampled));
    assert(sampled == 0x112244FFU);
    assert(!cyber3ds::decodeTiledRgba4444View(src4444.data(),1,16,8,
        dst4444.data(),dst4444.size(),64,view4444));
    assert(view4444.data == dst4444.data() && view4444.width == 16);
    gpu.reset();
    assert(gpu.enqueueClear(0x000000FFU));
    assert(gpu.enqueueTexture(view4444));
    assert(gpu.enqueueTriangle(ta,tb,tc));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(fb.getPixel(1,1,color) && color == 0xFF000000U);
    gpu.reset();
    // RGB565 decoded view: sample and render without copying the view.
    cyber3ds::TextureView view565{};
    assert(cyber3ds::decodeTiledRgb565View(rgb565.data(),rgb565.size(),16,8,
        rgba565.data(),rgba565.size(),64,view565));
    assert(view565.data == rgba565.data() && view565.width == 16);
    assert(cyber3ds::sampleNearest(view565,0.0,0.0,cyber3ds::TextureWrap::Clamp,sampled));
    assert(sampled == 0xFF0000FFU);
    assert(!cyber3ds::decodeTiledRgb565View(rgb565.data(),1,16,8,
        rgba565.data(),rgba565.size(),64,view565));
    assert(view565.data == rgba565.data() && view565.width == 16);
    gpu.reset();
    assert(gpu.enqueueClear(0x000000FFU));
    assert(gpu.enqueueTexture(view565));
    assert(gpu.enqueueTriangle(ta,tb,tc));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(fb.getPixel(1,1,color) && color == 0x00FF00FFU);
    gpu.reset();
    // A padded destination must preserve padding and decode the next row correctly.
    std::vector<std::uint8_t> padded5551(8U * 72U, 0xA5U);
    assert(cyber3ds::decodeTiledRgba5551(src5551.data(),src5551.size(),16,8,
        padded5551.data(),padded5551.size(),72));
    assert(padded5551[64] == 0xA5U && padded5551[71] == 0xA5U);
    assert(padded5551[72] == 0U && padded5551[74] == 255U && padded5551[75] == 255U);
    assert(!cyber3ds::decodeTiledRgba5551(src5551.data(),src5551.size(),16,8,
        padded5551.data(),7U * 72U + 63U,72));
    // RGBA5551 view preserves alpha and can be bound to the renderer.
    cyber3ds::TextureView view5551{};
    assert(cyber3ds::decodeTiledRgba5551View(src5551.data(),src5551.size(),16,8,
        dst5551.data(),dst5551.size(),64,view5551));
    assert(cyber3ds::sampleNearest(view5551,0.0,0.0,cyber3ds::TextureWrap::Clamp,sampled));
    assert(sampled == 0xFF0000FFU);
    // Transparent green remains green in the decoded texture.
    assert(cyber3ds::sampleNearest(view5551, 1.0 / 16.0, 0.0, cyber3ds::TextureWrap::Clamp, sampled));
    assert(sampled == 0x00FF0000U);
    assert(!cyber3ds::decodeTiledRgba5551View(src5551.data(),src5551.size(),16,8,
        dst5551.data(),dst5551.size(),63,view5551));
    assert(view5551.data == dst5551.data() && view5551.stride == 64);
    assert(!cyber3ds::decodeTiledRgba5551View(src5551.data(),1,16,8,
        dst5551.data(),dst5551.size(),64,view5551));
    assert(view5551.data == dst5551.data());
    gpu.reset();
    assert(gpu.enqueueClear(0x000000FFU));
    assert(gpu.enqueueTexture(view5551));
    assert(gpu.enqueueTriangle(ta,tb,tc));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(fb.getPixel(1,1,color) && color == 0x00FF0000U);
    gpu.reset();
    // Invalid RGBA5551 inputs must not replace an existing view or write output.
    const auto saved5551 = view5551;
    const auto savedPixels5551 = dst5551;
    assert(!cyber3ds::decodeTiledRgba5551View(nullptr,256,16,8,
        dst5551.data(),dst5551.size(),64,view5551));
    assert(!cyber3ds::decodeTiledRgba5551View(src5551.data(),src5551.size(),0,8,
        dst5551.data(),dst5551.size(),64,view5551));
    assert(!cyber3ds::decodeTiledRgba5551View(src5551.data(),src5551.size(),
        std::numeric_limits<std::size_t>::max(),8,
        dst5551.data(),dst5551.size(),64,view5551));
    assert(view5551.data == saved5551.data && view5551.bytes == saved5551.bytes &&
        view5551.width == saved5551.width && view5551.height == saved5551.height &&
        view5551.stride == saved5551.stride);
    assert(dst5551 == savedPixels5551);
    // RGB8: BGR byte order, opaque alpha, Morton row and tile boundary.
    std::vector<std::uint8_t> rgb8(384U,0U), out8(8U*72U,0xA5U);
    rgb8[0]=3; rgb8[1]=2; rgb8[2]=1;
    // Pixel center (1.5,1.5) samples texel (1,0), not (0,0).
    rgb8[3]=3; rgb8[4]=2; rgb8[5]=1;
    rgb8[6]=9; rgb8[7]=8; rgb8[8]=7;
    rgb8[192]=30; rgb8[193]=20; rgb8[194]=10;
    cyber3ds::TextureView view8{};
    assert(cyber3ds::decodeTiledRgb8View(rgb8.data(),rgb8.size(),16,8,
        out8.data(),out8.size(),72,view8));
    assert(out8[0]==1 && out8[1]==2 && out8[2]==3 && out8[3]==255);
    assert(out8[72]==7 && out8[73]==8 && out8[74]==9 && out8[75]==255);
    assert(out8[32]==10 && out8[33]==20 && out8[34]==30 && out8[35]==255);
    assert(out8[64]==0xA5 && out8[71]==0xA5);
    assert(cyber3ds::sampleNearest(view8,0.0,0.0,cyber3ds::TextureWrap::Clamp,sampled));
    assert(sampled==0x010203FFU);
    const auto saved8=out8;
    assert(!cyber3ds::decodeTiledRgb8View(rgb8.data(),383,16,8,
        out8.data(),out8.size(),72,view8));
    assert(!cyber3ds::decodeTiledRgb8View(rgb8.data(),rgb8.size(),16,8,
        out8.data(),out8.size(),63,view8));
    assert(view8.data==out8.data() && view8.stride==72 && out8==saved8);
    // RGB8 decoded view can be consumed by the software renderer.
    gpu.reset();
    assert(gpu.enqueueClear(0x000000FFU));
    assert(gpu.enqueueTexture(view8));
    assert(gpu.enqueueTriangle(ta,tb,tc));
    assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(fb.getPixel(1,1,color) && color==0x010203FFU);
    gpu.reset();
    // Unified upload adapter: all supported formats produce a renderable view.
    const cyber3ds::TiledFormat formats[] = {
        cyber3ds::TiledFormat::Rgba8, cyber3ds::TiledFormat::Rgb8,
        cyber3ds::TiledFormat::Rgb565, cyber3ds::TiledFormat::Rgba5551,
        cyber3ds::TiledFormat::Rgba4444
    };
    for (const auto format : formats) {
        std::vector<std::uint8_t> source(256U, 255U), output(256U, 0U);
        cyber3ds::TextureView uploaded{};
        assert(cyber3ds::decodeTiledTextureView(format,source.data(),source.size(),
            8,8,output.data(),output.size(),32,uploaded));
        assert(uploaded.data == output.data() && uploaded.width == 8U);
        assert(cyber3ds::sampleNearest(uploaded,0.0,0.0,cyber3ds::TextureWrap::Clamp,sampled));
        assert(sampled == 0xFFFFFFFFU);
        gpu.reset();
        assert(gpu.enqueueClear(0U));
        assert(gpu.enqueueTexture(uploaded));
        assert(gpu.enqueueTriangle(ta,tb,tc));
        assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
        assert(fb.getPixel(1,1,color) && color == 0xFFFFFFFFU);
        gpu.reset();
        const auto saved = uploaded;
        const auto savedOutput = output;
        assert(!cyber3ds::decodeTiledTextureView(format,source.data(),1,
            8,8,output.data(),output.size(),32,uploaded));
        assert(uploaded.data == saved.data && output == savedOutput);
        assert(!cyber3ds::decodeTiledTextureView(static_cast<cyber3ds::TiledFormat>(255),
            source.data(),source.size(),8,8,output.data(),output.size(),32,uploaded));
        assert(uploaded.data == saved.data && output == savedOutput);
    }
    // Partial edge tiles require complete source tiles, but write only visible pixels.
    for (const auto format : formats) {
        const std::size_t bytesPerPixel = format == cyber3ds::TiledFormat::Rgba8 ? 4U :
            (format == cyber3ds::TiledFormat::Rgb8 ? 3U : 2U);
        std::vector<std::uint8_t> source(4U * 64U * bytesPerPixel, 255U);
        std::vector<std::uint8_t> output(9U * 40U, 0xA5U);
        cyber3ds::TextureView edge{};
        assert(cyber3ds::decodeTiledTextureView(format, source.data(), source.size(),
            9, 9, output.data(), output.size(), 40, edge));
        assert(edge.width == 9U && edge.height == 9U && edge.stride == 40U);
        for (std::size_t y = 0; y < 9U; ++y) {
            for (std::size_t x = 0; x < 36U; ++x) assert(output[y * 40U + x] == 255U);
            for (std::size_t x = 36U; x < 40U; ++x) assert(output[y * 40U + x] == 0xA5U);
        }
        const auto saved = output;
        const auto savedEdge = edge;
        assert(!cyber3ds::decodeTiledTextureView(format, source.data(), source.size()-1U,
            9, 9, output.data(), output.size(), 40, edge));
        assert(!cyber3ds::decodeTiledTextureView(format, source.data(), source.size(),
            9, 9, output.data(), 355U, 40, edge));
        assert(edge.data == savedEdge.data && edge.width == savedEdge.width &&
            edge.height == savedEdge.height && edge.stride == savedEdge.stride && output == saved);
    }
    // Nearest sampling: wrap negative coordinates and clamp endpoints.
    {
        const std::uint8_t texels[] = {1,2,3,255, 4,5,6,255, 7,8,9,255, 10,11,12,255};
        const cyber3ds::TextureView sampleView{texels,sizeof(texels),2,2,8};
        std::uint32_t sampleColor = 0;
        assert(cyber3ds::sampleNearest(sampleView,-0.25,-0.25,cyber3ds::TextureWrap::Repeat,sampleColor));
        assert(sampleColor == 0x0A0B0CFFU);
        assert(cyber3ds::sampleNearest(sampleView,1.0,1.0,cyber3ds::TextureWrap::Repeat,sampleColor));
        assert(sampleColor == 0x010203FFU);
        assert(cyber3ds::sampleNearest(sampleView,1.0,1.0,cyber3ds::TextureWrap::Clamp,sampleColor));
        assert(sampleColor == 0x0A0B0CFFU);
        assert(!cyber3ds::sampleNearest(sampleView,std::numeric_limits<double>::quiet_NaN(),
            0.0,cyber3ds::TextureWrap::Clamp,sampleColor));
        assert(sampleColor == 0x0A0B0CFFU);
    }
    // Invalid texture views must leave the sampled color unchanged.
    {
        const std::uint8_t pixel[] = {12,34,56,255};
        const cyber3ds::TextureView good{pixel,sizeof(pixel),1,1,4};
        std::uint32_t result = 0;
        assert(cyber3ds::sampleNearest(good,0,0,cyber3ds::TextureWrap::Clamp,result));
        assert(result == 0x0C2238FFU);
        auto bad = good;
        bad.bytes = 3;
        assert(!cyber3ds::sampleNearest(bad,0,0,cyber3ds::TextureWrap::Clamp,result));
        bad = good; bad.stride = 0;
        assert(!cyber3ds::sampleNearest(bad,0,0,cyber3ds::TextureWrap::Clamp,result));
        bad = good; bad.data = nullptr;
        assert(!cyber3ds::sampleNearest(bad,0,0,cyber3ds::TextureWrap::Clamp,result));
        bad = good; bad.width = 0;
        assert(!cyber3ds::sampleNearest(bad,0,0,cyber3ds::TextureWrap::Clamp,result));
        bad = good; bad.height = 0;
        assert(!cyber3ds::sampleNearest(bad,0,0,cyber3ds::TextureWrap::Clamp,result));
        bad = good; bad.height = 2;
        assert(!cyber3ds::sampleNearest(bad,0,0,cyber3ds::TextureWrap::Clamp,result));
        assert(!cyber3ds::sampleNearest(good,0,0,static_cast<cyber3ds::TextureWrap>(255),result));
        assert(result == 0x0C2238FFU);
    }
    // Rejected texture commands must not change the pending queue.
    {
        const std::uint8_t pixel[] = {1,2,3,255};
        const cyber3ds::TextureView good{pixel,sizeof(pixel),1,1,4};
        auto bad = good;
        bad.data = nullptr;
        gpu.reset();
        assert(gpu.enqueueClear(0x11223344U));
        assert(!gpu.enqueueTexture(bad));
        assert(gpu.pending() == 1U);
        assert(!gpu.enqueueTexture(good,static_cast<cyber3ds::TextureWrap>(255)));
        assert(gpu.pending() == 1U);
        assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
        assert(fb.getPixel(0,0,color) && color == 0x11223344U);
        gpu.reset();
    }
    // Invalid state enums must not enter or alter the pending queue.
    {
        gpu.reset();
        assert(gpu.enqueueClear(0x12345678U));
        assert(!gpu.enqueueCull(static_cast<cyber3ds::CullMode>(255)));
        assert(!gpu.enqueueDepthCompare(static_cast<cyber3ds::DepthCompare>(255)));
        assert(gpu.pending() == 1U);
        assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
        assert(fb.getPixel(0,0,color) && color == 0x12345678U);
        gpu.reset();
    }
    // Missing depth storage must not consume queued commands or alter color.
    {
        gpu.reset();
        assert(fb.setPixel(0,0,0xAABBCCDDU));
        assert(gpu.enqueueClear(0x102030FFU));
        assert(!gpu.execute(fb,w,h,nullptr,depth.size()));
        assert(gpu.pending() == 1U);
        assert(fb.getPixel(0,0,color) && color == 0xAABBCCDDU);
        assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
        assert(gpu.pending() == 0U);
        assert(fb.getPixel(0,0,color) && color == 0x102030FFU);
        gpu.reset();
    }
    // Texture binding persists across batches until explicitly disabled.
    {
        const std::uint8_t texel[] = {0,255,0,255};
        const cyber3ds::TextureView view{texel,sizeof(texel),1,1,4};
        const cyber3ds::RasterVertex va{1,1,0.25F,0xFFFFFFFFU};
        const cyber3ds::RasterVertex vb{7,1,0.25F,0xFFFFFFFFU};
        const cyber3ds::RasterVertex vc{1,7,0.25F,0xFFFFFFFFU};
        gpu.reset();
        assert(gpu.enqueueTexture(view));
        assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
        assert(gpu.enqueueClear(0U));
        assert(gpu.enqueueTriangle(va,vb,vc));
        assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
        assert(fb.getPixel(2,2,color) && color == 0x00FF00FFU);
        assert(gpu.enqueueNoTexture());
        assert(gpu.enqueueClear(0U));
        assert(gpu.enqueueTriangle(va,vb,vc));
        assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
        assert(fb.getPixel(2,2,color) && color == 0xFFFFFFFFU);
        gpu.reset();
    }
    // A malformed textured triangle must not apply an earlier clear.
    gpu.reset();
    assert(gpu.enqueueClear(0x12345678U));
    std::vector<std::uint8_t> white(256U,255U);
    cyber3ds::TextureView whiteView{};
    std::vector<std::uint8_t> invalidTexturePixels(256U,0U);
    assert(cyber3ds::decodeTiledTextureView(cyber3ds::TiledFormat::Rgba8,
        white.data(),white.size(),8,8,invalidTexturePixels.data(),invalidTexturePixels.size(),32,whiteView));
    assert(gpu.enqueueTexture(whiteView));
    auto invalidTexturedVertex = ta;
    invalidTexturedVertex.u = std::numeric_limits<float>::quiet_NaN();
    assert(gpu.enqueueTriangle(invalidTexturedVertex,tb,tc));
    assert(fb.getPixel(1,1,color));
    const auto beforeInvalid = color;
    assert(!gpu.execute(fb,w,h,depth.data(),depth.size()));
    assert(fb.getPixel(1,1,color) && color == beforeInvalid);
    gpu.reset();
    // Depth clear endpoints are valid; rejected values must not change the queue.
    {
        gpu.reset();
        assert(gpu.enqueueClearDepth(0.0F));
        assert(!gpu.enqueueClearDepth(-0.01F));
        assert(gpu.pending() == 1U);
        assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
        for (std::size_t i = 0; i < w*h; ++i) assert(depth[i] == 0.0F);
        assert(gpu.enqueueClearDepth(1.0F));
        assert(!gpu.enqueueClearDepth(1.01F));
        assert(gpu.pending() == 1U);
        assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
        for (std::size_t i = 0; i < w*h; ++i) assert(depth[i] == 1.0F);
        gpu.reset();
    }
    // Non-finite triangle coordinates must reject the whole batch.
    {
        gpu.reset();
        assert(fb.setPixel(0,0,0x12345678U));
        std::fill(depth.begin(),depth.end(),0.5F);
        auto bad = a;
        bad.x = std::numeric_limits<float>::infinity();
        assert(gpu.enqueueClear(0U));
        assert(gpu.enqueueTriangle(bad,b,c));
        assert(!gpu.execute(fb,w,h,depth.data(),depth.size()));
        assert(gpu.pending() == 2U);
        assert(fb.getPixel(0,0,color) && color == 0x12345678U);
        assert(depth[0] == 0.5F);
        gpu.reset();
    }
    // Invalid triangle depth must not partially clear either buffer.
    {
        gpu.reset();
        assert(fb.setPixel(0,0,0xABCDEF12U));
        std::fill(depth.begin(),depth.end(),0.5F);
        auto bad = a;
        bad.depth = std::numeric_limits<float>::quiet_NaN();
        assert(gpu.enqueueClear(0U));
        assert(gpu.enqueueTriangle(bad,b,c));
        assert(!gpu.execute(fb,w,h,depth.data(),depth.size()));
        assert(gpu.pending() == 2U);
        assert(fb.getPixel(0,0,color) && color == 0xABCDEF12U);
        assert(depth[0] == 0.5F);
        gpu.reset();
    }
    // Degenerate triangles are valid no-ops, not batch failures.
    {
        gpu.reset();
        assert(gpu.enqueueClear(0x112233FFU));
        assert(gpu.enqueueTriangle(a,a,b));
        assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
        assert(gpu.pending() == 0U);
        for (std::size_t y = 0; y < h; ++y) {
            for (std::size_t x = 0; x < w; ++x) {
                assert(fb.getPixel(x,y,color) && color == 0x112233FFU);
                assert(depth[y*w+x] == 1.0F);
            }
        }
        gpu.reset();
    }
    // Scissor extents larger than the framebuffer must be clipped safely.
    {
        gpu.reset();
        assert(gpu.enqueueClear(0x000000FFU));
        assert(gpu.enqueueScissor({2U, 2U, std::numeric_limits<std::size_t>::max(),
                                   std::numeric_limits<std::size_t>::max(), true}));
        assert(gpu.enqueueTriangle(a,b,c));
        assert(gpu.execute(fb,w,h,depth.data(),depth.size()));
        assert(fb.getPixel(2,2,color) && color == 0xFF0000FFU);
        assert(fb.getPixel(1,1,color) && color == 0x000000FFU);
        assert(depth[1U*w+1U] == 1.0F);
        gpu.reset();
    }
    return 0;
}
