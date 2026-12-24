#include "texture_sampler.h"
#include <cassert>
#include <limits>
using namespace cyber3ds;
int main() {
    const std::uint8_t data[] = {255,0,0,255, 0,255,0,255, 9,9,9,9,
                                 0,0,255,255, 255,255,255,255};
    TextureView t{data,sizeof(data),2,2,12};
    std::uint32_t c = 0;
    assert(sampleNearest(t,0,0,TextureWrap::Clamp,c) && c == 0xFF0000FFU);
    assert(sampleNearest(t,1,1,TextureWrap::Clamp,c) && c == 0xFFFFFFFFU);
    assert(sampleNearest(t,-1,2,TextureWrap::Clamp,c) && c == 0x0000FFFFU);
    assert(sampleNearest(t,1,1,TextureWrap::Repeat,c) && c == 0xFF0000FFU);
    assert(sampleNearest(t,-0.25,0.25,TextureWrap::Repeat,c) && c == 0x00FF00FFU);
    assert(sampleNearest(t,0.25,0.75,TextureWrap::Repeat,c) && c == 0x0000FFFFU);
    assert(!sampleNearest(t,std::numeric_limits<double>::infinity(),0,TextureWrap::Clamp,c));
    assert(!sampleNearest(t,0,0,static_cast<TextureWrap>(99),c));
    t.bytes = 19;
    assert(!sampleNearest(t,0,0,TextureWrap::Clamp,c));
    t.bytes = sizeof(data); t.stride = 0;
    assert(!sampleNearest(t,0,0,TextureWrap::Clamp,c));
    t.stride = 12; t.width = std::numeric_limits<std::size_t>::max();
    assert(!sampleNearest(t,0,0,TextureWrap::Clamp,c));
    return 0;
}
