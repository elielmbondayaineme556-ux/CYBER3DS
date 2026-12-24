#pragma once
#include "pcm_block_mixer.h"
namespace cyber3ds {
// Consume available frames from two queues; missing frames are silence.
// Queues must be distinct. Returns false for invalid arguments.
template<std::size_t A, std::size_t B>
bool mixQueuedPcm(PcmQueue<A>& a, PcmQueue<B>& b,
                  PcmQueue<1>::Frame* out, std::size_t count) noexcept {
    if (static_cast<const void*>(&a) == static_cast<const void*>(&b)) return false;
    if (count && !out) return false;
    for (std::size_t i = 0; i < count; ++i) {
        PcmQueue<1>::Frame x{}, y{};
        typename PcmQueue<A>::Frame ax{};
        typename PcmQueue<B>::Frame by{};
        if (a.pop(ax)) x = {ax.left, ax.right};
        if (b.pop(by)) y = {by.left, by.right};
        out[i] = mixPcm(x, y);
    }
    return true;
}
}
