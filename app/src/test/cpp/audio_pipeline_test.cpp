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

    // Resampling is wired into the host pipeline and each stream keeps phase.
    cyber3ds::AudioPipeline<2> resampled;
    using ResampledFrame = cyber3ds::AudioPipeline<2>::Frame;
    const ResampledFrame rateFirst[3]{{10, -10}, {20, -20}, {30, -30}};
    const ResampledFrame rateSecond[3]{{40, -40}, {50, -50}, {60, -60}};
    ResampledFrame rateOutput[2]{};
    resampled.configureRateA(3, 2);
    assert(resampled.enqueueResampledBlockA(rateFirst, 3));
    assert(resampled.pendingA() == 2);
    // No room: reject the whole block without advancing conversion phase.
    assert(!resampled.enqueueResampledBlockA(rateSecond, 3));
    assert(resampled.render(rateOutput, 2));
    assert(rateOutput[0].left == 20 && rateOutput[1].left == 30);
    assert(resampled.enqueueResampledBlockA(rateSecond, 3));
    assert(resampled.render(rateOutput, 2));
    assert(rateOutput[0].left == 50 && rateOutput[1].left == 60);

    // The second stream has an independent rate-conversion phase.
    resampled.configureRateB(2, 4);
    const ResampledFrame stereoInput[1]{{7, -7}};
    assert(resampled.enqueueResampledBlockB(stereoInput, 1));
    assert(resampled.render(rateOutput, 2));
    assert(rateOutput[0].left == 7 && rateOutput[1].left == 7);
    // Voice mixer integration: queue backpressure must not consume voice data.
    cyber3ds::AudioPipeline<1> voicePipeline;
    cyber3ds::PcmVoiceMixer<1, 2, 1> voiceMixer;
    const std::int16_t voiceSamples[2]{1000, 2000};
    assert(voiceMixer.voice(0)->load(voiceSamples, 2));
    voiceMixer.voice(0)->setPan(0);
    assert(voiceMixer.voice(0)->play());
    assert(voicePipeline.enqueueA({9, 9}));
    assert(!voicePipeline.renderVoicesToA(voiceMixer, 1));
    assert(voicePipeline.render(out, 1));
    assert(out[0].left == 9);
    assert(voicePipeline.renderVoicesToA(voiceMixer, 1));
    assert(voicePipeline.render(out, 1));
    assert(out[0].left == 1000 && out[0].right == 0);
    assert(voicePipeline.renderVoicesToA(voiceMixer, 1));
    assert(voicePipeline.render(out, 1));
    assert(out[0].left == 2000 && out[0].right == 0);

}
