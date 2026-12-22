#pragma once
#include "gpu_rasterizer.h"
#include <cstddef>
#include <cstdint>
#include <vector>

namespace cyber3ds {
enum class GpuCommandType : std::uint8_t { Clear, Triangle };
struct GpuCommand final {
    GpuCommandType type = GpuCommandType::Clear;
    std::uint32_t color = 0U;
    RasterVertex a{}, b{}, c{};
};

// Small bounded software command stream for renderer bring-up.
// It is not the Nintendo PICA200 command format.
class GpuCommandProcessor final {
public:
    static constexpr std::size_t kMaxCommands = 256U;
    bool enqueueClear(std::uint32_t rgba) noexcept;
    bool enqueueTriangle(const RasterVertex& a, const RasterVertex& b,
                         const RasterVertex& c) noexcept;
    void reset() noexcept;
    std::size_t pending() const noexcept { return commands_.size(); }
    bool execute(Framebuffer& target, std::size_t width, std::size_t height,
                 float* depthBuffer, std::size_t depthCount) noexcept;
private:
    std::vector<GpuCommand> commands_;
};
} // namespace cyber3ds
