#include "../app/src/main/cpp/arm_memory_bus.h"
#include <cassert>
#include <cstdint>

int main() {
    std::uint8_t ram[8]{}, code[4]{1, 2, 3, 4}, extra[4]{};
    cyber3ds::ArmMemoryBus bus(ram, sizeof ram, nullptr, 0, 0x1000);
    assert(bus.mapBank(code, sizeof code, 0x2000, false));
    assert(!bus.mapBank(extra, sizeof extra, 0x1004, true));
    assert(!bus.mapBank(extra, sizeof extra, 0x2002, true));
    assert(!bus.mapBank(code, sizeof code, 0x3000, true));
    assert(bus.mapBank(extra, sizeof extra, 0x3000, true));
    std::uint32_t value = 0;
    assert(bus.read32(0x2000, value) && value == 0x04030201U);
    assert(!bus.write8(0x2000, 0));
    assert(!bus.read32(0x2001, value));
    assert(bus.write32(0x3000, 0x12345678U));
    assert(bus.read32(0x3000, value) && value == 0x12345678U);
    assert(!bus.write32(0x1006, 1));
    assert(!bus.read32(0xFFFFFFFFU, value));
    return 0;
}
