#include "pica200_register_bank.h"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>

int main() {
    using namespace cyber3ds;
    std::array<std::uint32_t, 4U> registers{{
        0x11223344U, 0xAABBCCDDU, 0U, 0xFFFFFFFFU
    }};
    Pica200RegisterBank bank(registers.data(), registers.size());
    assert(bank.valid());
    assert(bank.size() == registers.size());

    // Each mask bit selects one complete byte lane.
    assert(bank.write({0U, 0x01U, 0x000000AAU}));
    assert(registers[0] == 0x112233AAU);
    assert(bank.write({0U, 0x02U, 0x0000BB00U}));
    assert(registers[0] == 0x1122BBAAU);
    assert(bank.write({0U, 0x04U, 0x00CC0000U}));
    assert(registers[0] == 0x11CCBBAAU);
    assert(bank.write({0U, 0x08U, 0xDD000000U}));
    assert(registers[0] == 0xDDCCBBAAU);

    // Combined masks update only selected byte lanes.
    assert(bank.write({1U, 0x05U, 0x11223344U}));
    assert(registers[1] == 0xAA22CC44U);
    assert(bank.write({1U, 0x0AU, 0x55667788U}));
    assert(registers[1] == 0x55227744U);
    assert(bank.write({1U, 0x0FU, 0x12345678U}));
    assert(registers[1] == 0x12345678U);

    // A zero mask is a valid no-op; reading is bounded.
    assert(bank.write({2U, 0U, 0xDEADBEEFU}));
    assert(registers[2] == 0U);
    std::uint32_t value = 0U;
    assert(bank.read(1U, value) && value == 0x12345678U);
    assert(!bank.read(4U, value));
    assert(!bank.write({4U, 0x0FU, 0U}));
    assert(!bank.write({0U, 0x10U, 0U}));

    // A decoded command list can feed the bank through a visitor.
    const std::array<std::uint32_t, 4U> commandWords{{
        0x0000AB00U, 0x00020001U, 0x00001234U, 0x000F0002U
    }};
    assert(decodePica200CommandStream(
        commandWords.data(), commandWords.size(),
        [&bank](const Pica200RegisterWrite& write) {
            return bank.write(write);
        }));
    assert(registers[1] == 0x1234AB78U);
    assert(registers[2] == 0x00001234U);

    // Batch application validates the entire stream before mutating state.
    const std::array<std::uint32_t, 4U> validBatch{{
        0xDEADBEEFU, 0x000F0000U, 0xCAFEBABEU, 0x000F0001U
    }};
    assert(bank.applyCommandStream(validBatch.data(), validBatch.size()));
    assert(registers[0] == 0xDEADBEEFU);
    assert(registers[1] == 0xCAFEBABEU);

    const std::array<std::uint32_t, 4U> invalidTail{{
        0x01020304U, 0x000F0000U, 0xAABBCCDDU, 0x000F0009U
    }};
    const auto before0 = registers[0];
    const auto before1 = registers[1];
    assert(!bank.applyCommandStream(invalidTail.data(), invalidTail.size()));
    assert(registers[0] == before0 && registers[1] == before1);

    const std::array<std::uint8_t, 8U> byteBatch{{
        0x78U, 0x56U, 0x34U, 0x12U, 0x00U, 0x00U, 0x0FU, 0x00U
    }};
    assert(bank.applyCommandBytes(byteBatch.data(), byteBatch.size()));
    assert(registers[0] == 0x12345678U);
    const auto beforeBytes = registers[0];
    assert(!bank.applyCommandBytes(byteBatch.data(), 7U));
    assert(registers[0] == beforeBytes);

    Pica200RegisterBank nullBank(nullptr, 4U);
    assert(!nullBank.valid());
    assert(!nullBank.read(0U, value));
    assert(!nullBank.write({0U, 0x0FU, 1U}));
    Pica200RegisterBank emptyBank(registers.data(), 0U);
    assert(!emptyBank.valid());
    assert(!emptyBank.write({0U, 0x0FU, 1U}));
    return 0;
}
