#include "arm_memory_bus.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <limits>

int main() {
    using namespace cyber3ds;

    std::array<std::uint8_t, 8U> bytes{};
    ArmMemoryBus bus(bytes.data(), bytes.size());
    assert(bus.sizeBytes() == 8U);

    assert(bus.write8(0U, 0xA5U));
    std::uint8_t value8 = 0U;
    assert(bus.read8(0U, value8) && value8 == 0xA5U);

    assert(bus.write16(1U, 0xBEEFU));
    std::uint16_t value16 = 0U;
    assert(bus.read16(1U, value16) && value16 == 0xBEEFU);
    assert(bytes[1U] == 0xEFU && bytes[2U] == 0xBEU);

    assert(bus.write32(3U, 0x12345678U));
    std::uint32_t value32 = 0U;
    assert(bus.read32(3U, value32) && value32 == 0x12345678U);
    assert(bytes[3U] == 0x78U && bytes[6U] == 0x12U);

    assert(!bus.read16(7U, value16));
    assert(!bus.read32(5U, value32));
    assert(!bus.write32(6U, 0xFFFFFFFFU));
    assert(!bus.read8(8U, value8));
    assert(!bus.read32(std::numeric_limits<std::uint32_t>::max(), value32));

    ArmMemoryBus nullBus(nullptr, 8U);
    assert(nullBus.sizeBytes() == 0U);
    assert(!nullBus.read8(0U, value8));
    assert(!nullBus.write8(0U, 1U));

    ArmMemoryBus emptyBus(bytes.data(), 0U);
    assert(!emptyBus.read8(0U, value8));
    assert(!emptyBus.write8(0U, 1U));

    std::cout << "ARM bounded memory bus tests passed\n";
    return 0;
}
