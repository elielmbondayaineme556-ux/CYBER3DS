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

    // Mono mode and zero-length operations are valid no-ops, including null buffers.
    cyber3ds::PcmQueue mono(2U, 1U);
    assert(mono.valid());
    assert(mono.push(nullptr, 0U));
    assert(mono.pop(nullptr, 0U));
    const std::array<std::int16_t, 2> monoInput{{-123, 456}};
    assert(mono.push(monoInput.data(), monoInput.size()));
    std::array<std::int16_t, 2> monoOutput{};
    assert(mono.pop(monoOutput.data(), monoOutput.size()));
    assert(monoOutput == monoInput);

    // A failed oversized read must not consume any queued samples.
    assert(queue.push(first.data(), 2U));
    assert(!queue.pop(all.data(), 4U));
    assert(queue.queuedFrames() == 2U);
    assert(queue.pop(all.data(), 2U));
    assert(all[0] == 10 && all[1] == 11 && all[2] == 20 && all[3] == 21);

    // Reject frame/channel multiplication overflow before allocating storage.
    cyber3ds::PcmQueue overflow(static_cast<std::size_t>(-1), 2U);
    assert(!overflow.valid());


    // Repeated wrap-around cycles must preserve interleaved frame ordering.
    cyber3ds::PcmQueue cycling(3U, 2U);
    std::array<std::int16_t, 4> cycleInput{};
    std::array<std::int16_t, 4> cycleOutput{};
    for (std::int16_t frame = 0; frame < 40; frame += 2) {
        cycleInput = {{frame, static_cast<std::int16_t>(-frame),
                       static_cast<std::int16_t>(frame + 1),
                       static_cast<std::int16_t>(-(frame + 1))}};
        assert(cycling.push(cycleInput.data(), 2U));
        assert(cycling.pop(cycleOutput.data(), 2U));
        assert(cycleOutput == cycleInput);
    }

}
