#pragma once
#include "gpu_rasterizer.h"
#include <array>
#include <cstddef>
#include <cstdint>

namespace cyber3ds {
enum class GpuCommandType : std::uint8_t { Clear, Triangle, ClearDepth, ClearColor, SetDepthCompare, SetDepthWrite, SetColorMask, SetScissor, SetAlphaTest, SetBlend, SetCull, SetTexture };
struct GpuCommand final {
    GpuCommandType type = GpuCommandType::Clear;
    std::uint32_t color = 0U;
    float depth = 1.0F;
    bool writeDepth = true;
    std::uint32_t colorMask = 0xFFFFFFFFU;
    DepthCompare compare = DepthCompare::Less;
    RasterScissor scissor{};
    RasterAlphaTest alphaTest{};
    RasterBlend blend{};
    CullMode cull = CullMode::None;
    RasterVertex a{}, b{}, c{};
    TextureView texture{};
    TextureWrap wrap = TextureWrap::Clamp;
    bool textured = false;
};

// Fixed-capacity software command stream for renderer bring-up.
// It is not the Nintendo PICA200 command format.
class GpuCommandProcessor final {
public:
    static constexpr std::size_t kMaxCommands = 256U;
    bool enqueueClear(std::uint32_t rgba) noexcept;
    // Borrowed texel storage must remain valid and unchanged through execution
    // and until the binding is replaced, disabled, or reset.
    bool enqueueTexture(TextureView texture, TextureWrap wrap = TextureWrap::Clamp) noexcept;
    bool enqueueNoTexture() noexcept;
    bool enqueueCull(CullMode cull) noexcept;
    bool enqueueBlend(RasterBlend blend) noexcept;
    bool enqueueAlphaTest(RasterAlphaTest alphaTest) noexcept;
    bool enqueueScissor(RasterScissor scissor) noexcept;
    bool enqueueDepthWrite(bool enabled) noexcept;
    bool enqueueColorMask(std::uint32_t mask) noexcept;
    bool enqueueDepthCompare(DepthCompare compare) noexcept;
    bool enqueueClearColor(std::uint32_t rgba) noexcept;
    bool enqueueClearDepth(float depth) noexcept;
    bool enqueueTriangle(const RasterVertex& a, const RasterVertex& b,
                         const RasterVertex& c) noexcept;
    void reset() noexcept;
    std::size_t pending() const noexcept { return commandCount_; }
    bool execute(Framebuffer& target, std::size_t width, std::size_t height,
                 float* depthBuffer, std::size_t depthCount) noexcept;
private:
    std::array<GpuCommand, kMaxCommands> commands_{};
    std::size_t commandCount_ = 0U;
    TextureView texture_{};
    TextureWrap wrap_ = TextureWrap::Clamp;
    bool textured_ = false;
    RasterScissor scissor_{};
    RasterAlphaTest alphaTest_{};
    RasterBlend blend_{};
    CullMode cull_ = CullMode::None;
    bool writeDepth_ = true;
    std::uint32_t colorMask_ = 0xFFFFFFFFU;
    DepthCompare compare_ = DepthCompare::Less;
};
} // namespace cyber3ds
