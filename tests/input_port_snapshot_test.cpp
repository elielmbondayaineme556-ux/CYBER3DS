#include "../app/src/main/cpp/arm_memory_bus.h"
#include <cassert>
#include <cstdint>

int main() {
    cyber3ds::InputSnapshot snapshot{0x12U, {true, 100U, 200U}};
    cyber3ds::InputPort port(snapshot);
    std::uint8_t ram[16]{};
    cyber3ds::ArmMemoryBus bus(ram, sizeof ram, &port, 0x2000U, 0x1000U);
    snapshot.buttons = 0;
    snapshot.touch.pressed = false;
    std::uint32_t value = 0;
    assert(bus.read32(0x2000U, value) && value == 0x12U);
    assert(bus.read32(0x2004U, value) && value == (100U | (200U << 16U)));
    assert(bus.read32(0x2008U, value) && value == 1U);
    assert(!bus.read32(0x2001U, value));
    assert(!bus.write32(0x2000U, 0U));
    assert(!bus.mapBank(ram, sizeof ram, 0x2000U, true));
    return 0;
}
