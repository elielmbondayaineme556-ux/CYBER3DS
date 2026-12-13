#include "arm_program_run.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>

int main() {
    using namespace cyber3ds;

    std::array<std::uint8_t, 128U> bytes{};
    ArmMemoryBus memory(bytes.data(), bytes.size());
    ArmCpuState state{};

    assert(memory.write32(8U, 0xE0810002U));   // ADD R0, R1, R2
    assert(memory.write32(12U, 0xE0800002U));  // ADD R0, R0, R2
    assert(writeArmRegister(state, kArmProgramCounter, 8U));
    assert(writeArmRegister(state, 1U, 7U));
    assert(writeArmRegister(state, 2U, 5U));

    const auto invalidZero = runArmA32Program(
            CpuTarget::kArm11, state, memory, 0U);
    assert(invalidZero.status == ArmProgramRunStatus::kInvalidStepLimit);
    assert(!invalidZero.hasLastStep);
    std::uint32_t value = 0U;
    assert(readArmRegister(state, kArmProgramCounter, value) && value == 8U);

    const auto invalidLarge = runArmA32Program(
            CpuTarget::kArm11, state, memory, kArmMaximumProgramSteps + 1U);
    assert(invalidLarge.status == ArmProgramRunStatus::kInvalidStepLimit);
    assert(readArmRegister(state, kArmProgramCounter, value) && value == 8U);

    const auto completed = runArmA32Program(
            CpuTarget::kArm11, state, memory, 2U);
    assert(completed.status == ArmProgramRunStatus::kStepLimitReached);
    assert(completed.requestedSteps == 2U);
    assert(completed.completedSteps == 2U);
    assert(completed.hasLastStep);
    assert(readArmRegister(state, 0U, value) && value == 17U);
    assert(readArmRegister(state, kArmProgramCounter, value) && value == 16U);

    // An unsupported instruction stops the run without advancing the PC.
    assert(memory.write32(16U, 0xE8000000U));
    const auto stopped = runArmA32Program(
            CpuTarget::kArm11, state, memory, 3U);
    assert(stopped.status == ArmProgramRunStatus::kStoppedOnError);
    assert(stopped.completedSteps == 0U);
    assert(stopped.hasLastStep);
    assert(stopped.lastStep.status ==
           ArmProgramStepStatus::kUnsupportedInstruction);
    assert(readArmRegister(state, kArmProgramCounter, value) && value == 16U);

    // A condition-failed instruction is a completed sequential step.
    std::array<std::uint8_t, 64U> conditionalBytes{};
    ArmMemoryBus conditionalMemory(
            conditionalBytes.data(), conditionalBytes.size());
    ArmCpuState conditionalState{};
    assert(conditionalMemory.write32(8U, 0x00810002U));  // ADD EQ, Z is clear
    assert(conditionalMemory.write32(12U, 0xE0810002U)); // ADD R0, R1, R2
    assert(writeArmRegister(conditionalState, kArmProgramCounter, 8U));
    assert(writeArmRegister(conditionalState, 1U, 7U));
    assert(writeArmRegister(conditionalState, 2U, 5U));

    const auto conditionalRun = runArmA32Program(
            CpuTarget::kArm11, conditionalState, conditionalMemory, 2U);
    assert(conditionalRun.status == ArmProgramRunStatus::kStepLimitReached);
    assert(conditionalRun.completedSteps == 2U);
    assert(conditionalRun.lastStep.status == ArmProgramStepStatus::kExecuted);
    assert(readArmRegister(conditionalState, 0U, value) && value == 12U);
    assert(readArmRegister(
            conditionalState, kArmProgramCounter, value) && value == 16U);

    std::cout << "ARM bounded program runner tests passed\n";
    return 0;
}
