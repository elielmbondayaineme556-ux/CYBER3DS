#include "gpu_command_processor.h"
#include <algorithm>
#include <limits>

namespace cyber3ds {
bool GpuCommandProcessor::enqueueClear(std::uint32_t rgba) noexcept {
    if (commandCount_ >= kMaxCommands) return false;
    GpuCommand command;
    command.type = GpuCommandType::Clear;
    command.color = rgba;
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
    if (!width || !height ||
        width > std::numeric_limits<std::size_t>::max() / height ||
        !depthBuffer || depthCount < width * height) return false;
    for (std::size_t i = 0U; i < commandCount_; ++i) {
        const auto& command = commands_[i];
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
    reset();
    return true;
}
} // namespace cyber3ds
