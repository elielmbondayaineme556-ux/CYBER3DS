#pragma once
#include <cstddef>
#include <cstdint>

namespace cyber3ds {
// Software display compositor for the native 3DS screen surfaces.
// Input pixels are RGBA8888: top 400x240, bottom 320x240.
// The bottom screen is centered beneath the top screen in a 400x480 output.
bool composeDualScreens(const std::uint8_t* top, std::size_t topBytes,
        std::size_t topStride, const std::uint8_t* bottom,
        std::size_t bottomBytes, std::size_t bottomStride,
        std::uint8_t* output, std::size_t outputBytes,
        std::size_t outputStride) noexcept;
} // namespace cyber3ds
