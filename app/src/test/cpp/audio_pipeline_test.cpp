#include "../../main/cpp/audio/audio_pipeline.h"
#include <cassert>
int main() {
    cyber3ds::AudioPipeline<1> p;
    cyber3ds::AudioPipeline<1>::Frame out[2]{};
    assert(p.enqueueA({1000,-1000}));
    assert(!p.enqueueA({1,1}));
    assert(p.enqueueB({2000,-2000}));
    assert(p.pendingA()==1 && p.pendingB()==1 && p.capacity()==1);
    p.setGain(128);
    assert(p.render(out,2));
    assert(out[0].left==1500 && out[0].right==-1500);
    assert(out[1].left==0 && out[1].right==0);
    assert(p.pendingA()==0 && p.pendingB()==0);
    p.setGain(999);
    assert(p.gain()==256);
    assert(p.enqueueA({20,20}));
    p.reset();
    assert(p.render(out,1));
    assert(out[0].left==0 && p.gain()==256);
    assert(p.enqueueB({10,10}));
    assert(!p.render(nullptr,1));
    assert(p.render(out,1) && out[0].left==10);
    cyber3ds::AudioPipeline<2> batch;
    cyber3ds::AudioPipeline<2>::Frame frames[2]{{11,-11},{22,-22}};
    assert(batch.enqueueBlockA(nullptr,0));
    assert(!batch.enqueueBlockA(nullptr,1));
    assert(batch.enqueueBlockA(frames,2));
    assert(!batch.enqueueBlockA(frames,1));
    assert(batch.pendingA()==2);
    assert(batch.availableA()==0 && batch.availableB()==2);
    assert(batch.enqueueBlockB(frames,1));
    assert(!batch.enqueueBlockB(frames,2));
    assert(batch.pendingB()==1);
    assert(batch.availableB()==1);
    assert(batch.render(out,2));
    assert(out[0].left==22 && out[0].right==-22);
    assert(out[1].left==22 && out[1].right==-22);
    assert(batch.availableA()==2 && batch.availableB()==2);
    // Reset must discard both pending streams and restore the master gain.
    assert(batch.enqueueA({100, -100}));
    assert(batch.enqueueB({200, -200}));
    batch.setGain(0);
    batch.reset();
    assert(batch.pendingA()==0 && batch.pendingB()==0);
    assert(batch.availableA()==2 && batch.availableB()==2);
    assert(batch.gain()==256);
    assert(batch.render(out,2));
    assert(out[0].left==0 && out[0].right==0);
    assert(out[1].left==0 && out[1].right==0);
}
