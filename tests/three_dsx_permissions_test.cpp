#include "three_dsx_arm_memory.h"
#include <array>
#include <cassert>
#include <cstdint>

int main() {
    using namespace cyber3ds;
    ThreeDsxInfo info{};
    info.codeSize = 8;
    info.readOnlySize = 4;
    info.dataSize = 8;
    std::array<std::uint8_t, 8> code{}, data{};
    std::array<std::uint8_t, 4> ro{};
    ThreeDsxSegmentBuffers buffers{code.data(), code.size(), ro.data(), ro.size(), data.data(), data.size()};
    ThreeDsxSegmentBases bases{0x100000, 0x101000, 0x102000};
    ThreeDsxArmMemoryView view(info, buffers, bases);
    assert(view.valid());
    auto& bus = view.bus();
    std::uint32_t value = 0;
    assert(!bus.write32(bases.code, 0x12345678));
    assert(!bus.write32(bases.readOnly, 0x12345678));
    assert(bus.write32(bases.data, 0x12345678));
    assert(bus.read32(bases.data, value) && value == 0x12345678);
    assert(!bus.read32(bases.code + 6, value));
    assert(!bus.write32(bases.data + 6, 0));
    assert(bus.read32(bases.data, value) && value == 0x12345678);
    assert(!bus.read32(bases.code + 8, value));
    auto overlap = bases;
    overlap.readOnly = bases.code;
    ThreeDsxArmMemoryView invalid(info, buffers, overlap);
    assert(!invalid.valid());
    auto unaligned = bases;
    unaligned.data++;
    ThreeDsxArmMemoryView invalidAlignment(info, buffers, unaligned);
    assert(!invalidAlignment.valid());
}
