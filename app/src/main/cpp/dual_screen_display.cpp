#include "dual_screen_display.h"
#include "framebuffer.h"

namespace cyber3ds {
namespace {
constexpr std::size_t kTopWidth = 400U;
constexpr std::size_t kTopHeight = 240U;
constexpr std::size_t kBottomWidth = 320U;
constexpr std::size_t kBottomHeight = 240U;
constexpr std::size_t kOutputWidth = 400U;
constexpr std::size_t kOutputHeight = 480U;
constexpr std::uint32_t kBackground = 0x101820FFU;
bool validSource(const std::uint8_t* data, std::size_t bytes,
                 std::size_t width, std::size_t height,
                 std::size_t stride) noexcept {
    return data && stride >= width * 4U && height <= bytes / stride;
}
} // namespace

bool composeDualScreens(const std::uint8_t* top, std::size_t topBytes,
        std::size_t topStride, const std::uint8_t* bottom,
        std::size_t bottomBytes, std::size_t bottomStride,
        std::uint8_t* output, std::size_t outputBytes,
        std::size_t outputStride) noexcept {
    if (!validSource(top, topBytes, kTopWidth, kTopHeight, topStride) ||
        !validSource(bottom, bottomBytes, kBottomWidth, kBottomHeight, bottomStride) ||
        !output || outputStride < kOutputWidth * 4U ||
        kOutputHeight > outputBytes / outputStride)
        return false;

    Framebuffer frame;
    if (!frame.bind(output, outputBytes, kOutputWidth, kOutputHeight, outputStride))
        return false;
    frame.fillRect(0U, 0U, kOutputWidth, kOutputHeight, kBackground);
    return frame.blit(top, topBytes, kTopWidth, kTopHeight, topStride, 0U, 0U) &&
           frame.blit(bottom, bottomBytes, kBottomWidth, kBottomHeight,
                      bottomStride, (kTopWidth - kBottomWidth) / 2U, kTopHeight);
}
} // namespace cyber3ds
