#include "framebuffer.h"
#include <limits>
#include <cstring>

namespace cyber3ds {
bool Framebuffer::bind(std::uint8_t* data, std::size_t bytes, std::size_t width,
                       std::size_t height, std::size_t stride) noexcept {
    const auto max = std::numeric_limits<std::size_t>::max();
    if (!data || !width || !height || width > max / 4 ||
        stride < width * 4 || height > bytes / stride) return false;
    data_ = data; width_ = width; height_ = height; stride_ = stride;
    return true;
}
bool Framebuffer::setPixel(std::size_t x, std::size_t y, std::uint32_t rgba) noexcept {
    if (!data_ || x >= width_ || y >= height_) return false;
    auto* p = data_ + y * stride_ + x * 4;
    p[0] = static_cast<std::uint8_t>(rgba >> 24);
    p[1] = static_cast<std::uint8_t>(rgba >> 16);
    p[2] = static_cast<std::uint8_t>(rgba >> 8);
    p[3] = static_cast<std::uint8_t>(rgba);
    return true;
}
bool Framebuffer::getPixel(std::size_t x, std::size_t y, std::uint32_t& rgba) const noexcept {
    if (!data_ || x >= width_ || y >= height_) return false;
    const auto* p = data_ + y * stride_ + x * 4;
    rgba = (std::uint32_t(p[0]) << 24) | (std::uint32_t(p[1]) << 16) |
           (std::uint32_t(p[2]) << 8) | std::uint32_t(p[3]);
    return true;
}
void Framebuffer::fillRect(std::size_t x, std::size_t y, std::size_t width,
                           std::size_t height, std::uint32_t rgba) noexcept {
    if (!data_ || x >= width_ || y >= height_) return;
    const auto w = width < width_ - x ? width : width_ - x;
    const auto h = height < height_ - y ? height : height_ - y;
    const std::uint8_t r = static_cast<std::uint8_t>(rgba >> 24);
    const std::uint8_t g = static_cast<std::uint8_t>(rgba >> 16);
    const std::uint8_t b = static_cast<std::uint8_t>(rgba >> 8);
    const std::uint8_t a = static_cast<std::uint8_t>(rgba);
    for (std::size_t dy = 0; dy < h; ++dy) {
        auto* row = data_ + (y + dy) * stride_ + x * 4U;
        for (std::size_t dx = 0; dx < w; ++dx) {
            auto* pixel = row + dx * 4U;
            pixel[0] = r;
            pixel[1] = g;
            pixel[2] = b;
            pixel[3] = a;
        }
    }
}
void Framebuffer::drawHorizontalLine(std::size_t x, std::size_t y, std::size_t length,
                                     std::uint32_t rgba) noexcept {
    fillRect(x, y, length, 1, rgba);
}
void Framebuffer::drawVerticalLine(std::size_t x, std::size_t y, std::size_t length,
                                   std::uint32_t rgba) noexcept {
    fillRect(x, y, 1, length, rgba);
}
bool Framebuffer::blit(const std::uint8_t* source, std::size_t bytes, std::size_t width,
                       std::size_t height, std::size_t stride, std::size_t x, std::size_t y) noexcept {
    const auto max = std::numeric_limits<std::size_t>::max();
    if (!data_ || !source || !width || !height || width > max / 4 ||
        stride < width * 4 || height > bytes / stride) return false;
    if (x >= width_ || y >= height_) return true;
    const auto w = width < width_ - x ? width : width_ - x;
    const auto h = height < height_ - y ? height : height_ - y;
    for (std::size_t row = 0; row < h; ++row)
        std::memcpy(data_ + (y + row) * stride_ + x * 4, source + row * stride, w * 4);
    return true;
}
void Framebuffer::clear() noexcept {
    if (!data_) return;
    for (std::size_t y = 0; y < height_; ++y)
        for (std::size_t x = 0; x < width_; ++x) setPixel(x, y, 0);
}
}
