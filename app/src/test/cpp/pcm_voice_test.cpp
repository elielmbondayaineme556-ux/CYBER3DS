#include "../../main/cpp/audio/pcm_voice.h"
#include <cassert>
#include <cstdint>

int main() {
    using Voice = cyber3ds::PcmVoice<4>;
    using Frame = Voice::Frame;
    Voice voice;
    const std::int16_t samples[3]{12000, -12000, 6000};
    Frame output[6]{};

    assert(!voice.play());
    assert(!voice.load(nullptr, 1));
    assert(!voice.load(samples, 5));
    assert(voice.load(samples, 3));
    assert(voice.length() == 3);
    assert(!voice.setPitchQ16(0));
    assert(voice.setPitchQ16(1u << 16));
    voice.setGain(256);
    voice.setPan(128);
    assert(voice.play());
    assert(voice.playing());
    assert(voice.render(output, 4));
    assert(output[0].left == 6000 && output[0].right == 6000);
    assert(output[1].left == -6000 && output[1].right == -6000);
    assert(output[2].left == 3000 && output[2].right == 3000);
    assert(output[3].left == 0 && output[3].right == 0);
    assert(!voice.playing());

    voice.setPan(0);
    assert(voice.play(true));
    assert(voice.render(output, 4));
    assert(output[0].left == 12000 && output[0].right == 0);
    assert(output[1].left == -12000 && output[1].right == 0);
    assert(output[2].left == 6000 && output[2].right == 0);
    assert(output[3].left == 12000 && output[3].right == 0);

    voice.setPan(256);
    assert(voice.setPitchQ16(2u << 16));
    assert(voice.play());
    assert(voice.render(output, 3));
    assert(output[0].left == 0 && output[0].right == 12000);
    assert(output[1].left == 0 && output[1].right == 6000);
    assert(output[2].left == 0 && output[2].right == 0);

    voice.stop();
    assert(!voice.playing());
    assert(!voice.render(nullptr, 1));
    assert(voice.render(nullptr, 0));

    // Optional Q16.16 linear interpolation at half-sample pitch.
    voice.setInterpolation(true);
    voice.setPan(0);
    assert(voice.setPitchQ16(1u << 15));
    assert(voice.play());
    assert(voice.render(output, 5));
    assert(output[0].left == 12000);
    assert(output[1].left == 0);
    assert(output[2].left == -12000);
    assert(output[3].left == -3000);
    assert(output[4].left == 6000);
}
