#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace cyber3ds {
// Single-threaded stereo signed 16-bit PCM prototype. Not a 3DS DSP.
template<std::size_t Capacity>
class PcmQueue final {
    static_assert(Capacity > 0, "capacity must be positive");
public:
    struct Frame { std::int16_t left, right; };
    bool push(Frame frame) noexcept {
        if (count_ == Capacity) return false;
        data_[write_] = frame;
        write_ = (write_ + 1) % Capacity;
        ++count_;
        return true;
    }
    bool pop(Frame& frame) noexcept {
        if (!count_) return false;
        frame = data_[read_];
        read_ = (read_ + 1) % Capacity;
        --count_;
        return true;
    }
    std::size_t size() const noexcept { return count_; }
    void clear() noexcept { read_ = write_ = count_ = 0; }
private:
    std::array<Frame, Capacity> data_{};
    std::size_t read_ = 0, write_ = 0, count_ = 0;
};
}
