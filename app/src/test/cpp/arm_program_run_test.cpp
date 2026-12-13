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

    // B updates PC; the next bounded step fetches at the branch target.
    std::array<std::uint8_t, 64U> branchBytes{};
    ArmMemoryBus branchMemory(branchBytes.data(), branchBytes.size());
    ArmCpuState branchState{};
    assert(branchMemory.write32(8U, 0xEA000000U));  // B from 8 to 16
    assert(branchMemory.write32(16U, 0xE0810002U)); // ADD R0, R1, R2
    assert(writeArmRegister(branchState, kArmProgramCounter, 8U));
    assert(writeArmRegister(branchState, 1U, 4U));
    assert(writeArmRegister(branchState, 2U, 6U));
    const auto branchRun = runArmA32Program(CpuTarget::kArm11, branchState, branchMemory, 2U);
    assert(branchRun.status == ArmProgramRunStatus::kStepLimitReached);
    assert(branchRun.completedSteps == 2U);
    assert(branchRun.lastStep.pcBefore == 16U);
    assert(readArmRegister(branchState, 0U, value) && value == 10U);
    assert(readArmRegister(branchState, kArmProgramCounter, value) && value == 20U);

    // BL writes the return address to LR and continues at its target.
    std::array<std::uint8_t, 64U> linkBytes{};
    ArmMemoryBus linkMemory(linkBytes.data(), linkBytes.size());
    ArmCpuState linkState{};
    assert(linkMemory.write32(8U, 0xEB000000U));
    assert(linkMemory.write32(16U, 0xE0810002U));
    assert(writeArmRegister(linkState, kArmProgramCounter, 8U));
    assert(writeArmRegister(linkState, 1U, 2U));
    assert(writeArmRegister(linkState, 2U, 3U));
    const auto linkRun = runArmA32Program(CpuTarget::kArm11, linkState, linkMemory, 2U);
    assert(linkRun.status == ArmProgramRunStatus::kStepLimitReached);
    assert(linkRun.completedSteps == 2U);
    assert(readArmRegister(linkState, 14U, value) && value == 12U);
    assert(readArmRegister(linkState, 0U, value) && value == 5U);

    // A branch-to-self remains bounded by the requested number of steps.
    std::array<std::uint8_t, 32U> loopBytes{};
    ArmMemoryBus loopMemory(loopBytes.data(), loopBytes.size());
    ArmCpuState loopState{};
    assert(loopMemory.write32(8U, 0xEAFFFFFEU));
    assert(writeArmRegister(loopState, kArmProgramCounter, 8U));
    const auto loopRun = runArmA32Program(CpuTarget::kArm11, loopState, loopMemory, 4U);
    assert(loopRun.status == ArmProgramRunStatus::kStepLimitReached);
    assert(loopRun.completedSteps == 4U);
    assert(readArmRegister(loopState, kArmProgramCounter, value) && value == 8U);

    // A backward B returns to an earlier instruction, which the next
    // bounded step must fetch using the updated PC.
    std::array<std::uint8_t, 64U> backwardBytes{};
    ArmMemoryBus backwardMemory(backwardBytes.data(), backwardBytes.size());
    ArmCpuState backwardState{};
    assert(backwardMemory.write32(8U, 0xE0810002U)); // ADD R0, R1, R2
    assert(backwardMemory.write32(12U, 0xEAFFFFFDU)); // B from 12 back to 8
    assert(writeArmRegister(backwardState, kArmProgramCounter, 12U));
    assert(writeArmRegister(backwardState, 1U, 9U));
    assert(writeArmRegister(backwardState, 2U, 4U));
    const auto backwardRun = runArmA32Program(
            CpuTarget::kArm11, backwardState, backwardMemory, 2U);
    assert(backwardRun.status == ArmProgramRunStatus::kStepLimitReached);
    assert(backwardRun.completedSteps == 2U);
    assert(backwardRun.lastStep.pcBefore == 8U);
    assert(readArmRegister(backwardState, 0U, value) && value == 13U);
    assert(readArmRegister(backwardState, kArmProgramCounter, value) && value == 12U);

    std::cout << "ARM bounded program runner tests passed\n";
    return 0;
}
