#pragma once
#include "pcm_render.h"
#include "pcm_rate_adapter.h"
#include "pcm_voice_mixer.h"
#include <array>

namespace cyber3ds {
// Single-threaded host-side audio prototype; not a hardware DSP.
template<std::size_t Capacity>
class AudioPipeline final {
public:
    using Frame = PcmQueue<1>::Frame;
    bool enqueueA(Frame f) noexcept { return a_.push({f.left, f.right}); }
    bool enqueueB(Frame f) noexcept { return b_.push({f.left, f.right}); }
    // All-or-nothing batch enqueue; a null pointer is valid only for an empty batch.
    bool enqueueBlockA(const Frame* frames, std::size_t count) noexcept {
        return enqueueBlock(a_, frames, count);
    }
    bool enqueueBlockB(const Frame* frames, std::size_t count) noexcept {
        return enqueueBlock(b_, frames, count);
    }
    // Host-rate conversion is kept separate for each stream. A failed
    // conversion (including insufficient queue space) preserves its phase.
    void configureRateA(std::uint32_t inputRate, std::uint32_t outputRate) noexcept {
        rateA_ = PcmRateAdapter(inputRate, outputRate);
    }
    void configureRateB(std::uint32_t inputRate, std::uint32_t outputRate) noexcept {
        rateB_ = PcmRateAdapter(inputRate, outputRate);
    }
    bool enqueueResampledBlockA(const Frame* frames, std::size_t count) noexcept {
        return enqueueResampledBlock(a_, rateA_, frames, count);
    }
    bool enqueueResampledBlockB(const Frame* frames, std::size_t count) noexcept {
        return enqueueResampledBlock(b_, rateB_, frames, count);
    }
    // Render bounded PCM voices into a queue only when the full block fits.
    template<std::size_t Voices, std::size_t Samples, std::size_t Frames>
    bool renderVoicesToA(PcmVoiceMixer<Voices, Samples, Frames>& mixer,
                         std::size_t count) noexcept {
        if (count > availableA() || count > Capacity) return false;
        std::array<Frame, Capacity> rendered{};
        if (!mixer.render(rendered.data(), count)) return false;
        return enqueueBlockA(rendered.data(), count);
    }
    template<std::size_t Voices, std::size_t Samples, std::size_t Frames>
    bool renderVoicesToB(PcmVoiceMixer<Voices, Samples, Frames>& mixer,
                         std::size_t count) noexcept {
        if (count > availableB() || count > Capacity) return false;
        std::array<Frame, Capacity> rendered{};
        if (!mixer.render(rendered.data(), count)) return false;
        return enqueueBlockB(rendered.data(), count);
    }
    void setGain(unsigned gain) noexcept { gain_ = std::min(gain, 256u); }
    unsigned gain() const noexcept { return gain_; }
    std::size_t pendingA() const noexcept { return a_.size(); }
    std::size_t pendingB() const noexcept { return b_.size(); }
    std::size_t availableA() const noexcept { return Capacity - a_.size(); }
    std::size_t availableB() const noexcept { return Capacity - b_.size(); }
    static constexpr std::size_t capacity() noexcept { return Capacity; }
    bool render(Frame* out, std::size_t count) noexcept {
        return renderQueuedPcm(a_, b_, out, count, gain_);
    }
    void reset() noexcept { a_.clear(); b_.clear(); gain_ = 256; }
private:
    static bool enqueueBlock(PcmQueue<Capacity>& queue, const Frame* frames,
                             std::size_t count) noexcept {
        if (count > Capacity - queue.size() || (count && !frames)) return false;
        for (std::size_t i = 0; i < count; ++i)
            queue.push({frames[i].left, frames[i].right});
        return true;
    }
    static bool enqueueResampledBlock(PcmQueue<Capacity>& queue,
                                      PcmRateAdapter& adapter,
                                      const Frame* frames,
                                      std::size_t count) noexcept {
        std::array<Frame, Capacity> converted{};
        std::size_t convertedCount = 0;
        if (!adapter.convert(frames, count, converted.data(),
                             Capacity - queue.size(), convertedCount)) return false;
        return enqueueBlock(queue, converted.data(), convertedCount);
    }
    PcmQueue<Capacity> a_, b_;
    PcmRateAdapter rateA_{44100, 44100};
    PcmRateAdapter rateB_{44100, 44100};
    unsigned gain_ = 256;
};
}
