#pragma once
#include <cstdint>
namespace cyber3ds {
struct TouchState {
    bool pressed;
    std::uint16_t x;
    std::uint16_t y;
};
class TouchInput {
public:
    TouchInput() noexcept : state_{false, 0, 0} {}
    bool update(std::uint32_t x, std::uint32_t y, bool pressed) noexcept;
    TouchState state() const noexcept { return state_; }
private:
    TouchState state_;
};
}
