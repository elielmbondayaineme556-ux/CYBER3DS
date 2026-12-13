#include "arm_program_run.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>

int main() {
    using namespace cyber3ds;
    std::uint32_t value = 0U;

    // BLNE is taken when Z=0: LR receives the return address and PC branches.
    std::array<std::uint8_t, 64U> takenBytes{};
    ArmMemoryBus takenMemory(takenBytes.data(), takenBytes.size());
    ArmCpuState takenState{};
    assert(takenMemory.write32(8U, 0x1B000000U));   // BLNE from 8 to 16
    assert(takenMemory.write32(16U, 0xE0810002U));  // ADD at branch target
    assert(writeArmRegister(takenState, kArmProgramCounter, 8U));
    assert(writeArmRegister(takenState, 1U, 4U));
    assert(writeArmRegister(takenState, 2U, 9U));
    assert(writeArmRegister(takenState, 14U, 0x12345678U));
    writeArmStatusFlag(takenState, ArmStatusFlag::Zero, false);

    const auto taken = runArmA32Program(
            CpuTarget::kArm11, takenState, takenMemory, 2U);
    assert(taken.status == ArmProgramRunStatus::kStepLimitReached);
    assert(taken.completedSteps == 2U);
    assert(taken.lastStep.pcBefore == 16U);
    assert(readArmRegister(takenState, 14U, value) && value == 12U);
    assert(readArmRegister(takenState, 0U, value) && value == 13U);
    assert(readArmRegister(takenState, kArmProgramCounter, value) && value == 20U);

    // BLNE is skipped when Z=1: LR must remain unchanged and execution is
    // sequential at address 12.
    std::array<std::uint8_t, 64U> skippedBytes{};
    ArmMemoryBus skippedMemory(skippedBytes.data(), skippedBytes.size());
    ArmCpuState skippedState{};
    assert(skippedMemory.write32(8U, 0x1B000000U));  // BLNE not taken
    assert(skippedMemory.write32(12U, 0xE0810002U)); // sequential ADD
    assert(writeArmRegister(skippedState, kArmProgramCounter, 8U));
    assert(writeArmRegister(skippedState, 1U, 5U));
    assert(writeArmRegister(skippedState, 2U, 6U));
    assert(writeArmRegister(skippedState, 14U, 0xCAFEBABEU));
    writeArmStatusFlag(skippedState, ArmStatusFlag::Zero, true);

    const auto skipped = runArmA32Program(
            CpuTarget::kArm11, skippedState, skippedMemory, 2U);
    assert(skipped.status == ArmProgramRunStatus::kStepLimitReached);
    assert(skipped.completedSteps == 2U);
    assert(skipped.lastStep.pcBefore == 12U);
    assert(readArmRegister(skippedState, 14U, value) && value == 0xCAFEBABEU);
    assert(readArmRegister(skippedState, 0U, value) && value == 11U);
    assert(readArmRegister(skippedState, kArmProgramCounter, value) && value == 16U);

    std::cout << "ARM conditional BL integration tests passed\n";
    return 0;
}
