#include "three_dsx_arm_memory.h"
#include <cassert>
#include <cstdint>

int main() {
    std::uint8_t code[4]{1,2,3,4}, ro[4]{5,6,7,8}, data[4]{9,10,11,12};
    cyber3ds::ThreeDsxInfo info{};
    info.codeSize = 4; info.readOnlySize = 4; info.dataSize = 4;
    cyber3ds::ThreeDsxSegmentBuffers b{code,4,ro,4,data,4};
    cyber3ds::ThreeDsxSegmentBases bases{0x100000,0x101000,0x102000};
    cyber3ds::ThreeDsxArmMemoryView view(info,b,bases);
    assert(view.valid());
    std::uint32_t value = 0;
    assert(view.bus().read32(bases.code,value) && value == 0x04030201U);
    assert(!view.bus().write32(bases.code,0));
    assert(!view.bus().write32(bases.readOnly,0));
    assert(view.bus().write32(bases.data,0x12345678U));
    assert(data[0] == 0x78 && data[3] == 0x12);
    assert(!view.bus().read32(bases.data+1,value));
    bases.data = bases.code;
    cyber3ds::ThreeDsxArmMemoryView overlap(info,b,bases);
    assert(!overlap.valid());
    bases.data = 0x102001;
    cyber3ds::ThreeDsxArmMemoryView unaligned(info,b,bases);
    assert(!unaligned.valid());
    bases.data = 0x102000;
    b.data = code;
    cyber3ds::ThreeDsxArmMemoryView alias(info,b,bases);
    assert(!alias.valid());
    b.data = data;
    std::uint8_t stackStorage[4096]{};
    cyber3ds::ThreeDsxStack stack{stackStorage, sizeof stackStorage, 0x200000};
    cyber3ds::ThreeDsxArmMemoryView separate(info,b,bases,&stack);
    assert(separate.valid());
    b.data = stackStorage + 16;
    cyber3ds::ThreeDsxArmMemoryView stackAlias(info,b,bases,&stack);
    assert(!stackAlias.valid());
    b.data = data;
    b.code = stackStorage + 32;
    cyber3ds::ThreeDsxArmMemoryView codeAlias(info,b,bases,&stack);
    assert(!codeAlias.valid());
    b.code = code;
    b.readOnly = stackStorage + 64;
    cyber3ds::ThreeDsxArmMemoryView readOnlyAlias(info,b,bases,&stack);
    assert(!readOnlyAlias.valid());
    b.readOnly = ro;
    stack.base = bases.data;
    cyber3ds::ThreeDsxArmMemoryView guestOverlap(info,b,bases,&stack);
    assert(!guestOverlap.valid());
    stack.base = 0x200000;
    cyber3ds::ThreeDsxArmMemoryView restored(info,b,bases,&stack);
    assert(restored.valid());
}
