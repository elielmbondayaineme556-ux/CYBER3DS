#include "three_dsx_arm_memory.h"
#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>

int main() {
    using namespace cyber3ds;
    // Code has two words; one absolute and one relative relocation.
    std::array<std::uint8_t, 80> file{};
    auto put32 = [&](unsigned p, std::uint32_t v) {
        for (unsigned i=0; i<4; ++i) file[p+i]=static_cast<std::uint8_t>(v>>(8*i));
    };
    std::memcpy(file.data(),"3DSX",4);
    file[4]=32; file[6]=8;
    put32(16,8); put32(20,4); put32(24,4);
    put32(32,1); put32(36,1);
    put32(56,0x2000); put32(60,0x2000);
    put32(64,0x11223344); put32(68,0x55667788);
    file[74]=1; // absolute: skip 0, patch 1
    file[76]=1; file[78]=1; // relative: skip 1, patch 1
    std::array<std::uint8_t,8> code{};
    std::array<std::uint8_t,4> ro{}, data{};
    ThreeDsxSegmentBuffers b{code.data(),code.size(),ro.data(),ro.size(),data.data(),data.size()};
    ThreeDsxInfo info{};
    const ThreeDsxSegmentBases bases{0x100000,0x101000,0x102000};
    assert(loadThreeDsxSegments(file.data(),file.size(),b,&info)==ThreeDsxLoadStatus::kLoaded);
    assert(applyThreeDsxRelocations(file.data(),file.size(),b,bases)==ThreeDsxRelocationStatus::kApplied);
    ThreeDsxArmMemoryView view(info,b,bases);
    assert(view.valid());
    std::uint32_t word=0;
    assert(view.bus().read32(bases.code,word) && word==bases.data);
    assert(view.bus().read32(bases.code+4,word) && word==0x1FFC);
    assert(view.bus().read32(bases.data,word) && word==0x55667788);
    // Overlapping tables must be rejected before either patch is applied.
    file[76]=0;
    assert(loadThreeDsxSegments(file.data(),file.size(),b,&info)==ThreeDsxLoadStatus::kLoaded);
    const auto before=code;
    assert(applyThreeDsxRelocations(file.data(),file.size(),b,bases)==ThreeDsxRelocationStatus::kOverlappingRelocations);
    assert(code==before);
}
