#include "arm_thumb_fetch.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>

int main() {
    std::array<std::uint8_t, 8U> bytes{
        0x34U, 0x12U, 0x78U, 0x56U, 0xBCU, 0x9AU, 0xF0U, 0xDEU
    };
    cyber3ds::ArmMemoryBus memory(bytes.data(), bytes.size());
    cyber3ds::ArmCpuState state{};

    state.registers[0] = 0x12345678U;
    const auto initialRegisters = state.registers;
    const auto initialCpsr = state.cpsr;
    auto result = cyber3ds::fetchArmThumbInstruction(2U, state, memory);
    assert(result.status ==
           cyber3ds::ArmThumbFetchStatus::kWrongInstructionSetState);
    assert(result.instructionHalfword == 0U);

    cyber3ds::writeArmInstructionSetState(
            state, cyber3ds::ArmInstructionSetState::kThumb);

    result = cyber3ds::fetchArmThumbInstruction(2U, state, memory);
    assert(result.status == cyber3ds::ArmThumbFetchStatus::kReady);
    assert(result.instructionAddress == 2U);
    assert(result.instructionHalfword == 0x5678U);

    result = cyber3ds::fetchArmThumbInstruction(3U, state, memory);
    assert(result.status == cyber3ds::ArmThumbFetchStatus::kUnalignedAddress);
    assert(result.instructionHalfword == 0U);

    result = cyber3ds::fetchArmThumbInstruction(8U, state, memory);
    assert(result.status == cyber3ds::ArmThumbFetchStatus::kMemoryOutOfRange);
    assert(result.instructionHalfword == 0U);

    result = cyber3ds::fetchArmThumbInstruction(0xFFFFFFFFU, state, memory);
    assert(result.status == cyber3ds::ArmThumbFetchStatus::kUnalignedAddress);

    memory.setArm9Protection({0U, 4096ULL, true}, {true, false, false});
    result = cyber3ds::fetchArmThumbInstruction(2U, state, memory);
    assert(result.status == cyber3ds::ArmThumbFetchStatus::kExecuteDenied);
    assert(result.instructionHalfword == 0U);
    result = cyber3ds::fetchArmThumbInstruction(8U, state, memory);
    assert(result.status == cyber3ds::ArmThumbFetchStatus::kMemoryOutOfRange);
    memory.setArm9Protection({0U, 4096ULL, true}, {true, false, true});
    result = cyber3ds::fetchArmThumbInstruction(2U, state, memory);
    assert(result.status == cyber3ds::ArmThumbFetchStatus::kReady);
    // A halfword must fit entirely in the mapped backing, even when the
    // protection region itself is larger than the backing.
    result = cyber3ds::fetchArmThumbInstruction(8U, state, memory);
    assert(result.status == cyber3ds::ArmThumbFetchStatus::kMemoryOutOfRange);
    assert(result.instructionHalfword == 0U);
    result = cyber3ds::fetchArmThumbInstruction(6U, state, memory);
    assert(result.status == cyber3ds::ArmThumbFetchStatus::kReady);
    assert(result.instructionHalfword == 0xDEF0U);
    // Alignment errors take precedence over protection and backing checks.
    memory.setArm9Protection({0U, 4096ULL, true}, {true, false, false});
    result = cyber3ds::fetchArmThumbInstruction(3U, state, memory);
    assert(result.status == cyber3ds::ArmThumbFetchStatus::kUnalignedAddress);
    assert(result.instructionHalfword == 0U);
    // Wrong instruction-set state is reported before any address checks.
    cyber3ds::writeArmInstructionSetState(state, cyber3ds::ArmInstructionSetState::kA32);
    result = cyber3ds::fetchArmThumbInstruction(3U, state, memory);
    assert(result.status == cyber3ds::ArmThumbFetchStatus::kWrongInstructionSetState);
    assert(result.instructionHalfword == 0U);
    cyber3ds::writeArmInstructionSetState(state, cyber3ds::ArmInstructionSetState::kThumb);
    // Fetch is observational, including on denied and out-of-range requests.
    assert(state.registers == initialRegisters);
    assert(state.cpsr == (initialCpsr | cyber3ds::kArmCpsrThumbStateMask));
    memory.clearArm9Protection();

    std::cout << "Bounded Thumb fetch tests passed\n";
    return 0;
}
