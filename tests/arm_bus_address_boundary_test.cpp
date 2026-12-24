#include "arm_memory_bus.h"
#include <array>
#include <cassert>
#include <cstdint>

int main() {
    using cyber3ds::ArmMemoryBus;
    std::array<std::uint8_t, 4> bytes{{1, 2, 3, 4}};
    ArmMemoryBus bus(bytes.data(), bytes.size(), nullptr, 0U, 0xFFFFFFFCU);
    std::uint32_t word = 0;
    assert(bus.read32(0xFFFFFFFCU, word) && word == 0x04030201U);
    assert(!bus.read32(0xFFFFFFFDU, word) && word == 0x04030201U);
    assert(!bus.write32(0xFFFFFFFDU, 0U));
    assert((bytes == std::array<std::uint8_t, 4>{{1, 2, 3, 4}}));
    assert(bus.write32(0xFFFFFFFCU, 0xAABBCCDDU));
    assert((bytes == std::array<std::uint8_t, 4>{{0xDD, 0xCC, 0xBB, 0xAA}}));
    std::uint16_t half = 0;
    assert(bus.read16(0xFFFFFFFEU, half) && half == 0xAABBU);
    assert(!bus.write16(0xFFFFFFFFU, 0U));
    assert(!bus.canWrite32(0xFFFFFFFFU));
    std::array<std::uint8_t, 4> bank{};
    assert(!bus.mapBank(bank.data(), bank.size(), 0xFFFFFFFEU, true));
    assert(bus.mapBank(bank.data(), bank.size(), 0xFFFFFFF8U, false));
    assert(bus.read32(0xFFFFFFF8U, word) && word == 0U);
    assert(!bus.write32(0xFFFFFFF8U, 1U));
    assert(!bus.read32(0xFFFFFFFAU, word));
    // Adjacent mappings must not allow a multi-byte access across banks.
    std::array<std::uint8_t, 4> adjacent{{5, 6, 7, 8}};
    assert(bus.mapBank(adjacent.data(), adjacent.size(), 0xFFFFFFF4U, true));
    assert(bus.read32(0xFFFFFFF4U, word) && word == 0x08070605U);
    assert(!bus.read32(0xFFFFFFF6U, word) && word == 0x08070605U);
    assert(!bus.write32(0xFFFFFFF6U, 0U));
    assert((adjacent == std::array<std::uint8_t, 4>{{5, 6, 7, 8}}));
    assert(!bus.mapBank(adjacent.data() + 1, 2U, 0xFFFFFFE0U, true));
    return 0;
}
