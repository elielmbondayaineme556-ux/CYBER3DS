#include "dual_screen_display.h"
#include <cassert>
#include <cstdint>
#include <vector>

int main() {
    using namespace cyber3ds;
    constexpr std::size_t topStride = 400U * 4U;
    constexpr std::size_t bottomStride = 320U * 4U;
    constexpr std::size_t outputStride = 400U * 4U + 8U;
    std::vector<std::uint8_t> top(topStride * 240U, 0x11U);
    std::vector<std::uint8_t> bottom(bottomStride * 240U, 0x22U);
    std::vector<std::uint8_t> output(outputStride * 480U, 0x77U);
    assert(composeDualScreens(top.data(), top.size(), topStride,
                              bottom.data(), bottom.size(), bottomStride,
                              output.data(), output.size(), outputStride));
    auto pixel = [&](std::size_t x, std::size_t y) {
        return output[y * outputStride + x * 4U];
    };
    assert(pixel(0U, 0U) == 0x11U);
    assert(pixel(399U, 239U) == 0x11U);
    assert(pixel(40U, 240U) == 0x22U);
    assert(pixel(359U, 479U) == 0x22U);
    assert(pixel(39U, 240U) == 0x10U);
    assert(pixel(360U, 479U) == 0x10U);
    for (std::size_t y = 0; y < 480U; ++y)
        assert(output[y * outputStride + 1600U] == 0x77U);
    const auto before = output;
    assert(!composeDualScreens(top.data(), top.size() - 1U, topStride,
                               bottom.data(), bottom.size(), bottomStride,
                               output.data(), output.size(), outputStride));
    assert(output == before);
    assert(!composeDualScreens(top.data(), top.size(), topStride,
                               bottom.data(), bottom.size(), bottomStride,
                               output.data(), output.size(), 0U));
    assert(output == before);
}
