#include "cxi_arm_memory_view.h"
#include "arm_stack_init.h"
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
    std::array<std::uint8_t, 32> stack{};
    CxiArmMemoryView stackedView(image, bytes.data(), bytes.size(),
                                 stack.data(), stack.size(), 0x200000);
    assert(stackedView.valid() && stackedView.hasStack());
    assert(stackedView.stackTop() == 0x200020U);
    ArmCpuState state{};
    assert(initializeArmStack(state, stackedView.bus(), stackedView.stackTop()) ==
           ArmStackInitStatus::kReady);
    assert(state.registers[kArmStackPointer] == 0x200020U);
    assert(stackedView.bus().write32(0x20001CU, 0x53544143U));
    std::uint32_t stackWord = 0U;
    assert(stackedView.bus().read32(0x20001CU, stackWord) &&
           stackWord == 0x53544143U);
    CxiArmMemoryView overlappingStack(image, bytes.data(), bytes.size(),
                                      stack.data(), stack.size(), 0x100000);
    assert(!overlappingStack.valid());
    CxiArmMemoryView overflowingStack(image, bytes.data(), bytes.size(),
                                      stack.data(), stack.size(), 0xFFFFFFF0U);
    assert(!overflowingStack.valid());
    image.segments[1].virtualAddress = 0x100000;
    CxiArmMemoryView overlap(image, bytes.data(), bytes.size());
    assert(!overlap.valid());
    return 0;
}
