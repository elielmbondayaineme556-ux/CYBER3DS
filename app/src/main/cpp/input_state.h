#pragma once
#include <cstdint>
namespace cyber3ds {
constexpr std::uint32_t kSupportedButtonMask = 0x00000FFFU;
class InputState final {
public:
    InputState() noexcept : buttonMask_(0U) {}
    void setButtons(std::uint32_t mask) noexcept;
    std::uint32_t buttonMask() const noexcept { return buttonMask_; }
private:
    std::uint32_t buttonMask_;
};
}
