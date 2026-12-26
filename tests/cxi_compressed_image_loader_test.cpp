#include "../app/src/main/cpp/cxi_compressed_image_loader.h"
#include <array>
#include <cassert>
using namespace cyber3ds;
int main() {
    std::array<std::uint8_t,14> src{{0,0xF0,'A','A','A',0x10,14,0,0,8,7,0,0,0}};
    MemoryByteSource source(src.data(),src.size());
    BoundedReader reader(source,0,src.size());
    CxiProcessImagePlan plan{};
    plan.compressedCode=true;
    plan.segments[0]={0x100000,1,21,4096};
    plan.stackSizeBytes=4096;
    plan.totalReservedBytes=8192;
    std::array<std::uint8_t,32> packed{}, decoded{}, scratch{}, dest{};
    CxiLoadedProcessImage out{};
    assert(loadCompressedCxiImage(plan,reader,packed.data(),packed.size(),
        decoded.data(),decoded.size(),scratch.data(),scratch.size(),
        dest.data(),dest.size(),out)==CxiImageLoadStatus::kLoaded);
    assert(out.codeBytes==21);
    for(unsigned i=0;i<21;++i) assert(dest[i]=='A');
    dest.fill(0x55);
    plan.segments[0].byteSize=20;
    assert(loadCompressedCxiImage(plan,reader,packed.data(),packed.size(),
        decoded.data(),decoded.size(),scratch.data(),scratch.size(),
        dest.data(),dest.size(),out)!=CxiImageLoadStatus::kLoaded);
    for(auto c:dest) assert(c==0x55);
    plan.segments[0].byteSize=21;
    assert(loadCompressedCxiImage(plan,reader,packed.data(),packed.size(),
        decoded.data(),decoded.size(),scratch.data(),scratch.size(),
        scratch.data(),scratch.size(),out)==CxiImageLoadStatus::kInvalidInput);
}
