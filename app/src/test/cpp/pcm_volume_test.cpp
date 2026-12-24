#include "../../main/cpp/audio/pcm_volume.h"
#include <cassert>
int main() {
    using cyber3ds::scalePcm;
    auto f=scalePcm({-32768,32767},256);
    assert(f.left==-32768 && f.right==32767);
    f=scalePcm({-1000,1000},128);
    assert(f.left==-500 && f.right==500);
    f=scalePcm({-32768,32767},0);
    assert(f.left==0 && f.right==0);
    f=scalePcm({-32768,32767},9999);
    assert(f.left==-32768 && f.right==32767);
}
