#include "audio_pcm_queue.h"

#include <array>
#include <cassert>
#include <cstdint>

int main() {
    cyber3ds::PcmQueue queue(3U, 2U);
    assert(queue.valid());
    assert(queue.capacityFrames() == 3U);
    assert(queue.channels() == 2U);
    assert(queue.availableFrames() == 3U);

    const std::array<std::int16_t, 4> first{{10, 11, 20, 21}};
    assert(queue.push(first.data(), 2U));
    assert(queue.queuedFrames() == 2U);

    const std::array<std::int16_t, 4> tooMany{{30, 31, 40, 41}};
    assert(!queue.push(tooMany.data(), 2U));
    assert(queue.queuedFrames() == 2U);

    std::array<std::int16_t, 2> output{};
    assert(queue.pop(output.data(), 1U));
    assert(output[0] == 10 && output[1] == 11);

    const std::array<std::int16_t, 4> wrapped{{30, 31, 40, 41}};
    assert(queue.push(wrapped.data(), 2U));
    std::array<std::int16_t, 6> all{};
    assert(queue.pop(all.data(), 3U));
    const std::array<std::int16_t, 6> expected{{20, 21, 30, 31, 40, 41}};
    assert(all == expected);
    assert(queue.queuedFrames() == 0U);

    assert(!queue.pop(all.data(), 1U));
    assert(!queue.push(nullptr, 1U));
    queue.clear();
    assert(queue.availableFrames() == 3U);

    cyber3ds::PcmQueue invalid(0U, 2U);
    assert(!invalid.valid());
    cyber3ds::PcmQueue invalidChannels(4U, 3U);
    assert(!invalidChannels.valid());
}
