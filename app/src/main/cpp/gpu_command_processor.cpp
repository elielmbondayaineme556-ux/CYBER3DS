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
bool validCommand(const GpuCommand& command) noexcept {
    switch (command.type) {
        case GpuCommandType::Clear:
        case GpuCommandType::ClearColor:
            return true;
        case GpuCommandType::ClearDepth:
            return std::isfinite(command.depth) && command.depth >= 0.0F && command.depth <= 1.0F;
        case GpuCommandType::Triangle:
            return validVertex(command.a) && validVertex(command.b) &&
                   validVertex(command.c);
    }
    return false;
}
}
bool GpuCommandProcessor::enqueueClear(std::uint32_t rgba) noexcept {
    if (commandCount_ >= kMaxCommands) return false;
    GpuCommand command;
    command.type = GpuCommandType::Clear;
    command.color = rgba;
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
void GpuCommandProcessor::reset() noexcept { commandCount_ = 0U; }
bool GpuCommandProcessor::execute(Framebuffer& target, std::size_t width,
        std::size_t height, float* depthBuffer, std::size_t depthCount) noexcept {
    if (!width || !height || width > target.width() || height > target.height() ||
        width > std::numeric_limits<std::size_t>::max() / height ||
        !depthBuffer || depthCount < width * height) return false;

    // Validate the complete batch first: malformed later commands must not
    // leave a partially rendered frame behind.
    for (std::size_t i = 0U; i < commandCount_; ++i) {
        if (!validCommand(commands_[i])) return false;
    }
    for (std::size_t i = 0U; i < commandCount_; ++i) {
        const auto& command = commands_[i];
        if (command.type == GpuCommandType::Clear) {
            target.fillRect(0U, 0U, width, height, command.color);
            std::fill(depthBuffer, depthBuffer + width * height, 1.0F);
        } else if (command.type == GpuCommandType::ClearColor) {
            target.fillRect(0U, 0U, width, height, command.color);
        } else if (command.type == GpuCommandType::ClearDepth) {
            std::fill(depthBuffer, depthBuffer + width * height, command.depth);
        } else if (!rasterizeTriangle(target, width, height, depthBuffer, depthCount,
                                      command.a, command.b, command.c)) {
            return false;
        }
    }
    reset();
    return true;
}
} // namespace cyber3ds
