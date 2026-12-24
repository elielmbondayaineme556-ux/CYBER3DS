#include "../../main/cpp/audio/pcm_queue.h"
#include <cassert>

int main() {
    cyber3ds::PcmQueue<2> queue;
    cyber3ds::PcmQueue<2>::Frame frame{};
    assert(!queue.pop(frame));
    assert(queue.push({1, -1}));
    assert(queue.push({2, -2}));
    assert(!queue.push({3, -3}));
    assert(queue.pop(frame) && frame.left == 1 && frame.right == -1);
    assert(queue.push({3, -3}));
    assert(queue.pop(frame) && frame.left == 2 && frame.right == -2);
    assert(queue.pop(frame) && frame.left == 3 && frame.right == -3);
    assert(!queue.pop(frame));
    assert(queue.push({4, 4}));
    queue.clear();
    assert(queue.size() == 0);
}
