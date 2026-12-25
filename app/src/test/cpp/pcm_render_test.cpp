#include "../../main/cpp/audio/pcm_render.h"
#include <cassert>
int main() {
    cyber3ds::PcmQueue<2> a;
    cyber3ds::PcmQueue<3> b;
    cyber3ds::PcmQueue<1>::Frame out[3]{};
    assert(a.push({1000,-1000}));
    assert(b.push({2000,-2000}));
    assert(b.push({4000,-4000}));
    assert(!cyber3ds::renderQueuedPcm(a,b,nullptr,1,128));
    assert(a.size()==1 && b.size()==2);
    assert(cyber3ds::renderQueuedPcm(a,b,out,3,128));
    assert(out[0].left==1500 && out[0].right==-1500);
    assert(out[1].left==2000 && out[1].right==-2000);
    assert(out[2].left==0 && out[2].right==0);
    assert(a.size()==0 && b.size()==0);
    assert(a.push({32767,-32768}));
    assert(b.push({1,-1}));
    assert(cyber3ds::renderQueuedPcm(a,b,out,1,999));
    assert(out[0].left==32767 && out[0].right==-32768);
    assert(a.push({100,-100}));
    assert(cyber3ds::renderQueuedPcm(a,b,out,1,0));
    assert(out[0].left==0 && out[0].right==0);
    assert(!cyber3ds::renderQueuedPcm(a,a,out,1,256));
}
