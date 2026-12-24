#include "../../main/cpp/audio/pcm_queue_mixer.h"
#include <cassert>
int main() {
    using namespace cyber3ds;
    PcmQueue<2> a, b;
    PcmQueue<1>::Frame out[3]{};
    assert(a.push({30000,-30000}));
    assert(b.push({5000,-5000}));
    assert(a.push({10,20}));
    assert(!mixQueuedPcm(a,a,out,1));
    assert(!mixQueuedPcm(a,b,nullptr,1));
    assert(a.size()==2 && b.size()==1);
    assert(mixQueuedPcm(a,b,out,3));
    assert(out[0].left==32767 && out[0].right==-32768);
    assert(out[1].left==10 && out[1].right==20);
    assert(out[2].left==0 && out[2].right==0);
    assert(a.size()==0 && b.size()==0);
}
