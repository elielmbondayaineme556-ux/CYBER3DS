#include "arm_tcm_memory.h"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <iostream>

int main() {
    using namespace cyber3ds;

    Arm946TcmRegion region{};
    constexpr std::uint32_t regionRegister =
        0x10000000U | (5U << 1U);
    assert(configureArm946TcmRegion(regionRegister, 4096U,
            Arm946TcmKind::kData, region) ==
            Arm946TcmRegionStatus::kConfigured);

    std::array<std::uint8_t, 4096U> backing{};
    Arm946TcmMemory memory(backing.data(), backing.size(), region);
    assert(memory.valid());

    const std::array<std::uint8_t, 4U> first{{0x11U, 0x22U, 0x33U, 0x44U}};
    assert(memory.write(0x10000020U, first.data(), first.size()));

    std::array<std::uint8_t, 4U> readback{};
    assert(memory.read(0x10004020U, readback.data(), readback.size()));
    assert(readback == first);

    // A transfer crossing the physical end wraps to byte zero, while remaining
    // inside the larger visible alias window.
    const std::array<std::uint8_t, 4U> crossing{{0xA1U, 0xB2U, 0xC3U, 0xD4U}};
    assert(memory.write(0x10000FFEU, crossing.data(), crossing.size()));
    std::array<std::uint8_t, 4U> wrapped{};
    assert(memory.read(0x10000FFEU, wrapped.data(), wrapped.size()));
    assert(wrapped == crossing);
    assert(backing[4094U] == 0xA1U);
    assert(backing[4095U] == 0xB2U);
    assert(backing[0U] == 0xC3U);
    assert(backing[1U] == 0xD4U);

    assert(!memory.read(0x10010000U, readback.data(), 1U));
    assert(!memory.write(0x10010000U, first.data(), 1U));
    assert(!memory.read(0x10000020U, nullptr, 1U));
    assert(!memory.write(0x10000020U, nullptr, 1U));
    assert(!memory.read(0x10000020U, readback.data(), 0U));

    Arm946TcmMemory wrongBacking(backing.data(), backing.size() - 1U, region);
    assert(!wrongBacking.valid());
    assert(!wrongBacking.read(0x10000020U, readback.data(), 1U));

    std::cout << "ARM946E-S TCM memory tests passed\n";
    return 0;
}
