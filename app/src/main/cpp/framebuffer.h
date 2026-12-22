#pragma once
#include <cstddef>
#include <cstdint>

namespace cyber3ds {
// CPU-side RGBA8888 buffer view; storage is owned by the caller.
class Framebuffer final {
public:
    bool bind(std::uint8_t* data, std::size_t bytes, std::size_t width,
              std::size_t height, std::size_t stride) noexcept;
    bool setPixel(std::size_t x, std::size_t y, std::uint32_t rgba) noexcept;
    bool getPixel(std::size_t x, std::size_t y, std::uint32_t& rgba) const noexcept;
    // Fill a rectangle clipped to the visible buffer; padding is untouched.
    void fillRect(std::size_t x, std::size_t y, std::size_t width,
                  std::size_t height, std::uint32_t rgba) noexcept;
    void drawHorizontalLine(std::size_t x, std::size_t y, std::size_t length,
                            std::uint32_t rgba) noexcept;
    void drawVerticalLine(std::size_t x, std::size_t y, std::size_t length,
                          std::uint32_t rgba) noexcept;
    // Copy RGBA8888 pixels from a separate, non-overlapping source buffer.
    bool blit(const std::uint8_t* source, std::size_t bytes, std::size_t width,
              std::size_t height, std::size_t stride, std::size_t x, std::size_t y) noexcept;
    void clear() noexcept;
    std::size_t width() const noexcept { return width_; }
    std::size_t height() const noexcept { return height_; }
private:
    std::uint8_t* data_ = nullptr;
    std::size_t width_ = 0, height_ = 0, stride_ = 0;
};
}
