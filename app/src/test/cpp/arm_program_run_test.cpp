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

    // Interworking rejects invalid budgets before touching CPU or memory.
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        for (const std::uint32_t limit : {0U, kArmMaximumProgramSteps + 1U}) {
            const auto registersBefore = state.registers;
            const auto cpsrBefore = state.cpsr;
            const auto bytesBefore = bytes;
            const auto rejected = runArmInterworkingProgram(target, state, memory, limit);
            assert(rejected.status == ArmProgramRunStatus::kInvalidStepLimit);
            assert(rejected.requestedSteps == limit && rejected.completedSteps == 0U);
            assert(!rejected.hasLastStep);
            assert(state.registers == registersBefore && state.cpsr == cpsrBefore);
            assert(bytes == bytesBefore);
        }
    }

    // Thumb-only runner must reject invalid budgets without side effects.
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        for (const std::uint32_t limit : {0U, kArmMaximumProgramSteps + 1U}) {
            const auto registersBefore = state.registers;
            const auto cpsrBefore = state.cpsr;
            const auto bytesBefore = bytes;
            const auto rejected = runArmThumbProgram(target, state, memory, limit);
            assert(rejected.status == ArmProgramRunStatus::kInvalidStepLimit);
            assert(rejected.requestedSteps == limit && rejected.completedSteps == 0U);
            assert(!rejected.hasLastStep);
            assert(state.registers == registersBefore && state.cpsr == cpsrBefore);
            assert(bytes == bytesBefore);
        }
    }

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


    // EQ B is taken when the Zero flag is set; the next step fetches target.
    std::array<std::uint8_t, 64U> conditionalBranchBytes{};
    ArmMemoryBus conditionalBranchMemory(
            conditionalBranchBytes.data(), conditionalBranchBytes.size());
    ArmCpuState conditionalBranchState{};
    assert(conditionalBranchMemory.write32(8U, 0x0A000000U)); // BEQ from 8 to 16
    assert(conditionalBranchMemory.write32(16U, 0xE0810002U)); // ADD at target
    assert(writeArmRegister(conditionalBranchState, kArmProgramCounter, 8U));
    assert(writeArmRegister(conditionalBranchState, 1U, 6U));
    assert(writeArmRegister(conditionalBranchState, 2U, 7U));
    writeArmStatusFlag(conditionalBranchState, ArmStatusFlag::Zero, true);
    const auto takenConditionalBranchRun = runArmA32Program(
            CpuTarget::kArm11, conditionalBranchState,
            conditionalBranchMemory, 2U);
    assert(takenConditionalBranchRun.status == ArmProgramRunStatus::kStepLimitReached);
    assert(takenConditionalBranchRun.completedSteps == 2U);
    assert(takenConditionalBranchRun.lastStep.pcBefore == 16U);
    assert(readArmRegister(conditionalBranchState, 0U, value) && value == 13U);
    assert(readArmRegister(
            conditionalBranchState, kArmProgramCounter, value) && value == 20U);

    // EQ B is skipped when Zero is clear; execution continues sequentially.
    std::array<std::uint8_t, 64U> skippedBranchBytes{};
    ArmMemoryBus skippedBranchMemory(
            skippedBranchBytes.data(), skippedBranchBytes.size());
    ArmCpuState skippedBranchState{};
    assert(skippedBranchMemory.write32(8U, 0x0A000001U)); // BEQ would target 20
    assert(skippedBranchMemory.write32(12U, 0xE0810002U)); // sequential ADD
    assert(writeArmRegister(skippedBranchState, kArmProgramCounter, 8U));
    assert(writeArmRegister(skippedBranchState, 1U, 3U));
    assert(writeArmRegister(skippedBranchState, 2U, 8U));
    writeArmStatusFlag(skippedBranchState, ArmStatusFlag::Zero, false);
    const auto skippedConditionalBranchRun = runArmA32Program(
            CpuTarget::kArm11, skippedBranchState,
            skippedBranchMemory, 2U);
    assert(skippedConditionalBranchRun.status == ArmProgramRunStatus::kStepLimitReached);
    assert(skippedConditionalBranchRun.completedSteps == 2U);
    assert(skippedConditionalBranchRun.lastStep.pcBefore == 12U);
    assert(readArmRegister(skippedBranchState, 0U, value) && value == 11U);
    assert(readArmRegister(
            skippedBranchState, kArmProgramCounter, value) && value == 16U);

    // Register-offset LDR is dispatched through the bounded program runner.
    std::array<std::uint8_t, 128U> registerOffsetBytes{};
    ArmMemoryBus registerOffsetMemory(
            registerOffsetBytes.data(), registerOffsetBytes.size());
    ArmCpuState registerOffsetState{};
    assert(registerOffsetMemory.write32(8U, 0xE7914003U));  // LDR R4, [R1, R3]
    assert(registerOffsetMemory.write32(12U, 0xE0840002U)); // ADD R0, R4, R2
    assert(registerOffsetMemory.write32(40U, 0x13579BDFU));
    assert(writeArmRegister(registerOffsetState, kArmProgramCounter, 8U));
    assert(writeArmRegister(registerOffsetState, 1U, 32U));
    assert(writeArmRegister(registerOffsetState, 2U, 1U));
    assert(writeArmRegister(registerOffsetState, 3U, 8U));
    const auto registerOffsetRun = runArmA32Program(
            CpuTarget::kArm11, registerOffsetState, registerOffsetMemory, 2U);
    assert(registerOffsetRun.status == ArmProgramRunStatus::kStepLimitReached);
    assert(registerOffsetRun.completedSteps == 2U);
    assert(registerOffsetRun.lastStep.pcBefore == 12U);
    assert(readArmRegister(registerOffsetState, 4U, value) &&
           value == 0x13579BDFU);
    assert(readArmRegister(registerOffsetState, 0U, value) &&
           value == 0x13579BE0U);
    assert(readArmRegister(registerOffsetState, kArmProgramCounter, value) &&
           value == 16U);

    // A later fetch failure preserves completed steps and the failing PC.
    std::array<std::uint8_t, 16U> boundaryBytes{};
    ArmMemoryBus boundaryMemory(boundaryBytes.data(), boundaryBytes.size());
    ArmCpuState boundaryState{};
    assert(boundaryMemory.write32(12U, 0xE0810002U)); // ADD R0, R1, R2
    assert(writeArmRegister(boundaryState, kArmProgramCounter, 12U));
    assert(writeArmRegister(boundaryState, 1U, 4U));
    assert(writeArmRegister(boundaryState, 2U, 5U));
    const auto boundaryRun = runArmA32Program(
            CpuTarget::kArm11, boundaryState, boundaryMemory, 2U);
    assert(boundaryRun.status == ArmProgramRunStatus::kStoppedOnError);
    assert(boundaryRun.completedSteps == 1U && boundaryRun.hasLastStep);
    assert(readArmRegister(boundaryState, 0U, value) && value == 9U);
    assert(readArmRegister(boundaryState, kArmProgramCounter, value) && value == 16U);

    // Thumb execution also stops at the end of the mapped memory.
    std::array<std::uint8_t, 16U> thumbBoundaryBytes{};
    ArmMemoryBus thumbBoundaryMemory(thumbBoundaryBytes.data(), thumbBoundaryBytes.size());
    ArmCpuState thumbBoundaryState{};
    assert(thumbBoundaryMemory.write16(14U, 0x2007U)); // MOVS R0, #7
    assert(writeArmRegister(thumbBoundaryState, kArmProgramCounter, 14U));
    thumbBoundaryState.cpsr |= 0x20U;
    const auto thumbBoundaryRun = runArmThumbProgram(
            CpuTarget::kArm11, thumbBoundaryState, thumbBoundaryMemory, 2U);
    assert(thumbBoundaryRun.status == ArmProgramRunStatus::kStoppedOnError);
    assert(thumbBoundaryRun.completedSteps == 1U && thumbBoundaryRun.hasLastStep);
    assert(thumbBoundaryRun.lastStep == ArmProgramStepStatus::kFetchOutOfRange);
    assert(readArmRegister(thumbBoundaryState, 0U, value) && value == 7U);
    assert(readArmRegister(thumbBoundaryState, kArmProgramCounter, value) && value == 16U);

    // BX switches from Thumb to A32; the next step must use A32 decoding.
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        std::array<std::uint8_t, 64U> bxBytes{};
        ArmMemoryBus bxMemory(bxBytes.data(), bxBytes.size());
        ArmCpuState bxState{};
        assert(bxMemory.write16(8U, 0x4700U)); // BX R0
        assert(bxMemory.write32(16U, 0xE0812003U)); // ADD R2, R1, R3
        assert(writeArmRegister(bxState, kArmProgramCounter, 8U));
        assert(writeArmRegister(bxState, 0U, 16U));
        assert(writeArmRegister(bxState, 1U, 7U));
        assert(writeArmRegister(bxState, 3U, 6U));
        bxState.cpsr |= 0x20U;
        const auto bxRun = runArmInterworkingProgram(target, bxState, bxMemory, 2U);
        assert(bxRun.status == ArmProgramRunStatus::kStepLimitReached);
        assert(bxRun.completedSteps == 2U && bxRun.hasLastStep);
        assert((bxState.cpsr & 0x20U) == 0U);
        assert(readArmRegister(bxState, 2U, value) && value == 13U);
        assert(readArmRegister(bxState, kArmProgramCounter, value) && value == 20U);
    }

    // BX from A32 enters Thumb; the runner must fetch the next halfword, not a word.
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        std::array<std::uint8_t, 64U> armToThumbBytes{};
        ArmMemoryBus armToThumbMemory(armToThumbBytes.data(), armToThumbBytes.size());
        ArmCpuState armToThumbState{};
        assert(armToThumbMemory.write32(8U, 0xE12FFF10U)); // BX R0
        assert(armToThumbMemory.write16(20U, 0x2409U));     // MOVS R4, #9
        assert(writeArmRegister(armToThumbState, kArmProgramCounter, 8U));
        assert(writeArmRegister(armToThumbState, 0U, 21U)); // Thumb target
        const auto armToThumbRun = runArmInterworkingProgram(
                target, armToThumbState, armToThumbMemory, 2U);
        assert(armToThumbRun.status == ArmProgramRunStatus::kStepLimitReached);
        assert(armToThumbRun.completedSteps == 2U && armToThumbRun.hasLastStep);
        assert(readArmInstructionSetState(armToThumbState) == ArmInstructionSetState::kThumb);
        assert(armToThumbState.registers[4] == 9U);
        assert(readArmRegister(armToThumbState, kArmProgramCounter, value) && value == 22U);
    }

    std::cout << "ARM bounded program runner tests passed\n";
    return 0;
}
