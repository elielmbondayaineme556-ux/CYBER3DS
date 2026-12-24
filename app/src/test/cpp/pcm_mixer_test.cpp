#include "../../main/cpp/audio/pcm_mixer.h"
#include <cassert>
int main() {
    using cyber3ds::mixPcm;
    auto f = mixPcm({100, -100}, {200, -200});
    assert(f.left == 300 && f.right == -300);
    f = mixPcm({32767, -32768}, {1, -1});
    assert(f.left == 32767 && f.right == -32768);
    f = mixPcm({32767, -32768}, {-32767, 32767});
    assert(f.left == 0 && f.right == -1);
}
