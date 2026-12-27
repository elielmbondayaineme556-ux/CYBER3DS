#include "arm_cp15_execution.h"
#include "arm_program_step.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>

int main() {
    using namespace cyber3ds;

    std::array<std::uint8_t, 64U> bytes{};
    ArmMemoryBus memory(bytes.data(), bytes.size());
    ArmCpuState state{};

    assert(memory.write32(8U, 0xE0810002U));
    assert(writeArmRegister(state, kArmProgramCounter, 8U));
    assert(writeArmRegister(state, 1U, 7U));
    assert(writeArmRegister(state, 2U, 5U));

    const auto executed = executeArmA32ProgramStep(
            CpuTarget::kArm11, state, memory);
    assert(executed.status == ArmProgramStepStatus::kExecuted);
    assert(executed.pcBefore == 8U && executed.pcAfter == 12U);
    std::uint32_t value = 0U;
    assert(readArmRegister(state, 0U, value) && value == 12U);
    assert(readArmRegister(state, kArmProgramCounter, value) && value == 12U);

    assert(memory.write32(12U, 0x00810002U));
    const auto skipped = executeArmA32ProgramStep(
            CpuTarget::kArm11, state, memory);
    assert(skipped.status == ArmProgramStepStatus::kConditionFailed);
    assert(skipped.pcBefore == 12U && skipped.pcAfter == 16U);
    assert(readArmRegister(state, kArmProgramCounter, value) && value == 16U);

    assert(memory.write32(16U, 0xE8000000U));
    const auto unsupported = executeArmA32ProgramStep(
            CpuTarget::kArm11, state, memory);
    assert(unsupported.status == ArmProgramStepStatus::kUnsupportedInstruction);
    assert(readArmRegister(state, kArmProgramCounter, value) && value == 16U);

    assert(memory.write32(20U, 0xEA000001U));
    assert(writeArmRegister(state, kArmProgramCounter, 20U));
    const auto branched = executeArmA32ProgramStep(
            CpuTarget::kArm11, state, memory);
    assert(branched.status == ArmProgramStepStatus::kExecuted);
    assert(branched.pcBefore == 20U && branched.pcAfter == 32U);
    assert(readArmRegister(state, kArmProgramCounter, value) && value == 32U);

    assert(memory.write32(32U, 0xEBFFFFFFU));
    const auto linked = executeArmA32ProgramStep(
            CpuTarget::kArm11, state, memory);
    assert(linked.status == ArmProgramStepStatus::kExecuted);
    assert(linked.pcBefore == 32U && linked.pcAfter == 36U);
    assert(readArmRegister(state, 14U, value) && value == 36U);

    assert(memory.write32(36U, 0x0A000001U));
    const auto branchSkipped = executeArmA32ProgramStep(
            CpuTarget::kArm11, state, memory);
    assert(branchSkipped.status == ArmProgramStepStatus::kConditionFailed);
    assert(branchSkipped.pcBefore == 36U && branchSkipped.pcAfter == 40U);
    assert(readArmRegister(state, kArmProgramCounter, value) && value == 40U);

    // A32 BX r3 transfers control into Thumb state and preserves target alignment.
    assert(memory.write32(40U, 0xE12FFF13U));
    state.registers[3] = 0x00000025U;
    const auto exchanged = executeArmA32ProgramStep(
            CpuTarget::kArm11, state, memory);
    assert(exchanged.status == ArmProgramStepStatus::kExecuted);
    assert(exchanged.pcBefore == 40U && exchanged.pcAfter == 36U);
    assert(readArmRegister(state, kArmProgramCounter, value) && value == 36U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kThumb);

    // A32 BX with an even target keeps A32 state and word-aligns the PC.
    assert(memory.write32(44U, 0xE12FFF15U));
    writeArmInstructionSetState(state, ArmInstructionSetState::kA32);
    assert(writeArmRegister(state, kArmProgramCounter, 44U));
    state.registers[5] = 0x0000002AU;
    const auto exchangedArm = executeArmA32ProgramStep(
            CpuTarget::kArm11, state, memory);
    assert(exchangedArm.status == ArmProgramStepStatus::kExecuted);
    assert(exchangedArm.pcBefore == 44U && exchangedArm.pcAfter == 40U);
    assert(readArmRegister(state, kArmProgramCounter, value) && value == 40U);
    assert(state.registers[5] == 0x2AU);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kA32);

    // Unknown CPU target: BX is rejected without changing PC, registers or CPSR.
    writeArmInstructionSetState(state, ArmInstructionSetState::kA32);
    assert(memory.write32(56U, 0xE12FFF13U));
    assert(writeArmRegister(state, kArmProgramCounter, 56U));
    state.registers[3] = 0x00000025U;
    const auto unknownBxRegistersBefore = state.registers;
    const auto unknownBxCpsrBefore = state.cpsr;
    const auto unknownBx = executeArmA32ProgramStep(
            CpuTarget::kUnknown, state, memory);
    assert(unknownBx.status == ArmProgramStepStatus::kUnsupportedInstruction);
    assert(unknownBx.pcBefore == 56U && unknownBx.pcAfter == 56U);
    assert(state.registers == unknownBxRegistersBefore);
    assert(state.cpsr == unknownBxCpsrBefore);

    // A condition-failed BX advances sequentially without changing CPU state.
    assert(memory.write32(48U, 0x012FFF15U));
    assert(writeArmRegister(state, kArmProgramCounter, 48U));
    writeArmStatusFlag(state, ArmStatusFlag::Zero, false);
    const auto skippedExchange = executeArmA32ProgramStep(
            CpuTarget::kArm11, state, memory);
    assert(skippedExchange.status == ArmProgramStepStatus::kConditionFailed);
    assert(skippedExchange.pcBefore == 48U && skippedExchange.pcAfter == 52U);
    assert(readArmRegister(state, kArmProgramCounter, value) && value == 52U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kA32);

    assert(writeArmRegister(state, kArmProgramCounter, 64U));
    const auto outOfRange = executeArmA32ProgramStep(
            CpuTarget::kArm11, state, memory);
    assert(outOfRange.status == ArmProgramStepStatus::kFetchOutOfRange);
    assert(readArmRegister(state, kArmProgramCounter, value) && value == 64U);

    assert(writeArmRegister(state, kArmProgramCounter, 0xFFFFFFFCU));
    const auto overflow = executeArmA32ProgramStep(
            CpuTarget::kArm11, state, memory);
    assert(overflow.status == ArmProgramStepStatus::kProgramCounterOverflow);
    assert(readArmRegister(state, kArmProgramCounter, value) &&
           value == 0xFFFFFFFCU);

    // Thumb MOVS, ADDS, SUBS and branch use halfword fetch and PC + 2.
    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);
    assert(writeArmRegister(state, kArmProgramCounter, 0U));
    assert(memory.write16(0U, 0x20FFU)); // MOVS r0,#255
    assert(memory.write16(2U, 0x3001U)); // ADDS r0,#1
    assert(memory.write16(4U, 0x3801U)); // SUBS r0,#1
    assert(memory.write16(6U, 0xE000U)); // B to 10
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[0] == 255U && state.registers[kArmProgramCounter] == 2U);
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[0] == 256U && state.registers[kArmProgramCounter] == 4U);
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[0] == 255U && state.registers[kArmProgramCounter] == 6U);
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[kArmProgramCounter] == 10U);
    assert(writeArmRegister(state, kArmProgramCounter, 63U));
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kFetchUnaligned);
    assert(writeArmRegister(state, kArmProgramCounter, 64U));
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kFetchOutOfRange);
    assert(state.registers[kArmProgramCounter] == 64U);
    assert(writeArmRegister(state, kArmProgramCounter, 12U));
    assert(memory.write16(12U, 0x28FFU)); // CMP r0,#255
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[0] == 255U && state.registers[kArmProgramCounter] == 14U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    // BEQ taken and BNE skipped with Z set.
    assert(writeArmRegister(state, kArmProgramCounter, 16U));
    assert(memory.write16(16U, 0xD001U));
    assert(memory.write16(22U, 0xD101U));
    writeArmStatusFlag(state, ArmStatusFlag::Zero, true);
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[kArmProgramCounter] == 22U);
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kConditionFailed);
    assert(state.registers[kArmProgramCounter] == 24U);
    // Thumb format 2: register ADD and immediate SUB, including flags.
    assert(writeArmRegister(state, kArmProgramCounter, 26U));
    state.registers[1] = 0xFFFFFFFFU;
    state.registers[2] = 1U;
    assert(memory.write16(26U, 0x1888U)); // ADDS r0,r1,r2
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[0] == 0U && state.registers[kArmProgramCounter] == 28U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    assert(!readArmStatusFlag(state, ArmStatusFlag::Overflow));
    assert(memory.write16(28U, 0x1E48U)); // SUBS r0,r1,#1
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[0] == 0xFFFFFFFEU && state.registers[kArmProgramCounter] == 30U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Negative));
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    assert(!readArmStatusFlag(state, ArmStatusFlag::Zero));
    state.registers[1] = 0x7FFFFFFFU;
    assert(memory.write16(30U, 0x1C48U)); // ADDS r0,r1,#1
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[0] == 0x80000000U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Overflow));
    assert(!readArmStatusFlag(state, ArmStatusFlag::Carry));

    // Thumb immediate shifts: LSL #0 preserves carry, LSR #32 and ASR #32.
    assert(writeArmRegister(state, kArmProgramCounter, 0U));
    state.registers[1] = 0x80000001U;
    writeArmStatusFlag(state, ArmStatusFlag::Carry, true);
    assert(memory.write16(0U, 0x0008U)); // LSLS r0,r1,#0
    assert(memory.write16(2U, 0x0808U)); // LSRS r0,r1,#32
    assert(memory.write16(4U, 0x1008U)); // ASRS r0,r1,#32
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[0] == 0x80000001U && readArmStatusFlag(state, ArmStatusFlag::Carry));
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[0] == 0U && readArmStatusFlag(state, ArmStatusFlag::Carry));
    assert(readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[0] == 0xFFFFFFFFU && readArmStatusFlag(state, ArmStatusFlag::Negative));
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));

    // Thumb logical operations preserve carry and overflow.
    assert(writeArmRegister(state, kArmProgramCounter, 0U));
    state.registers[0] = 0xF0U;
    state.registers[1] = 0x0FU;
    writeArmStatusFlag(state, ArmStatusFlag::Carry, true);
    writeArmStatusFlag(state, ArmStatusFlag::Overflow, true);
    assert(memory.write16(0U, 0x4008U)); // ANDS r0,r1
    assert(memory.write16(2U, 0x4048U)); // EORS r0,r1
    assert(memory.write16(4U, 0x4208U)); // TST r0,r1
    assert(memory.write16(6U, 0x4308U)); // ORRS r0,r1
    assert(memory.write16(8U, 0x4388U)); // BICS r0,r1
    assert(memory.write16(10U, 0x43C8U)); // MVNS r0,r1
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[0] == 0U && readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[0] == 15U);
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[0] == 15U && !readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[0] == 15U);
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[0] == 0U);
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[0] == 0xFFFFFFF0U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Negative));
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    assert(readArmStatusFlag(state, ArmStatusFlag::Overflow));

    // Register shifts: zero, 32, greater than 32 and rotate.
    assert(writeArmRegister(state, kArmProgramCounter, 0U));
    state.registers[0] = 0x80000001U;
    state.registers[1] = 32U;
    assert(memory.write16(0U, 0x4088U)); // LSLS r0,r1
    assert(memory.write16(2U, 0x40C8U)); // LSRS r0,r1
    assert(memory.write16(4U, 0x4108U)); // ASRS r0,r1
    assert(memory.write16(6U, 0x41C8U)); // RORS r0,r1
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[0] == 0U && readArmStatusFlag(state, ArmStatusFlag::Carry));
    state.registers[0] = 0x80000001U;
    state.registers[1] = 33U;
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[0] == 0U && !readArmStatusFlag(state, ArmStatusFlag::Carry));
    state.registers[0] = 0x80000001U;
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[0] == 0xFFFFFFFFU && readArmStatusFlag(state, ArmStatusFlag::Carry));
    state.registers[0] = 0x80000001U;
    state.registers[1] = 1U;
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[0] == 0xC0000000U && readArmStatusFlag(state, ArmStatusFlag::Carry));

    // Thumb ADC, SBC, NEG, CMP, CMN and MUL.
    assert(writeArmRegister(state, kArmProgramCounter, 0U));
    state.registers[0] = 3U;
    state.registers[1] = 2U;
    writeArmStatusFlag(state, ArmStatusFlag::Carry, true);
    assert(memory.write16(0U, 0x4148U)); // ADCS r0,r1
    assert(memory.write16(2U, 0x4188U)); // SBCS r0,r1
    assert(memory.write16(4U, 0x4248U)); // NEGS r0,r1
    assert(memory.write16(6U, 0x4288U)); // CMP r0,r1
    assert(memory.write16(8U, 0x42C8U)); // CMN r0,r1
    assert(memory.write16(10U, 0x4348U)); // MULS r0,r1
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[0] == 6U);
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[0] == 3U);
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[0] == 0xFFFFFFFEU);
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[0] == 0xFFFFFFFEU && readArmStatusFlag(state, ArmStatusFlag::Carry));
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[0] == 0xFFFFFFFEU && readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[0] == 0xFFFFFFFCU && readArmStatusFlag(state, ArmStatusFlag::Zero) == false);

    // Thumb high registers and exchange to A32.
    assert(writeArmRegister(state, kArmProgramCounter, 0U));
    state.registers[8] = 7U;
    state.registers[1] = 5U;
    assert(memory.write16(0U, 0x4488U)); // ADD r8,r1
    assert(memory.write16(2U, 0x4680U)); // MOV r8,r0
    assert(memory.write16(4U, 0x4588U)); // CMP r8,r1
    assert(memory.write16(6U, 0x4708U)); // BX r1
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[8] == 12U);
    state.registers[0] = 5U;
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[8] == 5U);
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(readArmStatusFlag(state, ArmStatusFlag::Zero));
    state.registers[1] = 0x20U;
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[kArmProgramCounter] == 0x20U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kA32);

    // Thumb immediate word, byte, halfword and SP-relative transfers.
    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);
    state.registers[0] = 0x12345678U;
    state.registers[1] = 40U;
    state.registers[13] = 48U;
    assert(writeArmRegister(state, kArmProgramCounter, 0U));
    assert(memory.write16(0U, 0x6008U)); // STR r0,[r1,#0]
    assert(memory.write16(2U, 0x680AU)); // LDR r2,[r1,#0]
    assert(memory.write16(4U, 0x7048U)); // STRB r0,[r1,#1]
    assert(memory.write16(6U, 0x784BU)); // LDRB r3,[r1,#1]
    assert(memory.write16(8U, 0x8048U)); // STRH r0,[r1,#2]
    assert(memory.write16(10U, 0x884CU)); // LDRH r4,[r1,#2]
    assert(memory.write16(12U, 0x9000U)); // STR r0,[sp,#0]
    assert(memory.write16(14U, 0x9D00U)); // LDR r5,[sp,#0]
    for (unsigned i = 0; i < 8U; ++i)
        assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[2] == 0x12345678U);
    assert(state.registers[3] == 0x78U);
    assert(state.registers[4] == 0x5678U);
    assert(state.registers[5] == 0x12345678U);
    assert(state.registers[kArmProgramCounter] == 16U);
    state.registers[1] = 64U;
    assert(memory.write16(16U, 0x680AU));
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kDataAbort);
    assert(state.registers[kArmProgramCounter] == 16U);
    // An unmapped instruction fetch is distinct from the data abort above.
    assert(writeArmRegister(state, kArmProgramCounter, 64U));
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kFetchOutOfRange);
    assert(state.registers[kArmProgramCounter] == 64U);

    // Thumb register-offset transfers and sign extension.
    assert(writeArmRegister(state, kArmProgramCounter, 0U));
    state.registers[0] = 0x800080FFU;
    state.registers[1] = 40U;
    state.registers[2] = 0U;
    assert(memory.write16(0U, 0x5088U)); // STR r0,[r1,r2]
    assert(memory.write16(2U, 0x568BU)); // LDRSB r3,[r1,r2]
    assert(memory.write16(4U, 0x5E8CU)); // LDRSH r4,[r1,r2]
    assert(memory.write16(6U, 0x588DU)); // LDR r5,[r1,r2]
    for (unsigned i = 0; i < 4U; ++i)
        assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[3] == 0xFFFFFFFFU);
    assert(state.registers[4] == 0xFFFF80FFU);
    assert(state.registers[5] == 0x800080FFU);

    // Thumb PC/SP address generation and stack adjustment.
    assert(writeArmRegister(state, kArmProgramCounter, 0U));
    state.registers[13] = 48U;
    assert(memory.write16(0U, 0xA001U)); // ADD r0,PC,#4
    assert(memory.write16(2U, 0xA901U)); // ADD r1,SP,#4
    assert(memory.write16(4U, 0xB082U)); // SUB SP,#8
    assert(memory.write16(6U, 0xB001U)); // ADD SP,#4
    for (unsigned i = 0; i < 4U; ++i)
        assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[0] == 8U && state.registers[1] == 52U);
    assert(state.registers[13] == 44U && state.registers[kArmProgramCounter] == 8U);

    // Thumb PUSH/POP register list and link register.
    assert(writeArmRegister(state, kArmProgramCounter, 0U));
    state.registers[13] = 48U;
    state.registers[0] = 11U;
    state.registers[1] = 22U;
    state.registers[14] = 0x21U;
    assert(memory.write16(0U, 0xB503U)); // PUSH {r0,r1,lr}
    assert(memory.write16(2U, 0xBD03U)); // POP {r0,r1,pc}
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[13] == 36U);
    state.registers[0] = 0U;
    state.registers[1] = 0U;
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[0] == 11U && state.registers[1] == 22U);
    assert(state.registers[13] == 48U && state.registers[kArmProgramCounter] == 32U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kThumb);

    // Thumb-1 BL: two halfwords, return address and signed high displacement.
    assert(writeArmRegister(state, kArmProgramCounter, 0U));
    assert(memory.write16(0U, 0xF000U)); // BL prefix, high = 0
    assert(memory.write16(2U, 0xF80EU)); // BL suffix, low = 28
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[14] == 4U && state.registers[kArmProgramCounter] == 2U);
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[14] == 5U && state.registers[kArmProgramCounter] == 32U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kThumb);
    assert(writeArmRegister(state, kArmProgramCounter, 0U));
    assert(memory.write16(0U, 0xF7FFU)); // negative high displacement
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[14] == 0xFFFFF004U);

    // Thumb BLX register: save return address and switch to A32.
    assert(writeArmRegister(state, kArmProgramCounter, 0U));
    state.registers[1] = 0x20U;
    assert(memory.write16(0U, 0x4788U)); // BLX r1
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[14] == 3U && state.registers[kArmProgramCounter] == 0x20U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kA32);
    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);
    assert(writeArmRegister(state, kArmProgramCounter, 0U));
    state.registers[1] = 0x31U;
    assert(executeArmThumbProgramStep(CpuTarget::kArm11, state, memory) == ArmProgramStepStatus::kExecuted);
    assert(state.registers[kArmProgramCounter] == 0x30U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kThumb);

    std::cout << "ARM PC-controlled program step tests passed\n";
    // CP15 reads must retire like other non-branch instructions.
    ArmCpuState cp15State{};
    cp15State.cpsr = static_cast<std::uint32_t>(ArmProcessorMode::kSupervisor);
    configureArmCp15Identity(cp15State.cp15, CpuTarget::kArm9, 0x41059461U);
    assert(memory.write32(0U, 0xEE102F10U));
    const auto cp15Read = executeArmA32ProgramStep(CpuTarget::kArm9, cp15State, memory);
    assert(cp15Read.status == ArmProgramStepStatus::kExecuted);
    assert(cp15State.registers[2] == 0x41059461U);
    assert(cp15State.registers[kArmProgramCounter] == 4U);
    assert(memory.write32(4U, 0x0E102F10U));
    writeArmStatusFlag(cp15State, ArmStatusFlag::Zero, false);
    const auto cp15Skipped = executeArmA32ProgramStep(CpuTarget::kArm9, cp15State, memory);
    assert(cp15Skipped.status == ArmProgramStepStatus::kConditionFailed);
    assert(cp15State.registers[kArmProgramCounter] == 8U);

    // Program-level stepping must enforce execute permissions for both
    // instruction sets, not merely use ordinary readable memory.
    std::array<std::uint8_t, 8U> dataOnlyBytes{{0x00U, 0x00U, 0xA0U, 0xE1U,
                                               0x00U, 0x20U, 0x00U, 0x20U}};
    ArmMemoryBus dataOnly(dataOnlyBytes.data(), dataOnlyBytes.size(),
                          nullptr, 0U, 0U, true, false);
    ArmCpuState deniedState{};
    assert(writeArmRegister(deniedState, kArmProgramCounter, 0U));
    const auto deniedA32 = executeArmA32ProgramStep(
            CpuTarget::kArm11, deniedState, dataOnly);
    assert(deniedA32.status != ArmProgramStepStatus::kExecuted);
    assert(deniedState.registers[kArmProgramCounter] == 0U);
    writeArmInstructionSetState(deniedState, ArmInstructionSetState::kThumb);
    const auto deniedThumb = executeArmThumbProgramStep(
            CpuTarget::kArm11, deniedState, dataOnly);
    assert(deniedThumb == ArmProgramStepStatus::kFetchOutOfRange);
    assert(deniedState.registers[kArmProgramCounter] == 0U);

    return 0;
}
