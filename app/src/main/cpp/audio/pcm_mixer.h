#pragma once
#include "pcm_queue.h"
#include <algorithm>
#include <cstdint>

namespace cyber3ds {
// Mix two stereo frames with unity gain and saturate rather than wrap.
inline PcmQueue<1>::Frame mixPcm(PcmQueue<1>::Frame a,
                                 PcmQueue<1>::Frame b) noexcept {
    const auto clamp = [](std::int32_t v) -> std::int16_t {
        return static_cast<std::int16_t>(std::clamp(v, -32768, 32767));
    };
    return {clamp(std::int32_t(a.left) + b.left),
            clamp(std::int32_t(a.right) + b.right)};
}
}
