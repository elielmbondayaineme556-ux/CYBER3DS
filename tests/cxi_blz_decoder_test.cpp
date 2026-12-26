#include "../app/src/main/cpp/cxi_blz_decoder.h"
#include <cassert>
#include <array>
int main() {
    // Three literal A bytes followed by an 18-byte back-reference.
    const std::array<std::uint8_t,14> src{{0,0xF0,'A','A','A',0x10,14,0,0,8,7,0,0,0}};
    std::array<std::uint8_t,21> dst{};
    std::size_t n=0;
    assert(cyber3ds::decodeCxiBlz(src.data(),src.size(),dst.data(),dst.size(),n));
    assert(n==21);
    for(auto c:dst) assert(c=='A');
    assert(!cyber3ds::decodeCxiBlz(src.data(),src.size(),dst.data(),20,n));
    assert(n==0);
    auto bad=src; bad[9]=1;
    assert(!cyber3ds::decodeCxiBlz(bad.data(),bad.size(),dst.data(),dst.size(),n));
    assert(!cyber3ds::decodeCxiBlz(dst.data(),14,dst.data(),dst.size(),n));
}
