#include "arm_thumb_fetch.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>

int main() {
    std::array<std::uint8_t, 8U> bytes{
        0x34U, 0x12U, 0x78U, 0x56U, 0xBCU, 0x9AU, 0xF0U, 0xDEU
    };
    const cyber3ds::ArmMemoryBus memory(bytes.data(), bytes.size());
    cyber3ds::ArmCpuState state{};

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

    std::cout << "Bounded Thumb fetch tests passed\n";
    return 0;
}
