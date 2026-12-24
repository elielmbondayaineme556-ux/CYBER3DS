#pragma once
#include "pcm_mixer.h"
#include <cstddef>
namespace cyber3ds {
// Mix two equally sized stereo blocks. Output may alias either input.
inline bool mixPcmBlock(const PcmQueue<1>::Frame* a,
                        const PcmQueue<1>::Frame* b,
                        PcmQueue<1>::Frame* out,
                        std::size_t count) noexcept {
    if (count == 0) return true;
    if (!a || !b || !out) return false;
    for (std::size_t i = 0; i < count; ++i) out[i] = mixPcm(a[i], b[i]);
    return true;
}
}
