#include "cxi_arm_entry.h"
#include <array>
#include <cassert>
using namespace cyber3ds;
int main() {
    std::array<std::uint8_t, 8> bytes{};
    CxiLoadedProcessImage image{};
    image.segments[0] = {0x100000, 8, 0};
    image.segments[1].imageOffsetBytes = 8;
    image.segments[2].imageOffsetBytes = 8;
    image.codeBytes = 8;
    image.bssOffsetBytes = 8;
    CxiArmMemoryView view(image, bytes.data(), bytes.size());
    assert(view.valid());
    ArmCpuState state{};
    assert(initializeCxiArmEntry(image, view, 0x100000, ArmInstructionSetState::kA32, state) == CxiArmEntryStatus::kReady);
    assert(state.registers[kArmProgramCounter] == 0x100000);
    assert(state.cpsr == 0x10);
    assert(initializeCxiArmEntry(image, view, 0x100006, ArmInstructionSetState::kThumb, state) == CxiArmEntryStatus::kReady);
    assert(state.cpsr == 0x30 && state.registers[kArmProgramCounter] == 0x100006);
    assert(initializeCxiArmEntry(image, view, 0x100006, ArmInstructionSetState::kA32, state) == CxiArmEntryStatus::kInvalidEntry);
    assert(initializeCxiArmEntry(image, view, 0x100008, ArmInstructionSetState::kThumb, state) == CxiArmEntryStatus::kInvalidEntry);
    assert(initializeCxiArmEntry(image, view, 0x0FFFFC, ArmInstructionSetState::kA32, state) == CxiArmEntryStatus::kInvalidEntry);
    assert(initializeCxiArmEntry(image, view, 0x100001, ArmInstructionSetState::kThumb, state) == CxiArmEntryStatus::kInvalidEntry);
    assert(state.cpsr == 0x30 && state.registers[kArmProgramCounter] == 0x100006);
    assert(initializeCxiArmEntry(image, view, 0x100000, static_cast<ArmInstructionSetState>(9), state) == CxiArmEntryStatus::kInvalidSet);

    // Atomic guest-bank mapping: a failed second mapping must not publish
    // the valid first mapping.
    std::array<std::uint8_t, 4> primary{{1U, 2U, 3U, 4U}};
    std::array<std::uint8_t, 4> bankA{{5U, 6U, 7U, 8U}};
    std::array<std::uint8_t, 4> bankB{{9U, 10U, 11U, 12U}};
    ArmMemoryBus bus(primary.data(), primary.size(), nullptr, 0U, 0x1000U);
    std::array<ArmMemoryBus::BankMapping, 2U> invalidBanks{{
        {bankA.data(), bankA.size(), 0x2000U, true, true},
        {bankB.data(), bankB.size(), 0x2002U, true, true}
    }};
    assert(!bus.mapBanksAtomically(invalidBanks, invalidBanks.size()));
    std::uint8_t byte = 0U;
    assert(!bus.read8(0x2000U, byte));

    std::array<ArmMemoryBus::BankMapping, 2U> validBanks{{
        {bankA.data(), bankA.size(), 0x2000U, false, true},
        {bankB.data(), bankB.size(), 0x3000U, true, false}
    }};
    assert(bus.mapBanksAtomically(validBanks, validBanks.size()));
    assert(bus.read8(0x2000U, byte) && byte == 5U);
    assert(!bus.write8(0x2000U, 0U));
    std::uint32_t instruction = 0U;
    assert(bus.fetch32(0x2000U, instruction));
    assert(instruction == 0x08070605U);
    assert(bus.write8(0x3000U, 0x5AU));
    std::uint16_t halfword = 0U;
    assert(!bus.fetch16(0x3000U, halfword));

    return 0;
}
