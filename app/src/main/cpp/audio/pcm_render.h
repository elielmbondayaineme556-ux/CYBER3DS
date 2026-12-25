#pragma once
#include "pcm_queue_mixer.h"
#include "pcm_volume.h"

namespace cyber3ds {
// Single-threaded prototype: mix queued stereo frames, then apply master gain.
// Invalid arguments leave both queues unchanged. Gain is clamped by scalePcm.
template<std::size_t A, std::size_t B>
bool renderQueuedPcm(PcmQueue<A>& a, PcmQueue<B>& b,
                     PcmQueue<1>::Frame* out, std::size_t count,
                     unsigned gain) noexcept {
    if (!mixQueuedPcm(a, b, out, count)) return false;
    for (std::size_t i = 0; i < count; ++i) out[i] = scalePcm(out[i], gain);
    return true;
}
}
