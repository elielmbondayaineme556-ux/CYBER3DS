#pragma once
#include "pcm_queue.h"
#include <array>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace cyber3ds {
// Bounded mono PCM sample voice for host-side playback experiments.
// This is not a Nintendo 3DS DSP channel/register implementation.
template<std::size_t MaxSamples>
class PcmVoice final {
public:
    using Frame = PcmQueue<1>::Frame;
    static_assert(MaxSamples > 0, "voice sample capacity must be positive");

    bool load(const std::int16_t* samples, std::size_t count) noexcept {
        if (count > MaxSamples || (count != 0 && samples == nullptr)) return false;
        for (std::size_t i = 0; i < count; ++i) samples_[i] = samples[i];
        length_ = count;
        positionQ16_ = 0;
        playing_ = false;
        return true;
    }

    bool play(bool loop = false) noexcept {
        if (length_ == 0) return false;
        positionQ16_ = 0;
        looping_ = loop;
        playing_ = true;
        return true;
    }

    void stop() noexcept { playing_ = false; positionQ16_ = 0; }
    bool playing() const noexcept { return playing_; }
    std::size_t length() const noexcept { return length_; }

    // Pitch is Q16.16 source samples per output frame; zero is rejected.
    bool setPitchQ16(std::uint32_t pitch) noexcept {
        if (pitch == 0) return false;
        pitchQ16_ = pitch;
        return true;
    }
    void setGain(unsigned gain) noexcept { gain_ = std::min(gain, 256u); }
    void setPan(unsigned pan) noexcept { pan_ = std::min(pan, 256u); }
    void setInterpolation(bool enabled) noexcept { interpolation_ = enabled; }

    bool render(Frame* output, std::size_t count) noexcept {
        if (count != 0 && output == nullptr) return false;
        for (std::size_t i = 0; i < count; ++i) {
            if (!playing_) {
                output[i] = {0, 0};
                continue;
            }
            const std::size_t index = static_cast<std::size_t>(positionQ16_ >> 16);
            if (index >= length_) {
                if (looping_) positionQ16_ %= (static_cast<std::uint64_t>(length_) << 16);
                else {
                    playing_ = false;
                    output[i] = {0, 0};
                    continue;
                }
            }
            const std::size_t sampleIndex = static_cast<std::size_t>(positionQ16_ >> 16);
            std::int32_t sample = samples_[sampleIndex];
            if (interpolation_) {
                std::size_t nextIndex = sampleIndex + 1;
                if (nextIndex >= length_) nextIndex = looping_ ? 0 : sampleIndex;
                const std::int64_t fraction = static_cast<std::int64_t>(positionQ16_ & 0xffffu);
                const std::int64_t delta = static_cast<std::int32_t>(samples_[nextIndex]) - sample;
                sample = static_cast<std::int32_t>(sample + ((delta * fraction) >> 16));
            }
            const std::int32_t left = sample * static_cast<std::int32_t>(gain_) *
                                      static_cast<std::int32_t>(256u - pan_) / 65536;
            const std::int32_t right = sample * static_cast<std::int32_t>(gain_) *
                                       static_cast<std::int32_t>(pan_) / 65536;
            output[i] = {clamp(left), clamp(right)};
            positionQ16_ += pitchQ16_;
            if (!looping_ && (positionQ16_ >> 16) >= length_) playing_ = false;
        }
        return true;
    }

private:
    static std::int16_t clamp(std::int32_t value) noexcept {
        return static_cast<std::int16_t>(std::max<std::int32_t>(
            std::numeric_limits<std::int16_t>::min(),
            std::min<std::int32_t>(std::numeric_limits<std::int16_t>::max(), value)));
    }
    std::array<std::int16_t, MaxSamples> samples_{};
    std::size_t length_ = 0;
    std::uint64_t positionQ16_ = 0;
    std::uint32_t pitchQ16_ = 1u << 16;
    unsigned gain_ = 256;
    unsigned pan_ = 128;
    bool playing_ = false;
    bool looping_ = false;
    bool interpolation_ = false;
};
}  // namespace cyber3ds
