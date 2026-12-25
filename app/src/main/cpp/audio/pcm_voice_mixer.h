#pragma once
#include "pcm_voice.h"
#include <array>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace cyber3ds {
// Fixed-size host-side mixer for independent PCM voices. No heap allocation.
template<std::size_t VoiceCount, std::size_t MaxSamples, std::size_t MaxFrames>
class PcmVoiceMixer final {
public:
    using Voice = PcmVoice<MaxSamples>;
    using Frame = typename Voice::Frame;
    static_assert(VoiceCount > 0, "at least one voice is required");
    static_assert(MaxFrames > 0, "frame capacity must be positive");

    Voice* voice(std::size_t index) noexcept {
        return index < VoiceCount ? &voices_[index] : nullptr;
    }
    const Voice* voice(std::size_t index) const noexcept {
        return index < VoiceCount ? &voices_[index] : nullptr;
    }
    static constexpr std::size_t voiceCount() noexcept { return VoiceCount; }
    static constexpr std::size_t frameCapacity() noexcept { return MaxFrames; }

    bool render(Frame* output, std::size_t count) noexcept {
        if (count > MaxFrames || (count != 0 && output == nullptr)) return false;
        for (std::size_t i = 0; i < count; ++i) output[i] = {0, 0};
        for (Voice& source : voices_) {
            if (!source.render(scratch_.data(), count)) return false;
            for (std::size_t i = 0; i < count; ++i) {
                output[i].left = saturate(static_cast<std::int32_t>(output[i].left) +
                                          scratch_[i].left);
                output[i].right = saturate(static_cast<std::int32_t>(output[i].right) +
                                           scratch_[i].right);
            }
        }
        return true;
    }

    void stopAll() noexcept {
        for (Voice& source : voices_) source.stop();
    }

private:
    static std::int16_t saturate(std::int32_t sample) noexcept {
        return static_cast<std::int16_t>(std::max<std::int32_t>(
            std::numeric_limits<std::int16_t>::min(),
            std::min<std::int32_t>(std::numeric_limits<std::int16_t>::max(), sample)));
    }
    std::array<Voice, VoiceCount> voices_{};
    std::array<Frame, MaxFrames> scratch_{};
};
}  // namespace cyber3ds
