#include "three_dsx_arm_memory.h"
#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>

int main() {
    using namespace cyber3ds;
    // Synthetic image: one absolute relocation in code points to data.
    // Header (32), relocation headers (24), segments (16), table (4).
    std::array<std::uint8_t, 76> file{};
    auto put32 = [&](std::size_t p, std::uint32_t v) {
        for (unsigned i = 0; i < 4; ++i)
            file[p+i] = static_cast<std::uint8_t>(v >> (8*i));
    };
    std::memcpy(file.data(), "3DSX", 4);
    file[4] = 32; file[6] = 8;
    put32(16, 8); put32(20, 4); put32(24, 4);
    put32(32, 1); // code absolute relocation count
    put32(56, 0x2000); // image offset of first data byte
    put32(60, 0xAABBCCDD);
    put32(64, 0x11223344);
    put32(68, 0x55667788);
    file[74] = 1; // skip 0 words, patch 1 word
    std::array<std::uint8_t,8> code{};
    std::array<std::uint8_t,4> ro{}, data{};
    ThreeDsxSegmentBuffers buffers{code.data(),code.size(),ro.data(),ro.size(),data.data(),data.size()};
    ThreeDsxInfo info{};
    const ThreeDsxSegmentBases bases{0x100000,0x101000,0x102000};
    assert(loadThreeDsxSegments(file.data(),file.size(),buffers,&info) == ThreeDsxLoadStatus::kLoaded);
    assert(applyThreeDsxRelocations(file.data(),file.size(),buffers,bases) == ThreeDsxRelocationStatus::kApplied);
    ThreeDsxArmMemoryView view(info,buffers,bases);
    assert(view.valid());
    std::uint32_t word = 0;
    assert(view.bus().read32(bases.code,word) && word == bases.data);
    assert(view.bus().read32(word,word) && word == 0x55667788);
    assert(view.bus().read32(bases.code+4,word) && word == 0xAABBCCDD);
    assert(!view.bus().write32(bases.code,0));
    assert(view.bus().write32(bases.data,0xCAFEBABE));
    assert(view.bus().read32(bases.data,word) && word == 0xCAFEBABE);
    // A bad second patch must leave all output segments unchanged.
    file[74] = 2;
    put32(60,0x3000); // outside the image
    assert(loadThreeDsxSegments(file.data(),file.size(),buffers,&info) == ThreeDsxLoadStatus::kLoaded);
    const auto before = code;
    assert(applyThreeDsxRelocations(file.data(),file.size(),buffers,bases) == ThreeDsxRelocationStatus::kTargetOutsideSegments);
    assert(code == before);
}
