#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace cyber3ds {

// Bounded interleaved signed-16-bit PCM queue. Calls must be serialized by
// the audio owner; this class deliberately does not allocate while pushing.
class PcmQueue final {
public:
    PcmQueue(std::size_t capacityFrames, std::size_t channels) noexcept;

    bool valid() const noexcept;
    std::size_t capacityFrames() const noexcept;
    std::size_t queuedFrames() const noexcept;
    std::size_t availableFrames() const noexcept;
    std::size_t channels() const noexcept;

    // Input/output contain frameCount * channels interleaved samples.
    // Returns false without changing queue state when the request is invalid
    // or does not fit completely.
    bool push(const std::int16_t* samples, std::size_t frameCount) noexcept;
    bool pop(std::int16_t* samples, std::size_t frameCount) noexcept;
    void clear() noexcept;

private:
    std::vector<std::int16_t> samples_;
    std::size_t capacityFrames_ = 0U;
    std::size_t channels_ = 0U;
    std::size_t readFrame_ = 0U;
    std::size_t queuedFrames_ = 0U;
};

}  // namespace cyber3ds
