#include "../../main/cpp/audio/pcm_block_mixer.h"
#include <cassert>
int main() {
    using namespace cyber3ds;
    PcmQueue<1>::Frame a[] = {{100,-100},{32767,-32768}};
    PcmQueue<1>::Frame b[] = {{20,-20},{1,-1}};
    PcmQueue<1>::Frame out[2] = {};
    assert(mixPcmBlock(nullptr,nullptr,nullptr,0));
    assert(!mixPcmBlock(nullptr,b,out,2));
    assert(mixPcmBlock(a,b,out,2));
    assert(out[0].left == 120 && out[0].right == -120);
    assert(out[1].left == 32767 && out[1].right == -32768);
    assert(mixPcmBlock(a,b,a,2));
    assert(a[0].left == 120 && a[0].right == -120);
}
