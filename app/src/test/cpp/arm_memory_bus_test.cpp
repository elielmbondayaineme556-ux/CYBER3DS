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
    std::uint8_t v8 = 0U;
    assert(bus.read8(0U, v8) && v8 == 0xA5U);
    assert(bus.write16(1U, 0xBEEFU));
    std::uint16_t v16 = 0U;
    assert(bus.read16(1U, v16) && v16 == 0xBEEFU);
    assert(bytes[1U] == 0xEFU && bytes[2U] == 0xBEU);
    assert(bus.write32(3U, 0x12345678U));
    std::uint32_t v32 = 0U;
    assert(bus.read32(3U, v32) && v32 == 0x12345678U);
    assert(bytes[3U] == 0x78U && bytes[6U] == 0x12U);
    assert(!bus.read16(7U, v16));
    assert(!bus.read32(5U, v32));
    assert(!bus.write32(6U, 0xFFFFFFFFU));
    assert(!bus.read8(8U, v8));
    assert(!bus.read32(std::numeric_limits<std::uint32_t>::max(), v32));

    InputState buttons;
    TouchInput touch;
    buttons.setButtons(0x81U);
    assert(touch.update(123U, 87U, true));
    const InputSnapshot snapshot = captureInputSnapshot(buttons, touch);
    const InputPort port(snapshot);
    constexpr std::uint32_t base = 0x1000U;
    ArmMemoryBus mapped(bytes.data(), bytes.size(), &port, base);

    assert(mapped.read32(base, v32) && v32 == 0x81U);
    assert(mapped.read32(base + 4U, v32) && v32 == (123U | (87U << 16U)));
    assert(mapped.read32(base + 8U, v32) && v32 == 1U);

    // Only the three aligned 32-bit registers are mapped. Nearby addresses
    // and other access widths must not alias an input register.
    assert(!mapped.read32(base + 1U, v32));
    assert(!mapped.read32(base + 2U, v32));
    assert(!mapped.read32(base + 3U, v32));
    assert(!mapped.read32(base + 12U, v32));
    assert(!mapped.read8(base, v8));
    assert(!mapped.read16(base, v16));
    assert(!mapped.write32(base, 0U));
    assert(!mapped.write32(base + 4U, 0U));
    assert(!mapped.write32(base + 8U, 0U));

    ArmMemoryBus nullBus(nullptr, 8U);
    assert(nullBus.sizeBytes() == 0U);
    assert(!nullBus.read8(0U, v8));
    assert(!nullBus.write8(0U, 1U));
    ArmMemoryBus emptyBus(bytes.data(), 0U);
    assert(!emptyBus.read8(0U, v8));
    assert(!emptyBus.write8(0U, 1U));

    std::cout << "ARM bounded memory bus tests passed\n";
    return 0;
}
