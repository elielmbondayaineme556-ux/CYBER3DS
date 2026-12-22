#include "three_dsx_arm_memory.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>

int main() {
    using namespace cyber3ds;
    std::array<std::uint8_t, 8U> code{{0x01U, 0x02U, 0x03U, 0x04U}};
    std::array<std::uint8_t, 4U> ro{{0x11U, 0x12U, 0x13U, 0x14U}};
    std::array<std::uint8_t, 8U> data{{0x21U, 0x22U, 0x23U, 0x24U}};
    ThreeDsxInfo info{};
    info.codeSize = 4U;
    info.readOnlySize = 4U;
    info.dataSize = 8U; // Includes four bytes of BSS.
    info.bssSize = 4U;
    ThreeDsxSegmentBuffers buffers{
        code.data(), code.size(), ro.data(), ro.size(), data.data(), data.size()
    };
    const ThreeDsxSegmentBases bases{0x00100000U, 0x00101000U, 0x00102000U};
    ThreeDsxArmMemoryView view(info, buffers, bases);
    assert(view.valid());

    std::uint32_t word = 0U;
    assert(view.bus().read32(bases.code, word) && word == 0x04030201U);
    assert(view.bus().read32(bases.readOnly, word) && word == 0x14131211U);
    assert(view.bus().read32(bases.data, word) && word == 0x24232221U);
    assert(view.bus().read32(bases.data + 4U, word) && word == 0U);
    assert(!view.bus().write32(bases.code, 0U));
    assert(!view.bus().write32(bases.readOnly, 0U));
    assert(view.bus().write32(bases.data, 0xAABBCCDDU));
    assert(data[0] == 0xDDU && data[3] == 0xAAU);

    ThreeDsxSegmentBases overlap{0x00100000U, 0x00100004U, 0x00102000U};
    ThreeDsxArmMemoryView rejected(info, buffers, overlap);
    assert(!rejected.valid());

    ThreeDsxSegmentBuffers tooSmall = buffers;
    tooSmall.dataCapacity = 4U;
    ThreeDsxArmMemoryView insufficient(info, tooSmall, bases);
    assert(!insufficient.valid());

    ThreeDsxInfo emptyReadOnly = info;
    emptyReadOnly.readOnlySize = 0U;
    ThreeDsxSegmentBuffers noReadOnly = buffers;
    noReadOnly.readOnly = nullptr;
    noReadOnly.readOnlyCapacity = 0U;
    ThreeDsxArmMemoryView optionalBank(emptyReadOnly, noReadOnly, bases);
    assert(optionalBank.valid());
    assert(optionalBank.bus().read32(bases.code, word));

    std::cout << "3DSX ARM memory bridge tests passed\n";
    return 0;
}
