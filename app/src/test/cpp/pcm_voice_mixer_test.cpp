#include "../../main/cpp/audio/pcm_voice_mixer.h"
#include <cassert>
#include <cstdint>

int main() {
    using Mixer = cyber3ds::PcmVoiceMixer<2, 3, 4>;
    using Frame = Mixer::Frame;
    Mixer mixer;
    assert(Mixer::voiceCount() == 2);
    assert(Mixer::frameCapacity() == 4);
    assert(mixer.voice(0) != nullptr && mixer.voice(1) != nullptr);
    assert(mixer.voice(2) == nullptr);

    const std::int16_t loud[2]{32767, -32768};
    const std::int16_t quiet[2]{32767, -32768};
    assert(mixer.voice(0)->load(loud, 2));
    assert(mixer.voice(1)->load(quiet, 2));
    mixer.voice(0)->setPan(0);
    mixer.voice(1)->setPan(0);
    assert(mixer.voice(0)->play());
    assert(mixer.voice(1)->play());

    Frame output[4]{};
    assert(!mixer.render(output, 5));
    assert(!mixer.render(nullptr, 1));
    assert(mixer.render(output, 2));
    // The sum is saturated to signed PCM16, never wrapped.
    assert(output[0].left == 32767);
    assert(output[0].right == 0);
    assert(output[1].left == -32768);
    assert(output[1].right == 0);

    mixer.stopAll();
    assert(!mixer.voice(0)->playing() && !mixer.voice(1)->playing());
    assert(mixer.render(output, 4));
    for (const Frame& frame : output) {
        assert(frame.left == 0 && frame.right == 0);
    }
}
