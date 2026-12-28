#pragma once
#include "framebuffer.h"
#include <cstddef>
#include <cstdint>

namespace cyber3ds {
// Experimental host-side service for the synthetic prototype bridge only.
// NOT a Nintendo 3DS GPU command or a 3DS system service.
// Payload: six little-endian u32 values: screen, x, y, width, height, RGBA.
struct PrototypeDisplayService {
    Framebuffer* top = nullptr;
    Framebuffer* bottom = nullptr;

    static bool fill(const std::uint8_t* payload, std::size_t size,
                     void* context) noexcept {
        if (!payload || size != 24U || !context) return false;
        auto& display = *static_cast<PrototypeDisplayService*>(context);
        auto read = [payload](std::size_t i) noexcept -> std::uint32_t {
            const auto* p = payload + i * 4U;
            return std::uint32_t(p[0]) | (std::uint32_t(p[1]) << 8U) |
                   (std::uint32_t(p[2]) << 16U) | (std::uint32_t(p[3]) << 24U);
        };
        const auto screen = read(0), x = read(1), y = read(2);
        const auto width = read(3), height = read(4), color = read(5);
        Framebuffer* frame = screen == 0U ? display.top :
                             screen == 1U ? display.bottom : nullptr;
        if (!frame || !width || !height || x >= frame->width() ||
            y >= frame->height() || width > frame->width() - x ||
            height > frame->height() - y) return false;
        frame->fillRect(x, y, width, height, color);
        return true;
    }
};
} // namespace cyber3ds
