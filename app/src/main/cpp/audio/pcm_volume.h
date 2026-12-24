#pragma once
#include "pcm_queue.h"
#include <algorithm>
namespace cyber3ds {
// Fixed-point volume: 0 = mute, 256 = unity. Values above unity are clamped.
inline PcmQueue<1>::Frame scalePcm(PcmQueue<1>::Frame f, unsigned gain) noexcept {
    const int g = static_cast<int>(std::min(gain, 256u));
    return {static_cast<std::int16_t>(int(f.left)*g/256),
            static_cast<std::int16_t>(int(f.right)*g/256)};
}
}
