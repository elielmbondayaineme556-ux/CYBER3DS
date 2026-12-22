#include "arm_branch.h"
#include "arm_mixed_program_run.h"
#include "arm_memory_transfer.h"
#include "arm_raw_program_loader.h"
#include "arm_session.h"
#include "arm_unified_step.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>

int main() {
    using namespace cyber3ds;

    std::uint32_t value = 0U;

    // A32 branch target arithmetic must accept the highest aligned address
    // and reject a positive overflow without changing CPU state.
    ArmCpuState upperValidBranchState{};
    assert(writeArmRegister(upperValidBranchState, 0U, 0x12345678U));
    const auto upperValidRegistersBefore = upperValidBranchState.registers;
    const auto upperValidCpsrBefore = upperValidBranchState.cpsr;
    const auto upperValidBranch = executeArmA32Branch(
            0xFFFFFFF0U, 0xEA000001U, CpuTarget::kArm11,
            upperValidBranchState); // B +1 -> 0xFFFFFFFC
    assert(upperValidBranch.status == ArmBranchStatus::kExecuted);
    assert(upperValidBranch.targetAddress == 0xFFFFFFFCU);
    assert(upperValidBranchState.registers == upperValidRegistersBefore);
    assert(upperValidBranchState.cpsr == upperValidCpsrBefore);

    ArmCpuState upperOverflowBranchState{};
    assert(writeArmRegister(upperOverflowBranchState, 14U, 0x87654321U));
    const auto upperOverflowRegistersBefore = upperOverflowBranchState.registers;
    const auto upperOverflowCpsrBefore = upperOverflowBranchState.cpsr;
    const auto upperOverflowBranch = executeArmA32Branch(
            0xFFFFFFF8U, 0xEA7FFFFFU, CpuTarget::kArm11,
            upperOverflowBranchState); // Largest positive B displacement
    assert(upperOverflowBranch.status == ArmBranchStatus::kAddressOutOfRange);
    assert(upperOverflowBranch.targetAddress == 0U);
    assert(upperOverflowBranchState.registers == upperOverflowRegistersBefore);
    assert(upperOverflowBranchState.cpsr == upperOverflowCpsrBefore);

    // BL must not write LR when its destination address is out of range.
    ArmCpuState upperOverflowLinkState{};
    assert(writeArmRegister(upperOverflowLinkState, 14U, 0x13579BDFU));
    const auto upperOverflowLinkRegistersBefore = upperOverflowLinkState.registers;
    const auto upperOverflowLinkCpsrBefore = upperOverflowLinkState.cpsr;
    const auto upperOverflowLink = executeArmA32Branch(
            0xFFFFFFF8U, 0xEB7FFFFFU, CpuTarget::kArm11,
            upperOverflowLinkState); // BL with overflowing target
    assert(upperOverflowLink.status == ArmBranchStatus::kAddressOutOfRange);
    assert(upperOverflowLinkState.registers == upperOverflowLinkRegistersBefore);
    assert(upperOverflowLinkState.cpsr == upperOverflowLinkCpsrBefore);

    // A BL at the final aligned A32 instruction address has a valid
    // backward target here, but its return address (instruction + 4)
    // cannot be represented. Reject it without changing LR or other state.
    ArmCpuState linkAddressOverflowState{};
    assert(writeArmRegister(linkAddressOverflowState, 14U, 0x2468ACE0U));
    const auto linkAddressOverflowRegistersBefore =
            linkAddressOverflowState.registers;
    const auto linkAddressOverflowCpsrBefore = linkAddressOverflowState.cpsr;
    const auto linkAddressOverflow = executeArmA32Branch(
            0xFFFFFFFCU, 0xEBFFFFFEU, CpuTarget::kArm11,
            linkAddressOverflowState); // BL -2 -> 0xFFFFFFFC
    assert(linkAddressOverflow.status == ArmBranchStatus::kLinkAddressOutOfRange);
    assert(linkAddressOverflow.targetAddress == 0U);
    assert(linkAddressOverflowState.registers == linkAddressOverflowRegistersBefore);
    assert(linkAddressOverflowState.cpsr == linkAddressOverflowCpsrBefore);

    // A condition-failed BL must not update LR or any other CPU state.
    ArmCpuState failedLinkConditionState{};
    assert(writeArmRegister(failedLinkConditionState, 14U, 0x10293847U));
    const auto failedLinkRegistersBefore = failedLinkConditionState.registers;
    const auto failedLinkCpsrBefore = failedLinkConditionState.cpsr;
    const auto failedLinkCondition = executeArmA32Branch(
            0U, 0x0B000000U, CpuTarget::kArm11,
            failedLinkConditionState); // BLEQ +0, Z is clear
    assert(failedLinkCondition.status == ArmBranchStatus::kConditionFailed);
    assert(failedLinkConditionState.registers == failedLinkRegistersBefore);
    assert(failedLinkConditionState.cpsr == failedLinkCpsrBefore);

    // The reserved A32 condition value 0xF is rejected without side effects.
    ArmCpuState invalidBranchConditionState{};
    assert(writeArmRegister(invalidBranchConditionState, 14U, 0x56473829U));
    const auto invalidConditionRegistersBefore =
            invalidBranchConditionState.registers;
    const auto invalidConditionCpsrBefore = invalidBranchConditionState.cpsr;
    const auto invalidBranchCondition = executeArmA32Branch(
            0U, 0xFA000000U, CpuTarget::kArm11,
            invalidBranchConditionState);
    assert(invalidBranchCondition.status == ArmBranchStatus::kInvalidCondition);
    assert(invalidConditionRegistersBefore == invalidBranchConditionState.registers);
    assert(invalidConditionCpsrBefore == invalidBranchConditionState.cpsr);

    // Unknown CPU targets are rejected before a branch can modify CPU state.
    ArmCpuState unsupportedBranchTargetState{};
    assert(writeArmRegister(unsupportedBranchTargetState, 14U, 0xA1B2C3D4U));
    const auto unsupportedTargetRegistersBefore =
            unsupportedBranchTargetState.registers;
    const auto unsupportedTargetCpsrBefore = unsupportedBranchTargetState.cpsr;
    const auto unsupportedBranchTarget = executeArmA32Branch(
            0U, 0xEB000000U, CpuTarget::kUnknown,
            unsupportedBranchTargetState);
    assert(unsupportedBranchTarget.status == ArmBranchStatus::kUnsupportedTarget);
    assert(unsupportedBranchTargetState.registers == unsupportedTargetRegistersBefore);
    assert(unsupportedBranchTargetState.cpsr == unsupportedTargetCpsrBefore);

    // BX through a general register must align the target and select the
    // instruction set from bit zero, without altering unrelated registers.
    ArmCpuState bxThumbState{};
    assert(writeArmRegister(bxThumbState, kArmProgramCounter, 0x10U));
    assert(writeArmRegister(bxThumbState, 2U, 0x21U));
    assert(writeArmRegister(bxThumbState, 0U, 0xABCDEF01U));
    const auto bxThumbRegistersBefore = bxThumbState.registers;
    const auto bxThumb = executeArmA32BranchExchange(0xE12FFF12U, bxThumbState);
    assert(bxThumb.status == ArmBranchStatus::kExecuted);
    assert(bxThumb.targetAddress == 0x20U);
    assert(readArmRegister(bxThumbState, kArmProgramCounter, value) && value == 0x20U);
    assert(readArmInstructionSetState(bxThumbState) == ArmInstructionSetState::kThumb);
    assert(bxThumbState.registers[0U] == bxThumbRegistersBefore[0U]);

    ArmCpuState bxA32State{};
    assert(writeArmRegister(bxA32State, kArmProgramCounter, 0x10U));
    assert(writeArmRegister(bxA32State, 3U, 0x32U));
    const auto bxA32 = executeArmA32BranchExchange(0xE12FFF13U, bxA32State);
    assert(bxA32.status == ArmBranchStatus::kExecuted);
    assert(bxA32.targetAddress == 0x30U);
    assert(readArmRegister(bxA32State, kArmProgramCounter, value) && value == 0x30U);
    assert(readArmInstructionSetState(bxA32State) == ArmInstructionSetState::kA32);

    // A failed conditional BX and the reserved condition encoding must leave
    // both the program counter and instruction-set state untouched.
    ArmCpuState failedBxState{};
    assert(writeArmRegister(failedBxState, kArmProgramCounter, 0x10U));
    assert(writeArmRegister(failedBxState, 2U, 0x21U));
    const auto failedBxRegistersBefore = failedBxState.registers;
    const auto failedBxCpsrBefore = failedBxState.cpsr;
    const auto failedBx = executeArmA32BranchExchange(0x012FFF12U, failedBxState);
    assert(failedBx.status == ArmBranchStatus::kConditionFailed);
    assert(failedBxState.registers == failedBxRegistersBefore);
    assert(failedBxState.cpsr == failedBxCpsrBefore);

    ArmCpuState invalidBxState{};
    assert(writeArmRegister(invalidBxState, kArmProgramCounter, 0x10U));
    assert(writeArmRegister(invalidBxState, 2U, 0x21U));
    const auto invalidBxRegistersBefore = invalidBxState.registers;
    const auto invalidBxCpsrBefore = invalidBxState.cpsr;
    const auto invalidBx = executeArmA32BranchExchange(0xF12FFF12U, invalidBxState);
    assert(invalidBx.status == ArmBranchStatus::kInvalidCondition);
    assert(invalidBxState.registers == invalidBxRegistersBefore);
    assert(invalidBxState.cpsr == invalidBxCpsrBefore);

    // BX PC uses the A32 pipeline value (PC + 8); reject overflow atomically.
    ArmCpuState bxPcOverflowState{};
    assert(writeArmRegister(bxPcOverflowState, kArmProgramCounter, 0xFFFFFFF8U));
    const auto bxPcOverflowRegistersBefore = bxPcOverflowState.registers;
    const auto bxPcOverflowCpsrBefore = bxPcOverflowState.cpsr;
    const auto bxPcOverflow = executeArmA32BranchExchange(0xE12FFF1FU, bxPcOverflowState);
    assert(bxPcOverflow.status == ArmBranchStatus::kAddressOutOfRange);
    assert(bxPcOverflowState.registers == bxPcOverflowRegistersBefore);
    assert(bxPcOverflowState.cpsr == bxPcOverflowCpsrBefore);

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

    // A32 B with a zero displacement branches to the architectural PC
    // value (current instruction address + 8), not merely current PC + 4.
    std::array<std::uint8_t, 16U> branchBytes{};
    ArmMemoryBus branchMemory(branchBytes.data(), branchBytes.size());
    assert(branchMemory.write32(0U, 0xEA000000U)); // B +0
    ArmCpuState branchState{};
    assert(writeArmRegister(branchState, kArmProgramCounter, 0U));
    const auto branch = executeArmA32ProgramStep(
            CpuTarget::kArm11, branchState, branchMemory);
    assert(branch.status == ArmProgramStepStatus::kExecuted);
    assert(branch.pcBefore == 0U && branch.pcAfter == 8U);
    assert(readArmRegister(branchState, kArmProgramCounter, value) && value == 8U);
    assert(readArmInstructionSetState(branchState) == ArmInstructionSetState::kA32);

    // A negative A32 branch displacement must sign-extend the 24-bit
    // immediate and branch relative to the architectural PC (address + 8).
    std::array<std::uint8_t, 16U> backwardBranchBytes{};
    ArmMemoryBus backwardBranchMemory(
            backwardBranchBytes.data(), backwardBranchBytes.size());
    assert(backwardBranchMemory.write32(8U, 0xEAFFFFFDU)); // B -3 words
    ArmCpuState backwardBranchState{};
    assert(writeArmRegister(backwardBranchState, kArmProgramCounter, 8U));
    const auto backwardBranch = executeArmA32ProgramStep(
            CpuTarget::kArm11, backwardBranchState, backwardBranchMemory);
    assert(backwardBranch.status == ArmProgramStepStatus::kExecuted);
    assert(backwardBranch.pcBefore == 8U && backwardBranch.pcAfter == 4U);
    assert(readArmRegister(backwardBranchState, kArmProgramCounter, value) &&
            value == 4U);
    assert(readArmInstructionSetState(backwardBranchState) ==
            ArmInstructionSetState::kA32);

    // A branch whose signed target falls below address zero must be
    // rejected without changing the architectural PC or instruction state.
    std::array<std::uint8_t, 8U> underflowBranchBytes{};
    ArmMemoryBus underflowBranchMemory(
            underflowBranchBytes.data(), underflowBranchBytes.size());
    assert(underflowBranchMemory.write32(0U, 0xEAFFFFFDU)); // B -3 words
    ArmCpuState underflowBranchState{};
    assert(writeArmRegister(underflowBranchState, kArmProgramCounter, 0U));
    const auto underflowBranchRegistersBefore = underflowBranchState.registers;
    const auto underflowBranchCpsrBefore = underflowBranchState.cpsr;
    const auto underflowBranch = executeArmA32ProgramStep(
            CpuTarget::kArm11, underflowBranchState, underflowBranchMemory);
    assert(underflowBranch.status == ArmProgramStepStatus::kUnsupportedInstruction);
    assert(underflowBranch.pcBefore == 0U && underflowBranch.pcAfter == 0U);
    assert(underflowBranchState.registers == underflowBranchRegistersBefore);
    assert(underflowBranchState.cpsr == underflowBranchCpsrBefore);

    // BX PC reads the architectural A32 PC value (instruction address + 8).
    // The aligned target remains in A32 state because that value is word-aligned.
    std::array<std::uint8_t, 16U> bxPcBytes{};
    ArmMemoryBus bxPcMemory(bxPcBytes.data(), bxPcBytes.size());
    assert(bxPcMemory.write32(0U, 0xE12FFF1FU)); // BX PC
    ArmCpuState bxPcState{};
    assert(writeArmRegister(bxPcState, kArmProgramCounter, 0U));
    const auto bxPc = executeArmA32ProgramStep(
            CpuTarget::kArm11, bxPcState, bxPcMemory);
    assert(bxPc.status == ArmProgramStepStatus::kExecuted);
    assert(bxPc.pcBefore == 0U && bxPc.pcAfter == 8U);
    assert(readArmRegister(bxPcState, kArmProgramCounter, value) && value == 8U);
    assert(readArmInstructionSetState(bxPcState) == ArmInstructionSetState::kA32);

    // A condition-failed A32 branch must not branch or alter condition flags;
    // it advances by one A32 instruction instead.
    std::array<std::uint8_t, 16U> failedBranchBytes{};
    ArmMemoryBus failedBranchMemory(
            failedBranchBytes.data(), failedBranchBytes.size());
    assert(failedBranchMemory.write32(0U, 0x0A000000U)); // BEQ +0
    ArmCpuState failedBranchState{};
    assert(writeArmRegister(failedBranchState, kArmProgramCounter, 0U));
    const auto failedBranch = executeArmA32ProgramStep(
            CpuTarget::kArm11, failedBranchState, failedBranchMemory);
    assert(failedBranch.status == ArmProgramStepStatus::kConditionFailed);
    assert(failedBranch.pcBefore == 0U && failedBranch.pcAfter == 4U);
    assert(readArmRegister(failedBranchState, kArmProgramCounter, value) &&
            value == 4U);
    assert(!readArmStatusFlag(failedBranchState, ArmStatusFlag::Zero));
    assert(readArmInstructionSetState(failedBranchState) ==
            ArmInstructionSetState::kA32);

    // PC destinations are outside the current bounded data-processing and
    // single-transfer subsets. They must stop safely without partial changes.
    std::array<std::uint8_t, 16U> movPcBytes{};
    ArmMemoryBus movPcMemory(movPcBytes.data(), movPcBytes.size());
    assert(movPcMemory.write32(0U, 0xE1A0F000U)); // MOV PC, R0
    ArmCpuState movPcState{};
    assert(writeArmRegister(movPcState, kArmProgramCounter, 0U));
    assert(writeArmRegister(movPcState, 0U, 0x00000020U));
    const auto movPcRegistersBefore = movPcState.registers;
    const auto movPcCpsrBefore = movPcState.cpsr;
    const auto movPc = executeArmA32ProgramStep(
            CpuTarget::kArm11, movPcState, movPcMemory);
    assert(movPc.status == ArmProgramStepStatus::kUnsupportedInstruction);
    assert(movPc.pcBefore == 0U && movPc.pcAfter == 0U);
    assert(movPcState.registers == movPcRegistersBefore);
    assert(movPcState.cpsr == movPcCpsrBefore);

    std::array<std::uint8_t, 16U> ldrPcBytes{};
    ArmMemoryBus ldrPcMemory(ldrPcBytes.data(), ldrPcBytes.size());
    assert(ldrPcMemory.write32(0U, 0xE591F000U)); // LDR PC, [R1]
    assert(ldrPcMemory.write32(8U, 0x00000020U));
    ArmCpuState ldrPcState{};
    assert(writeArmRegister(ldrPcState, kArmProgramCounter, 0U));
    assert(writeArmRegister(ldrPcState, 1U, 8U));
    const auto ldrPcRegistersBefore = ldrPcState.registers;
    const auto ldrPcCpsrBefore = ldrPcState.cpsr;
    const auto ldrPc = executeArmA32ProgramStep(
            CpuTarget::kArm11, ldrPcState, ldrPcMemory);
    assert(ldrPc.status == ArmProgramStepStatus::kUnsupportedInstruction);
    assert(ldrPc.pcBefore == 0U && ldrPc.pcAfter == 0U);
    assert(ldrPcState.registers == ldrPcRegistersBefore);
    assert(ldrPcState.cpsr == ldrPcCpsrBefore);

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

    // Execute instructions from a separate read-only bank, with writable
    // data in the primary bank. Load code before mapping it read-only.
    std::array<std::uint8_t, 16U> dataBank{}, codeBank{};
    ArmMemoryBus codeLoader(codeBank.data(), codeBank.size());
    assert(codeLoader.write32(0U, 0xE0810002U)); // ADD R0, R1, R2
    ArmMemoryBus mapped(dataBank.data(), dataBank.size());
    constexpr std::uint32_t codeBase = 0x2000U;
    assert(mapped.mapBank(codeBank.data(), codeBank.size(), codeBase, false));
    assert(!mapped.write32(codeBase, 0U));
    assert(mapped.write32(0U, 0x12345678U));
    ArmCpuState mappedState{};
    assert(writeArmRegister(mappedState, kArmProgramCounter, codeBase));
    assert(writeArmRegister(mappedState, 1U, 12U));
    assert(writeArmRegister(mappedState, 2U, 30U));
    const auto mappedResult = runArmMixedProgram(
            CpuTarget::kArm11, mappedState, mapped, 1U);
    assert(mappedResult.status == ArmMixedProgramRunStatus::kStepLimitReached);
    assert(mappedResult.completedSteps == 1U);
    assert(readArmRegister(mappedState, 0U, value) && value == 42U);
    assert(readArmRegister(mappedState, kArmProgramCounter, value) &&
           value == codeBase + 4U);
    assert(mapped.read32(0U, value) && value == 0x12345678U);

    // A fetch outside mapped code must stop without advancing the PC.
    ArmCpuState unmappedState{};
    assert(writeArmRegister(unmappedState, kArmProgramCounter, 0x3000U));
    const auto unmapped = runArmMixedProgram(
            CpuTarget::kArm11, unmappedState, mapped, 1U);
    assert(unmapped.status == ArmMixedProgramRunStatus::kStoppedOnError);
    assert(unmapped.completedSteps == 0U);
    assert(readArmRegister(unmappedState, kArmProgramCounter, value) &&
           value == 0x3000U);

    // A second guest bank cannot alias the primary host RAM, even if
    // the guest address ranges themselves do not overlap.
    std::array<std::uint8_t, 16U> aliasStorage{};
    ArmMemoryBus aliasBus(aliasStorage.data(), aliasStorage.size());
    assert(!aliasBus.mapBank(aliasStorage.data() + 8U, 4U, 0x4000U, false));
    assert(!aliasBus.mapBank(aliasStorage.data(), 4U, 0x4000U, false));
    std::array<std::uint8_t, 4U> independentBank{};
    assert(aliasBus.mapBank(independentBank.data(), independentBank.size(),
            0x4000U, false));
    assert(!aliasBus.mapBank(independentBank.data(), independentBank.size(),
            0x5000U, false));

    // Guest address overlap is rejected, and a failed mapping leaves the
    // existing valid bank usable.
    ArmMemoryBus overlapBus(dataBank.data(), dataBank.size(), nullptr, 0U,
            0x2000U);
    assert(!overlapBus.mapBank(independentBank.data(), 4U, 0x200CU, false));
    assert(overlapBus.mapBank(independentBank.data(), 4U, 0x3000U, false));
    std::uint8_t byteValue = 0U;
    assert(overlapBus.read8(0x3000U, byteValue));

    // Load a raw A32 program, map it read-only, and execute it.
    const std::array<std::uint8_t, 4U> program{{0x02U, 0x00U, 0x81U, 0xE0U}};
    std::array<std::uint8_t, 16U> code{}, data{};
    ArmCpuState loaded{};
    assert(loadArmRawProgram(program.data(), program.size(), code.data(),
            code.size(), 0x2000U, 0x2000U, ArmInstructionSetState::kA32,
            loaded) == ArmRawLoadStatus::kLoaded);
    ArmMemoryBus loadedMemory(data.data(), data.size());
    assert(loadedMemory.mapBank(code.data(), code.size(), 0x2000U, false));
    assert(writeArmRegister(loaded, 1U, 20U));
    assert(writeArmRegister(loaded, 2U, 22U));
    const auto loadedResult = runArmMixedProgram(CpuTarget::kArm11,
            loaded, loadedMemory, 1U);
    assert(loadedResult.completedSteps == 1U);
    assert(readArmRegister(loaded, 0U, value) && value == 42U);
    const auto saved = loaded;
    const auto savedCode = code;
    assert(loadArmRawProgram(program.data(), program.size(), code.data(),
            code.size(), 0x2000U, 0x2002U, ArmInstructionSetState::kA32,
            loaded) == ArmRawLoadStatus::kInvalidAddress);
    assert(loaded.registers == saved.registers && loaded.cpsr == saved.cpsr);
    assert(code == savedCode);
    assert(loadArmRawProgram(program.data(), program.size(), code.data(),
            2U, 0x2000U, 0x2000U, ArmInstructionSetState::kA32,
            loaded) == ArmRawLoadStatus::kInvalidSize);

    // Thumb entry is halfword aligned, and CPSR.T is initialized.
    const std::array<std::uint8_t, 2U> thumbProgram{{0x07U, 0x20U}};
    std::array<std::uint8_t, 8U> thumbCode{}, thumbData{};
    ArmCpuState thumbState{};
    assert(loadArmRawProgram(thumbProgram.data(), thumbProgram.size(),
            thumbCode.data(), thumbCode.size(), 0x4000U, 0x4000U,
            ArmInstructionSetState::kThumb, thumbState) == ArmRawLoadStatus::kLoaded);
    ArmMemoryBus thumbMemory(thumbData.data(), thumbData.size());
    assert(thumbMemory.mapBank(thumbCode.data(), thumbCode.size(), 0x4000U, false));
    const auto thumbResult = runArmMixedProgram(CpuTarget::kArm11,
            thumbState, thumbMemory, 1U);
    assert(thumbResult.completedSteps == 1U);
    assert(readArmRegister(thumbState, 0U, value) && value == 7U);
    assert(readArmRegister(thumbState, kArmProgramCounter, value) && value == 0x4002U);
    assert(readArmInstructionSetState(thumbState) == ArmInstructionSetState::kThumb);

    // Integrated session: validate mapping before changing code or CPU.
    std::array<std::uint8_t, 16U> sessionCode{}, sessionRam{};
    ArmMemoryBus sessionBus(sessionRam.data(), sessionRam.size());
    ArmCpuState sessionState{};
    assert(prepareArmSession(program.data(), program.size(), sessionCode.data(),
            sessionCode.size(), 0U, 0U, ArmInstructionSetState::kA32,
            sessionRam.data(), sessionRam.size(), 0U, sessionBus, sessionState)
            == ArmSessionStatus::kInvalidMemoryMap);
    assert(sessionCode[0] == 0U);
    assert(prepareArmSession(program.data(), program.size(), sessionCode.data(),
            sessionCode.size(), 0x2000U, 0x2000U, ArmInstructionSetState::kA32,
            sessionRam.data(), sessionRam.size(), 0U, sessionBus, sessionState)
            == ArmSessionStatus::kReady);
    assert(!sessionBus.write32(0x2000U, 0U));
    std::uint32_t mappedWord = 0U;
    assert(sessionBus.read32(0x2000U, mappedWord));
    assert(!sessionBus.read32(0x2004U, mappedWord));
    std::uint16_t mappedHalf = 0U;
    assert(!sessionBus.read16(0x2003U, mappedHalf));
    assert(writeArmRegister(sessionState, 1U, 3U));
    assert(writeArmRegister(sessionState, 2U, 4U));
    const auto sessionResult = runArmSession(CpuTarget::kArm11,
            sessionState, sessionBus, 1U);
    assert(sessionResult.completedSteps == 1U);
    assert(readArmRegister(sessionState, 0U, value) && value == 7U);

    // A session can resume at its current PC; invalid budgets do not advance it.
    const auto beforeResume = sessionState;
    const auto invalidSession = runArmSession(CpuTarget::kArm11,
            sessionState, sessionBus, 0U);
    assert(invalidSession.status == ArmMixedProgramRunStatus::kInvalidStepLimit);
    assert(sessionState.registers == beforeResume.registers);
    assert(sessionState.cpsr == beforeResume.cpsr);
    // A separate two-instruction program verifies deterministic resumption.
    const std::array<std::uint8_t, 8U> sequence{{
        0x02U, 0x00U, 0x81U, 0xE0U, // ADD R0, R1, R2
        0x02U, 0x00U, 0x80U, 0xE0U  // ADD R0, R0, R2
    }};
    std::array<std::uint8_t, 8U> sequenceCode{}, sequenceRam{};
    ArmMemoryBus sequenceBus(sequenceRam.data(), sequenceRam.size());
    ArmCpuState sequenceState{};
    assert(prepareArmSession(sequence.data(), sequence.size(), sequenceCode.data(),
            sequenceCode.size(), 0x2000U, 0x2000U, ArmInstructionSetState::kA32,
            sequenceRam.data(), sequenceRam.size(), 0U, sequenceBus, sequenceState)
            == ArmSessionStatus::kReady);
    assert(writeArmRegister(sequenceState, 1U, 3U));
    assert(writeArmRegister(sequenceState, 2U, 4U));
    const auto first = runArmSession(CpuTarget::kArm11, sequenceState, sequenceBus, 1U);
    assert(first.status == ArmMixedProgramRunStatus::kStepLimitReached);
    assert(readArmRegister(sequenceState, 0U, value) && value == 7U);
    assert(readArmRegister(sequenceState, kArmProgramCounter, value) && value == 0x2004U);
    const auto resumed = runArmSession(CpuTarget::kArm11, sequenceState, sequenceBus, 1U);
    assert(resumed.status == ArmMixedProgramRunStatus::kStepLimitReached);
    assert(readArmRegister(sequenceState, 0U, value) && value == 11U);
    assert(readArmRegister(sequenceState, kArmProgramCounter, value) && value == 0x2008U);
    const auto end = runArmSession(CpuTarget::kArm11, sequenceState, sequenceBus, 1U);
    assert(end.status == ArmMixedProgramRunStatus::kStoppedOnError);
    assert(end.completedSteps == 0U);
    assert(readArmRegister(sequenceState, kArmProgramCounter, value) && value == 0x2008U);

    // A Thumb fetch failure after a successful step reports the failing PC,
    // not the previous instruction's starting address.
    std::array<std::uint8_t, 4U> failureCode{{0x07U, 0x20U, 0x00U, 0xDEU}};
    std::array<std::uint8_t, 8U> failureRam{};
    ArmMemoryBus failureBus(failureRam.data(), failureRam.size());
    assert(failureBus.mapBank(failureCode.data(), failureCode.size(), 0x5000U, false));
    ArmCpuState failureState{};
    writeArmInstructionSetState(failureState, ArmInstructionSetState::kThumb);
    assert(writeArmRegister(failureState, kArmProgramCounter, 0x5000U));
    const auto failure = runArmSession(CpuTarget::kArm11, failureState, failureBus, 2U);
    assert(failure.status == ArmMixedProgramRunStatus::kStoppedOnError);
    assert(failure.completedSteps == 1U && failure.hasLastStep);
    assert(failure.pcBefore == 0x5002U && failure.pcAfter == 0x5002U);
    assert(readArmRegister(failureState, kArmProgramCounter, value) && value == 0x5002U);

    // Guest-disjoint banks must also use non-overlapping host storage.
    std::array<std::uint8_t, 32U> aliasedStorage{};
    ArmMemoryBus separateAliasBus(aliasedStorage.data(), 16U);
    assert(!separateAliasBus.mapBank(aliasedStorage.data() + 8U, 8U,
            0x7000U, false));
    assert(separateAliasBus.mapBank(aliasedStorage.data() + 16U, 8U,
            0x7000U, false));

    // A primary bank near the top of the guest address space is truncated.
    std::array<std::uint8_t, 8U> topBytes{};
    ArmMemoryBus topBus(topBytes.data(), topBytes.size(), nullptr, 0U, 0xFFFFFFFCU);
    assert(topBus.sizeBytes() == 4U);
    assert(topBus.write32(0xFFFFFFFCU, 0x12345678U));
    assert(!topBus.write32(0xFFFFFFFDU, 0U));
    assert(topBus.read32(0xFFFFFFFCU, value) && value == 0x12345678U);
    assert(topBytes[4] == 0U);

    // Reject overlapping host buffers before modifying code, bus or CPU.
    std::array<std::uint8_t, 32U> shared{};
    const auto oldBusSize = sessionBus.sizeBytes();
    const auto oldState = sessionState;
    assert(prepareArmSession(program.data(), program.size(), shared.data() + 4U,
            8U, 0x6000U, 0x6000U, ArmInstructionSetState::kA32,
            shared.data(), 16U, 0U, sessionBus, sessionState)
            == ArmSessionStatus::kInvalidMemoryMap);
    assert(sessionBus.sizeBytes() == oldBusSize);
    assert(sessionState.registers == oldState.registers && sessionState.cpsr == oldState.cpsr);
    assert(shared[4] == 0U);
    assert(prepareArmSession(program.data(), program.size(), shared.data(),
            8U, 0x6000U, 0x6000U, ArmInstructionSetState::kA32,
            shared.data() + 2U, 16U, 0U, sessionBus, sessionState)
            == ArmSessionStatus::kInvalidMemoryMap);
    // Adjacent non-overlapping buffers are valid.
    assert(prepareArmSession(program.data(), program.size(), shared.data(),
            4U, 0x6000U, 0x6000U, ArmInstructionSetState::kA32,
            shared.data() + 4U, 16U, 0U, sessionBus, sessionState)
            == ArmSessionStatus::kReady);

    // Unknown CPU targets must not execute even in Thumb mode.
    const auto beforeUnknown = thumbState;
    const auto unknown = runArmSession(CpuTarget::kUnknown, thumbState, thumbMemory, 1U);
    assert(unknown.status == ArmMixedProgramRunStatus::kInvalidTarget);
    assert(unknown.completedSteps == 0U && !unknown.hasLastStep);
    assert(thumbState.registers == beforeUnknown.registers);
    assert(thumbState.cpsr == beforeUnknown.cpsr);

    // A short program may fit at the top of the 32-bit address space even
    // when the caller-provided destination capacity extends beyond it.
    // Only loaded bytes need a guest address; unused host capacity is not mapped.
    std::array<std::uint8_t, 8U> topCode{};
    ArmCpuState topState{};
    assert(loadArmRawProgram(program.data(), program.size(), topCode.data(),
            topCode.size(), 0xFFFFFFFCU, 0xFFFFFFFCU,
            ArmInstructionSetState::kA32, topState) == ArmRawLoadStatus::kLoaded);
    assert(topCode[0] == program[0] && topCode[3] == program[3]);
    assert(topCode[4] == 0U);
    assert(readArmRegister(topState, kArmProgramCounter, value) &&
           value == 0xFFFFFFFCU);

    // Register-offset A32 LDR supports an immediate LSL shift on Rm.
    std::array<std::uint8_t, 16U> transferBytes{};
    ArmMemoryBus transferMemory(transferBytes.data(), transferBytes.size());
    ArmCpuState transferState{};
    assert(transferMemory.write32(4U, 0xA1B2C3D4U));
    assert(writeArmRegister(transferState, 1U, 0U));
    assert(writeArmRegister(transferState, 2U, 2U));
    const auto shiftedRegisterLdr = executeArmA32MemoryTransfer(
            0xE7910082U, CpuTarget::kArm11, transferState, transferMemory);
    assert(shiftedRegisterLdr.status == ArmMemoryTransferStatus::kExecuted);
    assert(shiftedRegisterLdr.address == 4U);
    assert(readArmRegister(transferState, 0U, value) && value == 0xA1B2C3D4U);

    // LDM/STM must preflight the complete register-list range before
    // changing any memory, register, or writeback state.
    std::array<std::uint8_t, 16U> multipleBytes{};
    ArmMemoryBus multipleMemory(multipleBytes.data(), multipleBytes.size());
    ArmCpuState storeMultipleState{};
    assert(multipleMemory.write32(12U, 0xDEADBEEFU));
    assert(writeArmRegister(storeMultipleState, 0U, 0x11111111U));
    assert(writeArmRegister(storeMultipleState, 1U, 12U));
    assert(writeArmRegister(storeMultipleState, 2U, 0x22222222U));
    const auto failedStoreMultiple = executeArmA32MemoryTransfer(
            0xE8A10005U, CpuTarget::kArm11, storeMultipleState, multipleMemory);
    assert(failedStoreMultiple.status == ArmMemoryTransferStatus::kMemoryOutOfRange);
    assert(readArmRegister(storeMultipleState, 1U, value) && value == 12U);
    assert(multipleMemory.read32(12U, value) && value == 0xDEADBEEFU);

    ArmCpuState loadMultipleState{};
    assert(writeArmRegister(loadMultipleState, 0U, 0xAAAAAAAAU));
    assert(writeArmRegister(loadMultipleState, 1U, 12U));
    assert(writeArmRegister(loadMultipleState, 2U, 0xBBBBBBBBU));
    const auto failedLoadMultiple = executeArmA32MemoryTransfer(
            0xE8B10005U, CpuTarget::kArm11, loadMultipleState, multipleMemory);
    assert(failedLoadMultiple.status == ArmMemoryTransferStatus::kMemoryOutOfRange);
    assert(readArmRegister(loadMultipleState, 0U, value) && value == 0xAAAAAAAAU);
    assert(readArmRegister(loadMultipleState, 1U, value) && value == 12U);
    assert(readArmRegister(loadMultipleState, 2U, value) && value == 0xBBBBBBBBU);

    // No-writeback multiple transfers may access the final word at
    // either edge of the 32-bit address space without wrapping the address.
    std::array<std::uint8_t, 4U> topTransferBytes{};
    ArmMemoryBus topTransferMemory(topTransferBytes.data(),
            topTransferBytes.size(), nullptr, 0U, 0xFFFFFFFCU);
    ArmCpuState topStoreState{};
    assert(writeArmRegister(topStoreState, 0U, 0xFFFFFFFCU));
    assert(writeArmRegister(topStoreState, 1U, 0xCAFEBABEU));
    const auto topStore = executeArmA32MemoryTransfer(
            0xE8800002U, CpuTarget::kArm11, topStoreState, topTransferMemory);
    assert(topStore.status == ArmMemoryTransferStatus::kExecuted);
    assert(topTransferMemory.read32(0xFFFFFFFCU, value) && value == 0xCAFEBABEU);

    std::array<std::uint8_t, 4U> bottomTransferBytes{};
    ArmMemoryBus bottomTransferMemory(bottomTransferBytes.data(),
            bottomTransferBytes.size());
    assert(bottomTransferMemory.write32(0U, 0x1234ABCDU));
    ArmCpuState bottomLoadState{};
    assert(writeArmRegister(bottomLoadState, 0U, 0U));
    const auto bottomLoad = executeArmA32MemoryTransfer(
            0xE8900002U, CpuTarget::kArm11, bottomLoadState, bottomTransferMemory);
    assert(bottomLoad.status == ArmMemoryTransferStatus::kExecuted);
    assert(readArmRegister(bottomLoadState, 1U, value) && value == 0x1234ABCDU);

    // Failed condition codes must leave both memory and CPU state untouched
    // for single and multiple transfers.
    std::array<std::uint8_t, 8U> conditionBytes{};
    ArmMemoryBus conditionMemory(conditionBytes.data(), conditionBytes.size());
    assert(conditionMemory.write32(0U, 0x55667788U));
    ArmCpuState conditionState{};
    assert(writeArmRegister(conditionState, 0U, 0xAABBCCDDU));
    assert(writeArmRegister(conditionState, 1U, 0U));
    const auto beforeConditionRegisters = conditionState.registers;
    const auto failedConditionLdr = executeArmA32MemoryTransfer(
            0x05910000U, CpuTarget::kArm11, conditionState, conditionMemory);
    assert(failedConditionLdr.status == ArmMemoryTransferStatus::kConditionFailed);
    assert(conditionState.registers == beforeConditionRegisters);
    const auto failedConditionStm = executeArmA32MemoryTransfer(
            0x08910003U, CpuTarget::kArm11, conditionState, conditionMemory);
    assert(failedConditionStm.status == ArmMemoryTransferStatus::kConditionFailed);
    assert(conditionState.registers == beforeConditionRegisters);
    assert(conditionMemory.read32(0U, value) && value == 0x55667788U);

    // Exercise IA, IB, DA and DB addressing with writeback for STM and LDM.
    const auto verifyMultipleMode = [&](std::uint32_t stmWord, std::uint32_t ldmWord,
                                        std::uint32_t firstAddress,
                                        std::uint32_t updatedBase) {
        std::array<std::uint8_t, 64U> modeBytes{};
        ArmMemoryBus modeMemory(modeBytes.data(), modeBytes.size());
        ArmCpuState modeStore{};
        assert(writeArmRegister(modeStore, 4U, 16U));
        assert(writeArmRegister(modeStore, 0U, 0x10203040U));
        assert(writeArmRegister(modeStore, 2U, 0x50607080U));
        const auto stored = executeArmA32MemoryTransfer(
                stmWord, CpuTarget::kArm11, modeStore, modeMemory);
        assert(stored.status == ArmMemoryTransferStatus::kExecuted);
        assert(stored.address == firstAddress);
        assert(readArmRegister(modeStore, 4U, value) && value == updatedBase);
        assert(modeMemory.read32(firstAddress, value) && value == 0x10203040U);
        assert(modeMemory.read32(firstAddress + 4U, value) && value == 0x50607080U);

        ArmCpuState modeLoad{};
        assert(writeArmRegister(modeLoad, 4U, 16U));
        const auto loaded = executeArmA32MemoryTransfer(
                ldmWord, CpuTarget::kArm11, modeLoad, modeMemory);
        assert(loaded.status == ArmMemoryTransferStatus::kExecuted);
        assert(loaded.address == firstAddress);
        assert(readArmRegister(modeLoad, 0U, value) && value == 0x10203040U);
        assert(readArmRegister(modeLoad, 2U, value) && value == 0x50607080U);
        assert(readArmRegister(modeLoad, 4U, value) && value == updatedBase);
    };
    verifyMultipleMode(0xE8A40005U, 0xE8B40005U, 16U, 24U); // IA
    verifyMultipleMode(0xE9A40005U, 0xE9B40005U, 20U, 24U); // IB
    verifyMultipleMode(0xE8240005U, 0xE8340005U, 12U, 8U);  // DA
    verifyMultipleMode(0xE9240005U, 0xE9340005U, 8U, 8U);   // DB

    // Without writeback, the base register must remain unchanged.
    std::array<std::uint8_t, 32U> noWritebackBytes{};
    ArmMemoryBus noWritebackMemory(noWritebackBytes.data(), noWritebackBytes.size());
    ArmCpuState noWritebackState{};
    assert(writeArmRegister(noWritebackState, 4U, 16U));
    assert(writeArmRegister(noWritebackState, 0U, 0xABCDEF01U));
    const auto noWriteback = executeArmA32MemoryTransfer(
            0xE8840001U, CpuTarget::kArm11, noWritebackState, noWritebackMemory);
    assert(noWriteback.status == ArmMemoryTransferStatus::kExecuted);
    assert(readArmRegister(noWritebackState, 4U, value) && value == 16U);
    assert(noWritebackMemory.read32(16U, value) && value == 0xABCDEF01U);

    // The unified dispatcher must expose memory-transfer completion
    // consistently through both its decode/execution and memory status fields.
    std::array<std::uint8_t, 8U> unifiedBytes{};
    ArmMemoryBus unifiedMemory(unifiedBytes.data(), unifiedBytes.size());
    assert(unifiedMemory.write32(4U, 0x76543210U));
    ArmCpuState unifiedState{};
    assert(writeArmRegister(unifiedState, 1U, 0U));
    assert(writeArmRegister(unifiedState, 2U, 2U));
    const auto unifiedLoad = executeArmA32UnifiedStep(
            0xE7910082U, CpuTarget::kArm11, unifiedState, unifiedMemory);
    assert(unifiedLoad.kind == ArmUnifiedStepKind::kMemoryTransfer);
    assert(unifiedLoad.decodeStatus == ArmDecodeStatus::kDecoded);
    assert(unifiedLoad.executionStatus == ArmExecutionStatus::kExecuted);
    assert(unifiedLoad.memoryStatus == ArmMemoryTransferStatus::kExecuted);
    assert(readArmRegister(unifiedState, 0U, value) && value == 0x76543210U);

    const auto unifiedCondition = executeArmA32UnifiedStep(
            0x05910000U, CpuTarget::kArm11, unifiedState, unifiedMemory);
    assert(unifiedCondition.decodeStatus == ArmDecodeStatus::kDecoded);
    assert(unifiedCondition.executionStatus == ArmExecutionStatus::kConditionFailed);
    assert(unifiedCondition.memoryStatus == ArmMemoryTransferStatus::kConditionFailed);

    // Verify A32 STR followed by LDR through the real program-step runner.
    std::array<std::uint8_t, 64U> integrationBytes{};
    ArmMemoryBus integrationMemory(integrationBytes.data(), integrationBytes.size());
    assert(integrationMemory.write32(0U, 0xE5812000U)); // STR R2, [R1]
    assert(integrationMemory.write32(4U, 0xE5910000U)); // LDR R0, [R1]
    ArmCpuState integrationState{};
    assert(writeArmRegister(integrationState, kArmProgramCounter, 0U));
    assert(writeArmRegister(integrationState, 1U, 32U));
    assert(writeArmRegister(integrationState, 2U, 0x13579BDFU));
    const auto integration = runArmMixedProgram(
            CpuTarget::kArm11, integrationState, integrationMemory, 2U);
    assert(integration.status == ArmMixedProgramRunStatus::kStepLimitReached);
    assert(integration.completedSteps == 2U);
    assert(integrationMemory.read32(32U, value) && value == 0x13579BDFU);
    assert(readArmRegister(integrationState, 0U, value) && value == 0x13579BDFU);
    assert(readArmRegister(integrationState, kArmProgramCounter, value) && value == 8U);

    // A32 data aborts must not commit the destination register or advance PC.
    std::array<std::uint8_t, 16U> abortBytes{};
    ArmMemoryBus abortMemory(abortBytes.data(), abortBytes.size());
    assert(abortMemory.write32(0U, 0xE5910000U)); // LDR R0, [R1]
    ArmCpuState abortState{};
    assert(writeArmRegister(abortState, kArmProgramCounter, 0U));
    assert(writeArmRegister(abortState, 0U, 0xA5A5A5A5U));
    assert(writeArmRegister(abortState, 1U, 16U)); // Exactly beyond the mapped bus.
    const auto dataAbort = executeArmA32ProgramStep(
            CpuTarget::kArm11, abortState, abortMemory);
    assert(dataAbort.status == ArmProgramStepStatus::kDataAbort);
    assert(dataAbort.pcBefore == 0U && dataAbort.pcAfter == 0U);
    assert(readArmRegister(abortState, 0U, value) && value == 0xA5A5A5A5U);
    assert(readArmRegister(abortState, kArmProgramCounter, value) && value == 0U);

    // Thumb PUSH/POP must preflight the complete stack transfer before
    // changing the stack pointer, registers, or memory.
    std::array<std::uint8_t, 16U> thumbStackBytes{};
    ArmMemoryBus thumbStackMemory(thumbStackBytes.data(), thumbStackBytes.size());
    assert(thumbStackMemory.write16(0U, 0xB401U)); // PUSH {R0}
    ArmCpuState failedPushState{};
    writeArmInstructionSetState(
            failedPushState, ArmInstructionSetState::kThumb);
    assert(writeArmRegister(failedPushState, 13U, 20U));
    assert(writeArmRegister(failedPushState, 0U, 0xCAFEBABEU));
    const auto failedPush = executeArmThumbProgramStep(
            CpuTarget::kArm11, failedPushState, thumbStackMemory);
    assert(failedPush == ArmProgramStepStatus::kFetchOutOfRange);
    assert(readArmRegister(failedPushState, 13U, value) && value == 20U);
    assert(readArmRegister(failedPushState, 0U, value) && value == 0xCAFEBABEU);
    assert(thumbStackBytes[0U] == 0x01U && thumbStackBytes[1U] == 0xB4U);
    for (std::size_t i = 2U; i < thumbStackBytes.size(); ++i) {
        assert(thumbStackBytes[i] == 0U);
    }

    assert(thumbStackMemory.write16(0U, 0xBC01U)); // POP {R0}
    ArmCpuState failedPopState{};
    writeArmInstructionSetState(
            failedPopState, ArmInstructionSetState::kThumb);
    assert(writeArmRegister(failedPopState, 13U, 16U));
    assert(writeArmRegister(failedPopState, 0U, 0x12345678U));
    const auto failedPop = executeArmThumbProgramStep(
            CpuTarget::kArm11, failedPopState, thumbStackMemory);
    assert(failedPop == ArmProgramStepStatus::kFetchOutOfRange);
    assert(readArmRegister(failedPopState, 13U, value) && value == 16U);
    assert(readArmRegister(failedPopState, 0U, value) && value == 0x12345678U);

    // A valid PUSH followed by POP must round-trip a low register and SP.
    std::array<std::uint8_t, 16U> validStackBytes{};
    ArmMemoryBus validStackMemory(validStackBytes.data(), validStackBytes.size());
    assert(validStackMemory.write16(0U, 0xB401U)); // PUSH {R0}
    assert(validStackMemory.write16(2U, 0xBC01U)); // POP {R0}
    ArmCpuState validStackState{};
    writeArmInstructionSetState(
            validStackState, ArmInstructionSetState::kThumb);
    assert(writeArmRegister(validStackState, 13U, 16U));
    assert(writeArmRegister(validStackState, 0U, 0x89ABCDEFU));
    const auto validPush = executeArmThumbProgramStep(
            CpuTarget::kArm11, validStackState, validStackMemory);
    assert(validPush == ArmProgramStepStatus::kExecuted);
    assert(readArmRegister(validStackState, 13U, value) && value == 12U);
    assert(validStackMemory.read32(12U, value) && value == 0x89ABCDEFU);
    assert(writeArmRegister(validStackState, 0U, 0U));
    const auto validPop = executeArmThumbProgramStep(
            CpuTarget::kArm11, validStackState, validStackMemory);
    assert(validPop == ArmProgramStepStatus::kExecuted);
    assert(readArmRegister(validStackState, 0U, value) && value == 0x89ABCDEFU);
    assert(readArmRegister(validStackState, 13U, value) && value == 16U);

    // PUSH {R0, LR} followed by POP {R0, PC} must restore the
    // low register and perform Thumb interworking using the loaded PC bit 0.
    std::array<std::uint8_t, 96U> interworkBytes{};
    ArmMemoryBus interworkMemory(interworkBytes.data(), interworkBytes.size());
    assert(interworkMemory.write16(0U, 0xB501U)); // PUSH {R0, LR}
    assert(interworkMemory.write16(2U, 0xBD01U)); // POP {R0, PC}
    ArmCpuState interworkState{};
    writeArmInstructionSetState(
            interworkState, ArmInstructionSetState::kThumb);
    assert(writeArmRegister(interworkState, 13U, 64U));
    assert(writeArmRegister(interworkState, 0U, 0x13572468U));
    assert(writeArmRegister(interworkState, 14U, 0x00000021U));
    const auto interworkPush = executeArmThumbProgramStep(
            CpuTarget::kArm11, interworkState, interworkMemory);
    assert(interworkPush == ArmProgramStepStatus::kExecuted);
    assert(readArmRegister(interworkState, 13U, value) && value == 56U);
    assert(interworkMemory.read32(56U, value) && value == 0x13572468U);
    assert(interworkMemory.read32(60U, value) && value == 0x00000021U);
    assert(writeArmRegister(interworkState, 0U, 0U));
    const auto interworkPop = executeArmThumbProgramStep(
            CpuTarget::kArm11, interworkState, interworkMemory);
    assert(interworkPop == ArmProgramStepStatus::kExecuted);
    assert(readArmRegister(interworkState, 0U, value) && value == 0x13572468U);
    assert(readArmRegister(interworkState, 13U, value) && value == 64U);
    assert(readArmRegister(interworkState, kArmProgramCounter, value) && value == 0x20U);
    assert(readArmInstructionSetState(interworkState) ==
            ArmInstructionSetState::kThumb);

    // An even value popped into PC switches from Thumb to A32 and
    // aligns the resulting program counter to a four-byte boundary.
    std::array<std::uint8_t, 96U> a32ReturnBytes{};
    ArmMemoryBus a32ReturnMemory(a32ReturnBytes.data(), a32ReturnBytes.size());
    assert(a32ReturnMemory.write16(0U, 0xB501U)); // PUSH {R0, LR}
    assert(a32ReturnMemory.write16(2U, 0xBD01U)); // POP {R0, PC}
    ArmCpuState a32ReturnState{};
    writeArmInstructionSetState(a32ReturnState, ArmInstructionSetState::kThumb);
    assert(writeArmRegister(a32ReturnState, 13U, 64U));
    assert(writeArmRegister(a32ReturnState, 0U, 0x24681357U));
    assert(writeArmRegister(a32ReturnState, 14U, 0x00000022U));
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, a32ReturnState,
            a32ReturnMemory) == ArmProgramStepStatus::kExecuted);
    assert(writeArmRegister(a32ReturnState, 0U, 0U));
    const auto a32ReturnPop = executeArmThumbProgramStep(
            CpuTarget::kArm11, a32ReturnState, a32ReturnMemory);
    assert(a32ReturnPop == ArmProgramStepStatus::kExecuted);
    assert(readArmRegister(a32ReturnState, 0U, value) && value == 0x24681357U);
    assert(readArmRegister(a32ReturnState, 13U, value) && value == 64U);
    assert(readArmRegister(a32ReturnState, kArmProgramCounter, value) && value == 0x20U);
    assert(readArmInstructionSetState(a32ReturnState) ==
            ArmInstructionSetState::kA32);

    // A Thumb POP {PC} return to A32 must be followed by an A32
    // instruction in the same mixed-run call, not by another Thumb fetch.
    std::array<std::uint8_t, 128U> returnToA32Bytes{};
    ArmMemoryBus returnToA32Memory(
            returnToA32Bytes.data(), returnToA32Bytes.size());
    assert(returnToA32Memory.write16(0U, 0xBD00U)); // POP {PC}
    assert(returnToA32Memory.write32(32U, 0x40U));   // Even PC selects A32.
    assert(returnToA32Memory.write32(64U, 0xE0810002U)); // ADD R0, R1, R2
    ArmCpuState returnToA32State{};
    writeArmInstructionSetState(
            returnToA32State, ArmInstructionSetState::kThumb);
    assert(writeArmRegister(returnToA32State, kArmProgramCounter, 0U));
    assert(writeArmRegister(returnToA32State, 13U, 32U));
    assert(writeArmRegister(returnToA32State, 1U, 6U));
    assert(writeArmRegister(returnToA32State, 2U, 7U));
    const auto returnedToA32 = runArmMixedProgram(
            CpuTarget::kArm11, returnToA32State, returnToA32Memory, 2U);
    assert(returnedToA32.status == ArmMixedProgramRunStatus::kStepLimitReached);
    assert(returnedToA32.completedSteps == 2U);
    assert(returnedToA32.lastInstructionSet == ArmInstructionSetState::kA32);
    assert(returnedToA32.pcBefore == 64U && returnedToA32.pcAfter == 68U);
    assert(readArmRegister(returnToA32State, 0U, value) && value == 13U);
    assert(readArmRegister(returnToA32State, kArmProgramCounter, value) &&
            value == 68U);
    assert(readArmInstructionSetState(returnToA32State) ==
            ArmInstructionSetState::kA32);

    std::cout << "ARM mixed A32/Thumb bounded program runner tests passed\n";
    return 0;
}
