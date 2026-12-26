#include "cxi_arm_memory_view.h"
#include <array>
#include <cassert>
using namespace cyber3ds;
int main() {
    std::array<std::uint8_t, 12> bytes{{1,2,3,4,5,6,7,8,0,0,0,0}};
    CxiLoadedProcessImage image{};
    image.segments[0] = {0x100000, 4, 0};
    image.segments[1] = {0x101000, 2, 4};
    image.segments[2] = {0x102000, 2, 6};
    image.codeBytes = 8;
    image.bssOffsetBytes = 8;
    image.bssBytes = 4;
    image.bssVirtualAddress = 0x102002;
    CxiArmMemoryView view(image, bytes.data(), bytes.size());
    assert(view.valid());
    std::uint8_t value = 0;
    assert(view.bus().read8(0x100000, value) && value == 1);
    assert(!view.bus().write8(0x100000, 9));
    assert(!view.bus().write8(0x101000, 9));
    assert(view.bus().write8(0x102000, 9) && bytes[6] == 9);
    assert(view.bus().write8(0x102005, 7) && bytes[11] == 7);
    assert(!view.bus().write8(0x102006, 7));
    CxiArmMemoryView shortView(image, bytes.data(), 11);
    assert(!shortView.valid());
    image.segments[1].virtualAddress = 0x100000;
    CxiArmMemoryView overlap(image, bytes.data(), bytes.size());
    assert(!overlap.valid());
    return 0;
}
