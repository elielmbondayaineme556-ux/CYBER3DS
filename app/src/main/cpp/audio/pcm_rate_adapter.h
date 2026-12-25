#pragma once
#include "pcm_queue.h"
#include <cstddef>
#include <cstdint>

namespace cyber3ds {

// Bounded zero-order-hold PCM rate adapter.
// This adapts host sample rates; it is not a Nintendo 3DS DSP implementation.
class PcmRateAdapter final {
public:
    PcmRateAdapter(std::uint32_t inputRate, std::uint32_t outputRate) noexcept
        : inputRate_(inputRate), outputRate_(outputRate) {}

    bool valid() const noexcept { return inputRate_ != 0 && outputRate_ != 0; }

    // Converts a complete block or leaves phase and output unchanged on failure.
    bool convert(const PcmQueue<1>::Frame* input, std::size_t inputCount,
                 PcmQueue<1>::Frame* output, std::size_t outputCapacity,
                 std::size_t& outputCount) noexcept {
        outputCount = 0;
        if (!valid() || (inputCount && !input) || (outputCapacity && !output))
            return false;

        std::uint64_t phase = phase_;
        std::size_t required = 0;
        for (std::size_t i = 0; i < inputCount; ++i) {
            phase += outputRate_;
            const std::uint64_t produced = phase / inputRate_;
            if (produced > outputCapacity - required) return false;
            required += static_cast<std::size_t>(produced);
            phase %= inputRate_;
        }

        phase = phase_;
        std::size_t written = 0;
        for (std::size_t i = 0; i < inputCount; ++i) {
            phase += outputRate_;
            const std::uint64_t copies = phase / inputRate_;
            phase %= inputRate_;
            for (std::uint64_t n = 0; n < copies; ++n)
                output[written++] = input[i];
        }
        phase_ = phase;
        outputCount = written;
        return true;
    }

    void reset() noexcept { phase_ = 0; }
    std::uint32_t inputRate() const noexcept { return inputRate_; }
    std::uint32_t outputRate() const noexcept { return outputRate_; }

private:
    std::uint32_t inputRate_;
    std::uint32_t outputRate_;
    std::uint64_t phase_ = 0;
};
}  // namespace cyber3ds
