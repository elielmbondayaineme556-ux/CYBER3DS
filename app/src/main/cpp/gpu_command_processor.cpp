#include "gpu_command_processor.h"
#include <algorithm>

namespace cyber3ds {
bool GpuCommandProcessor::enqueueClear(std::uint32_t rgba) noexcept {
    if (commands_.size() >= kMaxCommands) return false;
    GpuCommand command;
    command.type = GpuCommandType::Clear;
    command.color = rgba;
    commands_.push_back(command);
    return true;
}
bool GpuCommandProcessor::enqueueTriangle(const RasterVertex& a,
        const RasterVertex& b, const RasterVertex& c) noexcept {
    if (commands_.size() >= kMaxCommands) return false;
    GpuCommand command;
    command.type = GpuCommandType::Triangle;
    command.a = a; command.b = b; command.c = c;
    commands_.push_back(command);
    return true;
}
void GpuCommandProcessor::reset() noexcept { commands_.clear(); }
bool GpuCommandProcessor::execute(Framebuffer& target, std::size_t width,
        std::size_t height, float* depthBuffer, std::size_t depthCount) noexcept {
    if (!width || !height || width > static_cast<std::size_t>(-1) / height ||
        !depthBuffer || depthCount < width * height) return false;
    for (const auto& command : commands_) {
        if (command.type == GpuCommandType::Clear) {
            target.fillRect(0U, 0U, width, height, command.color);
            std::fill(depthBuffer, depthBuffer + width * height, 1.0F);
        } else if (command.type == GpuCommandType::Triangle) {
            if (!rasterizeTriangle(target, width, height, depthBuffer, depthCount,
                    command.a, command.b, command.c)) return false;
        } else {
            return false;
        }
    }
    commands_.clear();
    return true;
}
} // namespace cyber3ds
