#include "dual_screen_display.h"
#include "framebuffer.h"
#include <cassert>
#include <cstdint>
#include <vector>

int main() {
    constexpr std::size_t topStride = 400U * 4U;
    constexpr std::size_t bottomStride = 320U * 4U;
    constexpr std::size_t outputStride = 400U * 4U;
    std::vector<std::uint8_t> top(topStride * 240U);
    std::vector<std::uint8_t> bottom(bottomStride * 240U);
    std::vector<std::uint8_t> output(outputStride * 480U, 0U);
    cyber3ds::Framebuffer topFrame, bottomFrame;
    assert(topFrame.bind(top.data(), top.size(), 400U, 240U, topStride));
    assert(bottomFrame.bind(bottom.data(), bottom.size(), 320U, 240U, bottomStride));
    topFrame.fillRect(0U, 0U, 400U, 240U, 0x112233FFU);
    bottomFrame.fillRect(0U, 0U, 320U, 240U, 0xAABBCCFFU);

    assert(cyber3ds::composeDualScreens(top.data(), top.size(), topStride,
            bottom.data(), bottom.size(), bottomStride,
            output.data(), output.size(), outputStride));
    cyber3ds::Framebuffer composed;
    assert(composed.bind(output.data(), output.size(), 400U, 480U, outputStride));
    std::uint32_t pixel = 0U;
    assert(composed.getPixel(0U, 0U, pixel) && pixel == 0x112233FFU);
    assert(composed.getPixel(399U, 239U, pixel) && pixel == 0x112233FFU);
    assert(composed.getPixel(40U, 240U, pixel) && pixel == 0xAABBCCFFU);
    assert(composed.getPixel(359U, 479U, pixel) && pixel == 0xAABBCCFFU);
    assert(composed.getPixel(0U, 240U, pixel) && pixel == 0x101820FFU);
    assert(!cyber3ds::composeDualScreens(top.data(), top.size() - 1U, topStride,
            bottom.data(), bottom.size(), bottomStride,
            output.data(), output.size(), outputStride));
    assert(!cyber3ds::composeDualScreens(top.data(), top.size(), topStride,
            bottom.data(), bottom.size(), bottomStride,
            output.data(), output.size() - 1U, outputStride));
    // Aliased destination must be rejected before the clear operation.
    const auto original = output;
    assert(!cyber3ds::composeDualScreens(output.data(), output.size(), topStride,
            bottom.data(), bottom.size(), bottomStride,
            output.data(), output.size(), outputStride));
    assert(output == original);
    // Partial overlap, with sufficient backing storage for both views.
    std::vector<std::uint8_t> shared(output.size() + top.size(), 0x5AU);
    const auto before = shared;
    assert(!cyber3ds::composeDualScreens(top.data(), top.size(), topStride,
            shared.data() + 4U, shared.size() - 4U, bottomStride,
            shared.data(), output.size(), outputStride));
    assert(shared == before);
    return 0;
}
