#pragma once
#include "pcm_render.h"

namespace cyber3ds {
// Single-threaded host-side audio prototype; not a hardware DSP.
template<std::size_t Capacity>
class AudioPipeline final {
public:
    using Frame = PcmQueue<1>::Frame;
    bool enqueueA(Frame f) noexcept { return a_.push({f.left, f.right}); }
    bool enqueueB(Frame f) noexcept { return b_.push({f.left, f.right}); }
    void setGain(unsigned gain) noexcept { gain_ = std::min(gain, 256u); }
    unsigned gain() const noexcept { return gain_; }
    std::size_t pendingA() const noexcept { return a_.size(); }
    std::size_t pendingB() const noexcept { return b_.size(); }
    static constexpr std::size_t capacity() noexcept { return Capacity; }
    bool render(Frame* out, std::size_t count) noexcept {
        return renderQueuedPcm(a_, b_, out, count, gain_);
    }
    void reset() noexcept { a_.clear(); b_.clear(); gain_ = 256; }
private:
    PcmQueue<Capacity> a_, b_;
    unsigned gain_ = 256;
};
}
