#include "arm_mixed_program_run.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>

int main() {
    using namespace cyber3ds;

    std::array<std::uint8_t, 128U> bytes{};
    ArmMemoryBus memory(bytes.data(), bytes.size());
    ArmCpuState state{};

    // A32 BX enters Thumb, Thumb executes MOVS and BX, then A32 resumes.
    assert(memory.write32(8U, 0xE12FFF13U));  // BX R3
    assert(memory.write16(32U, 0x2007U));      // MOVS R0, #7
    assert(memory.write16(34U, 0x4720U));      // BX R4
    assert(memory.write32(48U, 0xE0810002U)); // ADD R0, R1, R2
    assert(writeArmRegister(state, kArmProgramCounter, 8U));
    assert(writeArmRegister(state, 3U, 33U));
    assert(writeArmRegister(state, 4U, 48U));
    assert(writeArmRegister(state, 1U, 4U));
    assert(writeArmRegister(state, 2U, 5U));

    const auto completed = runArmMixedProgram(
            CpuTarget::kArm11, state, memory, 4U);
    assert(completed.status == ArmMixedProgramRunStatus::kStepLimitReached);
    assert(completed.requestedSteps == 4U);
    assert(completed.completedSteps == 4U);
    assert(completed.hasLastStep);
    assert(completed.lastInstructionSet == ArmInstructionSetState::kA32);
    assert(completed.pcBefore == 48U && completed.pcAfter == 52U);

    std::uint32_t value = 0U;
    assert(readArmRegister(state, 0U, value) && value == 9U);
    assert(readArmRegister(state, kArmProgramCounter, value) && value == 52U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kA32);

    // Zero and excessive limits are rejected without changing the CPU.
    const auto invalidZero = runArmMixedProgram(
            CpuTarget::kArm11, state, memory, 0U);
    assert(invalidZero.status == ArmMixedProgramRunStatus::kInvalidStepLimit);
    assert(invalidZero.completedSteps == 0U);
    assert(readArmRegister(state, kArmProgramCounter, value) && value == 52U);

    const auto invalidLarge = runArmMixedProgram(
            CpuTarget::kArm11, state, memory,
            kArmMaximumMixedProgramSteps + 1U);
    assert(invalidLarge.status == ArmMixedProgramRunStatus::kInvalidStepLimit);
    assert(readArmRegister(state, kArmProgramCounter, value) && value == 52U);

    // An unsupported Thumb instruction stops without advancing PC.
    std::array<std::uint8_t, 32U> unsupportedBytes{};
    ArmMemoryBus unsupportedMemory(
            unsupportedBytes.data(), unsupportedBytes.size());
    ArmCpuState unsupportedState{};
    writeArmInstructionSetState(
            unsupportedState, ArmInstructionSetState::kThumb);
    assert(writeArmRegister(unsupportedState, kArmProgramCounter, 8U));
    assert(unsupportedMemory.write16(8U, 0xDE00U));
    const auto stopped = runArmMixedProgram(
            CpuTarget::kArm11, unsupportedState, unsupportedMemory, 2U);
    assert(stopped.status == ArmMixedProgramRunStatus::kStoppedOnError);
    assert(stopped.completedSteps == 0U);
    assert(stopped.hasLastStep);
    assert(stopped.lastInstructionSet == ArmInstructionSetState::kThumb);
    assert(readArmRegister(unsupportedState, kArmProgramCounter, value) &&
           value == 8U);

    std::cout << "ARM mixed A32/Thumb bounded program runner tests passed\n";
    return 0;
}
