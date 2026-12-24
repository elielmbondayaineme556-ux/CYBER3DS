#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace cyber3ds {
// Linear RGBA8888 CPU texture view; not a PICA200 tiled texture decoder.
enum class TextureWrap { Clamp, Repeat };
struct TextureView {
    const std::uint8_t* data;
    std::size_t bytes, width, height, stride;
};
inline bool sampleNearest(const TextureView& t, double u, double v,
                          TextureWrap wrap, std::uint32_t& rgba) noexcept {
    if (!t.data || !t.width || !t.height || !std::isfinite(u) || !std::isfinite(v) ||
        (wrap != TextureWrap::Clamp && wrap != TextureWrap::Repeat)) return false;
    const auto max = std::numeric_limits<std::size_t>::max();
    if (t.width > max / 4U) return false;
    const auto row = t.width * 4U;
    if (t.stride < row || t.bytes < row ||
        t.height - 1U > (t.bytes - row) / t.stride) return false;
    auto coord = [wrap](double x, std::size_t size) {
        if (wrap == TextureWrap::Repeat) {
            x = std::fmod(x, 1.0);
            if (x < 0.0) x += 1.0;
        } else {
            if (x <= 0.0) return std::size_t{0};
            if (x >= 1.0) return size - 1U;
        }
        const double scaled = x * static_cast<double>(size);
        if (scaled >= static_cast<double>(size)) return size - 1U;
        return static_cast<std::size_t>(scaled);
    };
    const auto x = coord(u, t.width), y = coord(v, t.height);
    const auto* p = t.data + y * t.stride + x * 4U;
    rgba = (std::uint32_t(p[0]) << 24U) | (std::uint32_t(p[1]) << 16U) |
           (std::uint32_t(p[2]) << 8U) | std::uint32_t(p[3]);
    return true;
}
} // namespace cyber3ds
