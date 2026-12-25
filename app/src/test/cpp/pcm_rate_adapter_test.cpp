#include "../../main/cpp/audio/pcm_rate_adapter.h"
#include <cassert>
#include <cstddef>
int main() {
    using cyber3ds::PcmQueue;
    using cyber3ds::PcmRateAdapter;
    using Frame = PcmQueue<1>::Frame;
    const Frame source[4]{{100, -100}, {200, -200}, {300, -300}, {400, -400}};
    Frame output[8]{};
    std::size_t count = 99;
    PcmRateAdapter up(2, 4);
    assert(up.valid());
    assert(up.convert(source, 2, output, 4, count));
    assert(count == 4);
    assert(output[0].left == 100 && output[1].left == 100);
    assert(output[2].left == 200 && output[3].left == 200);
    PcmRateAdapter down(4, 2);
    assert(down.convert(source, 4, output, 2, count));
    assert(count == 2);
    assert(output[0].left == 200 && output[1].left == 400);
    PcmRateAdapter atomic(2, 4);
    assert(!atomic.convert(source, 2, output, 3, count));
    assert(count == 0);
    assert(atomic.convert(source, 2, output, 4, count));
    assert(count == 4);
    PcmRateAdapter invalid(0, 44100);
    assert(!invalid.valid());
    assert(!invalid.convert(source, 1, output, 8, count));
    atomic.reset();
    assert(atomic.convert(source, 1, output, 2, count));
    assert(count == 2 && output[0].left == 100 && output[1].left == 100);

    // Fractional conversion keeps its phase across successive blocks.
    PcmRateAdapter fractional(3, 2);
    const Frame first[3]{{10, -10}, {20, -20}, {30, -30}};
    const Frame second[3]{{40, -40}, {50, -50}, {60, -60}};
    assert(fractional.convert(first, 3, output, 2, count));
    assert(count == 2);
    assert(output[0].left == 20 && output[1].left == 30);
    assert(fractional.convert(second, 3, output, 2, count));
    assert(count == 2);
    assert(output[0].left == 50 && output[1].left == 60);

    // Empty blocks are valid and do not disturb the fractional phase.
    assert(fractional.convert(nullptr, 0, nullptr, 0, count));
    assert(count == 0);
}
