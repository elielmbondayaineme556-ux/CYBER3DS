#include "gpu_command_processor.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace cyber3ds {
namespace {
bool validVertex(const RasterVertex& v) noexcept {
    return std::isfinite(v.x) && std::isfinite(v.y) &&
           std::isfinite(v.depth) && v.depth >= 0.0F && v.depth <= 1.0F;
}
bool validCompare(DepthCompare c) noexcept {
    return c == DepthCompare::Less || c == DepthCompare::LessEqual || c == DepthCompare::Always ||
           c == DepthCompare::Never || c == DepthCompare::Equal || c == DepthCompare::NotEqual ||
           c == DepthCompare::Greater || c == DepthCompare::GreaterEqual;
}
bool validCommand(const GpuCommand& command) noexcept {
    switch (command.type) {
        case GpuCommandType::SetTexture: {
            std::uint32_t sample = 0U;
            return !command.textured || sampleNearest(command.texture, 0.0, 0.0, command.wrap, sample);
        }
        case GpuCommandType::Clear:
        case GpuCommandType::ClearColor:
            return true;
        case GpuCommandType::SetCull:
            return command.cull == CullMode::None || command.cull == CullMode::Positive || command.cull == CullMode::Negative;
        case GpuCommandType::SetBlend:
            return !command.blend.enabled || command.blend.mode == BlendMode::SourceOver ||
                   command.blend.mode == BlendMode::Additive;
        case GpuCommandType::SetAlphaTest:
            return !command.alphaTest.enabled || validCompare(command.alphaTest.compare);
        case GpuCommandType::SetScissor:
        case GpuCommandType::SetDepthWrite:
        case GpuCommandType::SetColorMask:
            return true;
        case GpuCommandType::SetDepthCompare:
            return validCompare(command.compare);
        case GpuCommandType::ClearDepth:
            return std::isfinite(command.depth) && command.depth >= 0.0F && command.depth <= 1.0F;
        case GpuCommandType::Triangle:
            return validVertex(command.a) && validVertex(command.b) &&
                   validVertex(command.c) && std::isfinite(
                       (command.c.x - command.a.x) * (command.b.y - command.a.y) -
                       (command.c.y - command.a.y) * (command.b.x - command.a.x));
    }
    return false;
}
}
bool GpuCommandProcessor::enqueueTexture(TextureView texture, TextureWrap wrap) noexcept {
    std::uint32_t sample = 0U;
    if (commandCount_ >= kMaxCommands || !sampleNearest(texture, 0.0, 0.0, wrap, sample)) return false;
    GpuCommand command;
    command.type = GpuCommandType::SetTexture;
    command.texture = texture; command.wrap = wrap; command.textured = true;
    commands_[commandCount_++] = command;
    return true;
}
bool GpuCommandProcessor::enqueueNoTexture() noexcept {
    if (commandCount_ >= kMaxCommands) return false;
    GpuCommand command; command.type = GpuCommandType::SetTexture;
    commands_[commandCount_++] = command;
    return true;
}
bool GpuCommandProcessor::enqueueClear(std::uint32_t rgba) noexcept {
    if (commandCount_ >= kMaxCommands) return false;
    GpuCommand command;
    command.type = GpuCommandType::Clear;
    command.color = rgba;
    commands_[commandCount_++] = command;
    return true;
}
bool GpuCommandProcessor::enqueueColorMask(std::uint32_t mask) noexcept {
    if (commandCount_ >= kMaxCommands) return false;
    GpuCommand command;
    command.type = GpuCommandType::SetColorMask;
    command.colorMask = mask;
    commands_[commandCount_++] = command;
    return true;
}
bool GpuCommandProcessor::enqueueCull(CullMode cull) noexcept {
    if (commandCount_ >= kMaxCommands || (cull != CullMode::None && cull != CullMode::Positive && cull != CullMode::Negative)) return false;
    GpuCommand command;
    command.type = GpuCommandType::SetCull;
    command.cull = cull;
    commands_[commandCount_++] = command;
    return true;
}
bool GpuCommandProcessor::enqueueBlend(RasterBlend blend) noexcept {
    if (commandCount_ >= kMaxCommands || (blend.enabled && blend.mode != BlendMode::SourceOver && blend.mode != BlendMode::Additive)) return false;
    GpuCommand command;
    command.type = GpuCommandType::SetBlend;
    command.blend = blend;
    commands_[commandCount_++] = command;
    return true;
}
bool GpuCommandProcessor::enqueueAlphaTest(RasterAlphaTest alphaTest) noexcept {
    if (commandCount_ >= kMaxCommands || (alphaTest.enabled && !validCompare(alphaTest.compare))) return false;
    GpuCommand command;
    command.type = GpuCommandType::SetAlphaTest;
    command.alphaTest = alphaTest;
    commands_[commandCount_++] = command;
    return true;
}
bool GpuCommandProcessor::enqueueScissor(RasterScissor scissor) noexcept {
    if (commandCount_ >= kMaxCommands) return false;
    GpuCommand command;
    command.type = GpuCommandType::SetScissor;
    command.scissor = scissor;
    commands_[commandCount_++] = command;
    return true;
}
bool GpuCommandProcessor::enqueueDepthWrite(bool enabled) noexcept {
    if (commandCount_ >= kMaxCommands) return false;
    GpuCommand command;
    command.type = GpuCommandType::SetDepthWrite;
    command.writeDepth = enabled;
    commands_[commandCount_++] = command;
    return true;
}
bool GpuCommandProcessor::enqueueDepthCompare(DepthCompare compare) noexcept {
    if (commandCount_ >= kMaxCommands || !validCompare(compare)) return false;
    GpuCommand command;
    command.type = GpuCommandType::SetDepthCompare;
    command.compare = compare;
    commands_[commandCount_++] = command;
    return true;
}
bool GpuCommandProcessor::enqueueClearColor(std::uint32_t rgba) noexcept {
    if (commandCount_ >= kMaxCommands) return false;
    GpuCommand command;
    command.type = GpuCommandType::ClearColor;
    command.color = rgba;
    commands_[commandCount_++] = command;
    return true;
}
bool GpuCommandProcessor::enqueueClearDepth(float depth) noexcept {
    if (commandCount_ >= kMaxCommands || !std::isfinite(depth) || depth < 0.0F || depth > 1.0F) return false;
    GpuCommand command;
    command.type = GpuCommandType::ClearDepth;
    command.depth = depth;
    commands_[commandCount_++] = command;
    return true;
}
bool GpuCommandProcessor::enqueueTriangle(const RasterVertex& a,
        const RasterVertex& b, const RasterVertex& c) noexcept {
    if (commandCount_ >= kMaxCommands) return false;
    GpuCommand command;
    command.type = GpuCommandType::Triangle;
    command.a = a; command.b = b; command.c = c;
    commands_[commandCount_++] = command;
    return true;
}
void GpuCommandProcessor::reset() noexcept { commandCount_ = 0U; texture_ = {}; wrap_ = TextureWrap::Clamp; textured_ = false; scissor_ = {}; alphaTest_ = {}; blend_ = {}; cull_ = CullMode::None; compare_ = DepthCompare::Less; writeDepth_ = true; colorMask_ = 0xFFFFFFFFU; }
bool GpuCommandProcessor::execute(Framebuffer& target, std::size_t width,
        std::size_t height, float* depthBuffer, std::size_t depthCount) noexcept {
    if (!width || !height || width > target.width() || height > target.height() ||
        width > std::numeric_limits<std::size_t>::max() / height ||
        !depthBuffer || depthCount < width * height) return false;

    // Validate the complete batch first: malformed later commands must not
    // leave a partially rendered frame behind.
    bool validationTextured = textured_;
    for (std::size_t i = 0U; i < commandCount_; ++i) {
        const auto& command = commands_[i];
        if (!validCommand(command)) return false;
        if (command.type == GpuCommandType::SetTexture) validationTextured = command.textured;
        if (command.type == GpuCommandType::Triangle && validationTextured &&
            (!std::isfinite(command.a.u) || !std::isfinite(command.a.v) ||
             !std::isfinite(command.b.u) || !std::isfinite(command.b.v) ||
             !std::isfinite(command.c.u) || !std::isfinite(command.c.v))) return false;
    }
    TextureView texture = texture_;
    TextureWrap wrap = wrap_;
    bool textured = textured_;
    CullMode cull = cull_;
    RasterBlend blend = blend_;
    RasterAlphaTest alphaTest = alphaTest_;
    RasterScissor scissor = scissor_;
    DepthCompare compare = compare_;
    bool writeDepth = writeDepth_;
    std::uint32_t colorMask = colorMask_;
    for (std::size_t i = 0U; i < commandCount_; ++i) {
        const auto& command = commands_[i];
        if (command.type == GpuCommandType::Clear) {
            target.fillRect(0U, 0U, width, height, command.color);
            std::fill(depthBuffer, depthBuffer + width * height, 1.0F);
        } else if (command.type == GpuCommandType::SetTexture) {
            texture = command.texture; wrap = command.wrap; textured = command.textured;
        } else if (command.type == GpuCommandType::SetCull) {
            cull = command.cull;
        } else if (command.type == GpuCommandType::SetBlend) {
            blend = command.blend;
        } else if (command.type == GpuCommandType::SetAlphaTest) {
            alphaTest = command.alphaTest;
        } else if (command.type == GpuCommandType::SetScissor) {
            scissor = command.scissor;
        } else if (command.type == GpuCommandType::SetColorMask) {
            colorMask = command.colorMask;
        } else if (command.type == GpuCommandType::SetDepthWrite) {
            writeDepth = command.writeDepth;
        } else if (command.type == GpuCommandType::SetDepthCompare) {
            compare = command.compare;
        } else if (command.type == GpuCommandType::ClearColor) {
            target.fillRect(0U, 0U, width, height, command.color);
        } else if (command.type == GpuCommandType::ClearDepth) {
            std::fill(depthBuffer, depthBuffer + width * height, command.depth);
        } else if (!rasterizeTriangle(target, width, height, depthBuffer, depthCount,
                                      command.a, command.b, command.c, compare, writeDepth, colorMask, scissor, alphaTest, blend, cull, textured ? &texture : nullptr, wrap)) {
            return false;
        }
    }
    commandCount_ = 0U;
    texture_ = texture; wrap_ = wrap; textured_ = textured;
    blend_ = blend;
    cull_ = cull;
    alphaTest_ = alphaTest;
    scissor_ = scissor;
    compare_ = compare;
    writeDepth_ = writeDepth;
    colorMask_ = colorMask;
    return true;
}
} // namespace cyber3ds
