#include "arm_instruction_step.h"

#include <cassert>
#include <cstdint>
#include <iostream>

int main() {
    using namespace cyber3ds;

    ArmCpuState state{};
    assert(writeArmRegister(state, 1U, 7U));
    assert(writeArmRegister(state, 2U, 5U));

    const ArmInstructionStepResult add =
            executeArmA32Instruction(0xE0810002U, CpuTarget::kArm11, state);
    assert(add.decode_status == ArmDecodeStatus::kDecoded);
    assert(add.execution_status == ArmExecutionStatus::kExecuted);
    assert(add.value == 12U);
    // A32 MUL and MLA, including flag-setting and preservation semantics.
    ArmCpuState multiply{};
    multiply.registers[1] = 7U;
    multiply.registers[2] = 6U;
    writeArmStatusFlag(multiply, ArmStatusFlag::Carry, true);
    writeArmStatusFlag(multiply, ArmStatusFlag::Overflow, true);
    auto mul = executeArmA32Instruction(0xE0000291U, CpuTarget::kArm9, multiply); // MUL r0,r1,r2
    assert(mul.decode_status == ArmDecodeStatus::kDecoded);
    assert(mul.execution_status == ArmExecutionStatus::kExecuted);
    assert(mul.value == 42U && multiply.registers[0] == 42U);
    assert(readArmStatusFlag(multiply, ArmStatusFlag::Carry));
    assert(readArmStatusFlag(multiply, ArmStatusFlag::Overflow));
    multiply.registers[4] = 5U;
    auto mla = executeArmA32Instruction(0xE0234291U, CpuTarget::kArm11, multiply); // MLA r3,r1,r2,r4
    assert(mla.execution_status == ArmExecutionStatus::kExecuted);
    assert(mla.value == 47U && multiply.registers[3] == 47U);

    // MLA may reuse its accumulator register as the destination.
    auto mlaInPlace = executeArmA32Instruction(
            0xE0244291U, CpuTarget::kArm9, multiply); // MLA r4,r1,r2,r4
    assert(mlaInPlace.execution_status == ArmExecutionStatus::kExecuted);
    assert(mlaInPlace.value == 47U && multiply.registers[4] == 47U);
    auto muls = executeArmA32Instruction(0xE0100291U, CpuTarget::kArm11, multiply); // MULS r0,r1,r2
    assert(muls.execution_status == ArmExecutionStatus::kExecuted && muls.value == 42U);
    assert(!readArmStatusFlag(multiply, ArmStatusFlag::Negative));
    assert(!readArmStatusFlag(multiply, ArmStatusFlag::Zero));
    assert(readArmStatusFlag(multiply, ArmStatusFlag::Carry));
    assert(readArmStatusFlag(multiply, ArmStatusFlag::Overflow));
    multiply.registers[1] = 0U;
    auto zeroMul = executeArmA32Instruction(0xE0100291U, CpuTarget::kArm9, multiply);
    assert(zeroMul.execution_status == ArmExecutionStatus::kExecuted && zeroMul.value == 0U);
    assert(readArmStatusFlag(multiply, ArmStatusFlag::Zero));

    // MULS negative-result boundary and preservation of the unaffected flags.
    multiply.registers[1] = 0x80000000U;
    multiply.registers[2] = 1U;
    auto negativeMul = executeArmA32Instruction(0xE0100291U, CpuTarget::kArm9, multiply);
    assert(negativeMul.execution_status == ArmExecutionStatus::kExecuted);
    assert(negativeMul.value == 0x80000000U);
    assert(readArmStatusFlag(multiply, ArmStatusFlag::Negative));
    assert(!readArmStatusFlag(multiply, ArmStatusFlag::Zero));
    assert(readArmStatusFlag(multiply, ArmStatusFlag::Carry));
    assert(readArmStatusFlag(multiply, ArmStatusFlag::Overflow));

    // A failed condition on MLA must preserve the destination and CPSR.
    writeArmStatusFlag(multiply, ArmStatusFlag::Zero, false);
    const ArmCpuState conditionMlaSnapshot = multiply;
    auto skippedMla = executeArmA32Instruction(0x00234291U, CpuTarget::kArm11, multiply);
    assert(skippedMla.execution_status == ArmExecutionStatus::kConditionFailed);
    assert(multiply.registers == conditionMlaSnapshot.registers &&
           multiply.cpsr == conditionMlaSnapshot.cpsr);

    // A failed A32 EQ condition must leave multiply state untouched when Z is clear.
    // The preceding zero-result MULS set Z, so explicitly clear it first.
    writeArmStatusFlag(multiply, ArmStatusFlag::Zero, false);
    multiply.registers[0] = 0xA5A5A5A5U;
    const ArmCpuState conditionSnapshot = multiply;
    auto skippedMul = executeArmA32Instruction(0x00000291U, CpuTarget::kArm11, multiply); // MUL(EQ)
    assert(skippedMul.execution_status == ArmExecutionStatus::kConditionFailed);
    assert(multiply.registers == conditionSnapshot.registers && multiply.cpsr == conditionSnapshot.cpsr);

    // Invalid multiply register combinations are rejected without mutation.
    const ArmCpuState multiplySnapshot = multiply;
    auto badMul = executeArmA32Instruction(0xE00F0291U, CpuTarget::kArm11, multiply); // Rd=PC
    assert(badMul.execution_status == ArmExecutionStatus::kUnsupportedInstruction);
    assert(multiply.registers == multiplySnapshot.registers && multiply.cpsr == multiplySnapshot.cpsr);

    const auto rejectMulWithoutMutation = [&](std::uint32_t encoding) {
        const ArmCpuState before = multiply;
        const auto result = executeArmA32Instruction(encoding, CpuTarget::kArm11, multiply);
        assert(result.execution_status == ArmExecutionStatus::kUnsupportedInstruction);
        assert(multiply.registers == before.registers && multiply.cpsr == before.cpsr);
    };
    rejectMulWithoutMutation(0xE0010291U); // MUL with Rd == Rm
    rejectMulWithoutMutation(0xE0110291U); // MUL with reserved Rn field set
    rejectMulWithoutMutation(0xE02F4291U); // MLA with Rn == PC

    // A32 long multiply: unsigned, signed, and accumulate variants.
    ArmCpuState longMultiply{};
    longMultiply.registers[2] = 0xFFFFFFFFU;
    longMultiply.registers[3] = 2U;
    auto umull = executeArmA32Instruction(0xE0810392U, CpuTarget::kArm9, longMultiply); // UMULL r1,r0,r2,r3
    assert(umull.execution_status == ArmExecutionStatus::kExecuted);
    assert(longMultiply.registers[0] == 0xFFFFFFFEU);
    assert(longMultiply.registers[1] == 1U);

    longMultiply.registers[2] = 0xFFFFFFFFU; // -1
    longMultiply.registers[3] = 2U;
    auto smull = executeArmA32Instruction(0xE0C10392U, CpuTarget::kArm11, longMultiply); // SMULL
    assert(smull.execution_status == ArmExecutionStatus::kExecuted);
    assert(longMultiply.registers[0] == 0xFFFFFFFEU);
    assert(longMultiply.registers[1] == 0xFFFFFFFFU);

    longMultiply.registers[2] = 2U;
    longMultiply.registers[3] = 3U;
    longMultiply.registers[1] = 1U;
    longMultiply.registers[0] = 0U;
    auto umlal = executeArmA32Instruction(0xE0A10392U, CpuTarget::kArm9, longMultiply); // UMLAL
    assert(umlal.execution_status == ArmExecutionStatus::kExecuted);
    assert(longMultiply.registers[0] == 6U && longMultiply.registers[1] == 1U);

    writeArmStatusFlag(longMultiply, ArmStatusFlag::Carry, true);
    writeArmStatusFlag(longMultiply, ArmStatusFlag::Overflow, true);
    longMultiply.registers[2] = 0U;
    auto smulls = executeArmA32Instruction(0xE0D10392U, CpuTarget::kArm11, longMultiply); // SMULLS
    assert(smulls.execution_status == ArmExecutionStatus::kExecuted);
    assert(readArmStatusFlag(longMultiply, ArmStatusFlag::Zero));
    assert(readArmStatusFlag(longMultiply, ArmStatusFlag::Carry));
    assert(readArmStatusFlag(longMultiply, ArmStatusFlag::Overflow));

    // SMLAL accumulates a signed product into the existing 64-bit pair.
    longMultiply.registers[2] = 0xFFFFFFFFU; // -1
    longMultiply.registers[3] = 2U;
    longMultiply.registers[1] = 0U;
    longMultiply.registers[0] = 10U;
    auto smlal = executeArmA32Instruction(0xE0E10392U, CpuTarget::kArm11, longMultiply);
    assert(smlal.execution_status == ArmExecutionStatus::kExecuted);
    assert(longMultiply.registers[0] == 8U && longMultiply.registers[1] == 0U);

    // A failed condition must not alter either destination register.
    writeArmStatusFlag(longMultiply, ArmStatusFlag::Zero, false);
    const auto longBeforeSkip = longMultiply;
    auto skippedLong = executeArmA32Instruction(0x00810392U, CpuTarget::kArm9, longMultiply); // UMULL(EQ)
    assert(skippedLong.execution_status == ArmExecutionStatus::kConditionFailed);
    assert(longMultiply.registers == longBeforeSkip.registers &&
           longMultiply.cpsr == longBeforeSkip.cpsr);

    const ArmCpuState longSnapshot = longMultiply;
    auto badLong = executeArmA32Instruction(0xE08F0392U, CpuTarget::kArm11, longMultiply); // RdHi=PC
    assert(badLong.execution_status == ArmExecutionStatus::kUnsupportedInstruction);
    assert(longMultiply.registers == longSnapshot.registers && longMultiply.cpsr == longSnapshot.cpsr);

    // Long-multiply destination/source alias restrictions must be atomic.
    const auto rejectLongWithoutMutation = [&](std::uint32_t encoding) {
        const ArmCpuState before = longMultiply;
        const auto result = executeArmA32Instruction(encoding, CpuTarget::kArm11, longMultiply);
        assert(result.execution_status == ArmExecutionStatus::kUnsupportedInstruction);
        assert(longMultiply.registers == before.registers && longMultiply.cpsr == before.cpsr);
    };
    rejectLongWithoutMutation(0xE0800392U); // RdHi == RdLo
    rejectLongWithoutMutation(0xE0820392U); // RdHi == Rm
    rejectLongWithoutMutation(0xE0812392U); // RdLo == Rm
    rejectLongWithoutMutation(0xE0810F92U); // Rs == PC

    // Long multiply edge cases: carry from the low accumulator word and N flag.
    ArmCpuState longEdges{};
    longEdges.registers[2] = 1U;
    longEdges.registers[3] = 1U;
    longEdges.registers[1] = 0U;
    longEdges.registers[0] = 0xFFFFFFFFU;
    auto carryUmlal = executeArmA32Instruction(
            0xE0A10392U, CpuTarget::kArm9, longEdges); // UMLAL r1,r0,r2,r3
    assert(carryUmlal.execution_status == ArmExecutionStatus::kExecuted);
    assert(longEdges.registers[0] == 0U && longEdges.registers[1] == 1U);

    longEdges.registers[2] = 0xFFFFFFFFU;
    longEdges.registers[3] = 0xFFFFFFFFU;
    auto negativeUmulls = executeArmA32Instruction(
            0xE0910392U, CpuTarget::kArm11, longEdges); // UMULLS r1,r0,r2,r3
    assert(negativeUmulls.execution_status == ArmExecutionStatus::kExecuted);
    assert(longEdges.registers[0] == 1U && longEdges.registers[1] == 0xFFFFFFFEU);
    assert(readArmStatusFlag(longEdges, ArmStatusFlag::Negative));
    assert(!readArmStatusFlag(longEdges, ArmStatusFlag::Zero));

    std::uint32_t value = 0U;
    assert(readArmRegister(state, 0U, value) && value == 12U);

    // Both processor profiles route through the validated profile-aware decoder.
    ArmCpuState arm9State{};
    writeArmRegister(arm9State, 1U, 7U);
    writeArmRegister(arm9State, 2U, 5U);
    const auto arm9Add = executeArmA32Instruction(
            0xE0810002U, CpuTarget::kArm9, arm9State);
    assert(arm9Add.decode_status == ArmDecodeStatus::kDecoded);
    assert(arm9Add.execution_status == ArmExecutionStatus::kExecuted);
    assert(arm9Add.value == 12U && arm9State.registers[0] == 12U);

    const ArmInstructionStepResult compare =
            executeArmA32Instruction(0xE350000CU, CpuTarget::kArm11, state);
    assert(compare.decode_status == ArmDecodeStatus::kDecoded);
    assert(compare.execution_status == ArmExecutionStatus::kExecuted);
    assert(readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));

    writeArmStatusFlag(state, ArmStatusFlag::Zero, false);
    const std::uint32_t before = state.registers[4U];
    const ArmInstructionStepResult skipped =
            executeArmA32Instruction(0x03A04009U, CpuTarget::kArm11, state);
    assert(skipped.decode_status == ArmDecodeStatus::kDecoded);
    assert(skipped.execution_status == ArmExecutionStatus::kConditionFailed);
    assert(state.registers[4U] == before);

    const ArmInstructionStepResult unsupported =
            executeArmA32Instruction(0xE0810002U, CpuTarget::kUnknown, state);
    assert(unsupported.decode_status == ArmDecodeStatus::kUnsupportedTarget);
    assert(unsupported.execution_status == ArmExecutionStatus::kInvalidInstruction);
    assert(state.registers[0U] == 12U);

    // A failed condition or unsupported target must not mutate any register or CPSR.
    const ArmCpuState snapshot = state;
    const auto skippedAgain = executeArmA32Instruction(0x03A04009U, CpuTarget::kArm11, state);
    assert(skippedAgain.execution_status == ArmExecutionStatus::kConditionFailed);
    for (unsigned i = 0; i < 16U; ++i) assert(state.registers[i] == snapshot.registers[i]);
    assert(state.cpsr == snapshot.cpsr);
    const auto rejected = executeArmA32Instruction(0xE0810002U, CpuTarget::kUnknown, state);
    assert(rejected.decode_status == ArmDecodeStatus::kUnsupportedTarget);
    for (unsigned i = 0; i < 16U; ++i) assert(state.registers[i] == snapshot.registers[i]);
    assert(state.cpsr == snapshot.cpsr);

    // Invalid condition and unsupported instruction formats must be atomic too.
    const auto invalidCondition = executeArmA32Instruction(0xF0810002U, CpuTarget::kArm11, state);
    assert(invalidCondition.decode_status == ArmDecodeStatus::kInvalidCondition);
    assert(invalidCondition.execution_status == ArmExecutionStatus::kInvalidInstruction);
    for (unsigned i = 0; i < 16U; ++i) assert(state.registers[i] == snapshot.registers[i]);
    assert(state.cpsr == snapshot.cpsr);
    const auto unsupportedFormat = executeArmA32Instruction(0xE8000000U, CpuTarget::kArm11, state);
    assert(unsupportedFormat.decode_status == ArmDecodeStatus::kUnsupportedEncoding);
    assert(unsupportedFormat.execution_status == ArmExecutionStatus::kInvalidInstruction);
    for (unsigned i = 0; i < 16U; ++i) assert(state.registers[i] == snapshot.registers[i]);
    assert(state.cpsr == snapshot.cpsr);

    // Unsupported PC operands must not partially update architectural state.
    const std::uint32_t pcOperands[] = {
        0xE3A0F001U, // MOV pc, #1
        0xE28F0001U, // ADD r0, pc, #1
        0xE1A0000FU, // MOV r0, pc
        0xE1A00F12U  // MOV r0, r2, LSL pc
    };
    for (const auto word : pcOperands) {
        const auto result = executeArmA32Instruction(word, CpuTarget::kArm11, state);
        assert(result.decode_status == ArmDecodeStatus::kDecoded);
        assert(result.execution_status == ArmExecutionStatus::kUnsupportedInstruction);
        for (unsigned i = 0; i < 16U; ++i) assert(state.registers[i] == snapshot.registers[i]);
        assert(state.cpsr == snapshot.cpsr);
    }

    // A32 arithmetic must propagate carry between consecutive instructions.
    ArmCpuState chain{};
    writeArmRegister(chain, 1U, 0xFFFFFFFFU);
    writeArmRegister(chain, 2U, 1U);
    auto first = executeArmA32Instruction(0xE0910002U, CpuTarget::kArm11, chain); // ADDS
    assert(first.execution_status == ArmExecutionStatus::kExecuted && first.value == 0U);
    assert(readArmStatusFlag(chain, ArmStatusFlag::Carry));
    assert(readArmStatusFlag(chain, ArmStatusFlag::Zero));
    auto second = executeArmA32Instruction(0xE2B03000U, CpuTarget::kArm11, chain); // ADCS
    assert(second.execution_status == ArmExecutionStatus::kExecuted && second.value == 1U);
    assert(!readArmStatusFlag(chain, ArmStatusFlag::Carry));
    assert(!readArmStatusFlag(chain, ArmStatusFlag::Zero));
    auto third = executeArmA32Instruction(0xE2D34000U, CpuTarget::kArm11, chain); // SBCS
    assert(third.execution_status == ArmExecutionStatus::kExecuted && third.value == 0U);
    assert(readArmStatusFlag(chain, ArmStatusFlag::Carry));
    assert(readArmStatusFlag(chain, ArmStatusFlag::Zero));

    // A32 instructions must not execute while CPSR selects Thumb.
    ArmCpuState thumb{};
    writeArmInstructionSetState(thumb, ArmInstructionSetState::kThumb);
    const ArmCpuState thumbSnapshot = thumb;
    const auto thumbRejected = executeArmA32Instruction(0xE3A00001U, CpuTarget::kArm11, thumb);
    assert(thumbRejected.decode_status == ArmDecodeStatus::kDecoded);
    assert(thumbRejected.execution_status == ArmExecutionStatus::kUnsupportedInstruction);
    assert(thumb.registers == thumbSnapshot.registers && thumb.cpsr == thumbSnapshot.cpsr);
    writeArmInstructionSetState(thumb, ArmInstructionSetState::kA32);
    const auto resumed = executeArmA32Instruction(0xE3A00001U, CpuTarget::kArm11, thumb);
    assert(resumed.execution_status == ArmExecutionStatus::kExecuted && thumb.registers[0] == 1U);

    // B/BL use the current instruction address in R15 (architectural PC + 8).
    ArmCpuState branchState{};
    branchState.registers[15] = 0x1000U;
    const auto b = executeArmA32Instruction(0xEA000001U, CpuTarget::kArm11, branchState);
    assert(b.execution_status == ArmExecutionStatus::kExecuted);
    assert(branchState.registers[15] == 0x100CU && branchState.registers[14] == 0U);
    const auto byteLoaded = executeArmA32Instruction(0xEBFFFFFEU, CpuTarget::kArm11, branchState);
    assert(byteLoaded.execution_status == ArmExecutionStatus::kExecuted);
    assert(branchState.registers[15] == 0x100CU && branchState.registers[14] == 0x1010U);
    const ArmCpuState branchSnapshot = branchState;
    const auto notTaken = executeArmA32Instruction(0x0B000000U, CpuTarget::kArm11, branchState);
    assert(notTaken.execution_status == ArmExecutionStatus::kConditionFailed);
    assert(branchState.registers == branchSnapshot.registers && branchState.cpsr == branchSnapshot.cpsr);
    writeArmInstructionSetState(branchState, ArmInstructionSetState::kThumb);
    const ArmCpuState branchThumb = branchState;
    const auto noThumb = executeArmA32Instruction(0xEA000000U, CpuTarget::kArm11, branchState);
    assert(noThumb.execution_status == ArmExecutionStatus::kUnsupportedInstruction);
    assert(branchState.registers == branchThumb.registers && branchState.cpsr == branchThumb.cpsr);

    // BX exchanges instruction sets using the low bit of Rm.
    ArmCpuState bx{};
    bx.registers[3] = 0x2001U;
    const auto toThumb = executeArmA32Instruction(0xE12FFF13U, CpuTarget::kArm11, bx);
    assert(toThumb.execution_status == ArmExecutionStatus::kExecuted);
    assert(bx.registers[15] == 0x2000U);
    assert(readArmInstructionSetState(bx) == ArmInstructionSetState::kThumb);
    assert(bx.registers[14] == 0U);

    ArmCpuState arm{};
    arm.registers[3] = 0x3000U;
    const auto toArm = executeArmA32Instruction(0xE12FFF13U, CpuTarget::kArm9, arm);
    assert(toArm.execution_status == ArmExecutionStatus::kExecuted);
    assert(arm.registers[15] == 0x3000U);
    assert(readArmInstructionSetState(arm) == ArmInstructionSetState::kA32);
    arm.registers[3] = 0x3002U;
    const ArmCpuState wordUnaligned = arm;
    const auto rejectedBx = executeArmA32Instruction(0xE12FFF13U, CpuTarget::kArm11, arm);
    assert(rejectedBx.execution_status == ArmExecutionStatus::kUnsupportedInstruction);
    assert(arm.registers == wordUnaligned.registers && arm.cpsr == wordUnaligned.cpsr);

    // BLX LR must read the old LR before storing the return address.
    ArmCpuState blx{};
    blx.registers[15] = 0x1000U;
    blx.registers[14] = 0x4001U;
    const auto linked = executeArmA32Instruction(0xE12FFF3EU, CpuTarget::kArm11, blx);
    assert(linked.execution_status == ArmExecutionStatus::kExecuted);
    assert(blx.registers[15] == 0x4000U && blx.registers[14] == 0x1005U);
    assert(readArmInstructionSetState(blx) == ArmInstructionSetState::kThumb);

    ArmCpuState blxSkipped{};
    blxSkipped.registers[3] = 0x2000U;
    const ArmCpuState blxSnapshot = blxSkipped;
    const auto skippedLink = executeArmA32Instruction(0x012FFF33U, CpuTarget::kArm9, blxSkipped);
    assert(skippedLink.execution_status == ArmExecutionStatus::kConditionFailed);
    assert(blxSkipped.registers == blxSnapshot.registers && blxSkipped.cpsr == blxSnapshot.cpsr);

    const auto armLink = executeArmA32Instruction(0xE12FFF33U, CpuTarget::kArm9, blxSkipped);
    assert(armLink.execution_status == ArmExecutionStatus::kExecuted);
    assert(blxSkipped.registers[15] == 0x2000U && blxSkipped.registers[14] == 4U);
    assert(readArmInstructionSetState(blxSkipped) == ArmInstructionSetState::kA32);

    // BLX immediate: H supplies bit 1, and the signed offset may be negative.
    ArmCpuState immediate{};
    immediate.registers[15] = 0x1000U;
    const auto halfword = executeArmA32Instruction(0xFB000001U, CpuTarget::kArm11, immediate);
    assert(halfword.execution_status == ArmExecutionStatus::kExecuted);
    assert(immediate.registers[15] == 0x100EU && immediate.registers[14] == 0x1005U);
    assert(readArmInstructionSetState(immediate) == ArmInstructionSetState::kThumb);
    const ArmCpuState immediateThumb = immediate;
    const auto rejectedImmediate = executeArmA32Instruction(0xFA000000U, CpuTarget::kArm11, immediate);
    assert(rejectedImmediate.execution_status == ArmExecutionStatus::kUnsupportedInstruction);
    assert(immediate.registers == immediateThumb.registers && immediate.cpsr == immediateThumb.cpsr);
    writeArmInstructionSetState(immediate, ArmInstructionSetState::kA32);
    immediate.registers[15] = 0x2000U;
    const auto backwards = executeArmA32Instruction(0xFAFFFFFEU, CpuTarget::kArm9, immediate);
    assert(backwards.execution_status == ArmExecutionStatus::kExecuted);
    assert(immediate.registers[15] == 0x2000U && immediate.registers[14] == 0x2005U);
    assert(readArmInstructionSetState(immediate) == ArmInstructionSetState::kThumb);

    // Thumb B: forward, backward, wrong mode and unsupported encoding.
    ArmCpuState tb{};
    writeArmInstructionSetState(tb, ArmInstructionSetState::kThumb);
    tb.registers[15] = 0x1000U;
    auto tf = executeArmThumbBranch(0xE001U, CpuTarget::kArm11, tb);
    assert(tf.execution_status == ArmExecutionStatus::kExecuted && tb.registers[15] == 0x1006U);
    auto tr = executeArmThumbBranch(0xE7FDU, CpuTarget::kArm9, tb);
    assert(tr.execution_status == ArmExecutionStatus::kExecuted && tb.registers[15] == 0x1004U);
    const ArmCpuState ts = tb;
    auto invalidThumb = executeArmThumbBranch(0xD000U, CpuTarget::kArm11, tb);
    assert(invalidThumb.decode_status == ArmDecodeStatus::kUnsupportedEncoding);
    assert(tb.registers == ts.registers && tb.cpsr == ts.cpsr);
    writeArmInstructionSetState(tb, ArmInstructionSetState::kA32);
    const ArmCpuState as = tb;
    auto wrongMode = executeArmThumbBranch(0xE000U, CpuTarget::kArm11, tb);
    assert(wrongMode.execution_status == ArmExecutionStatus::kUnsupportedInstruction);
    assert(tb.registers == as.registers && tb.cpsr == as.cpsr);

    // Thumb conditional branches: EQ taken, NE skipped, signed offset.
    ArmCpuState cb{};
    writeArmInstructionSetState(cb, ArmInstructionSetState::kThumb);
    writeArmStatusFlag(cb, ArmStatusFlag::Zero, true);
    cb.registers[15] = 0x1000U;
    const auto eq = executeArmThumbConditionalBranch(0xD001U, CpuTarget::kArm11, cb);
    assert(eq.execution_status == ArmExecutionStatus::kExecuted && cb.registers[15] == 0x1006U);
    const ArmCpuState cbSnapshot = cb;
    const auto ne = executeArmThumbConditionalBranch(0xD101U, CpuTarget::kArm11, cb);
    assert(ne.execution_status == ArmExecutionStatus::kConditionFailed);
    assert(cb.registers == cbSnapshot.registers && cb.cpsr == cbSnapshot.cpsr);
    const auto back = executeArmThumbConditionalBranch(0xD0FDU, CpuTarget::kArm9, cb);
    assert(back.execution_status == ArmExecutionStatus::kExecuted && cb.registers[15] == 0x1004U);
    const ArmCpuState reservedSnapshot = cb;
    for (const auto word : {0xDE00U, 0xDF00U}) {
        const auto reserved = executeArmThumbConditionalBranch(static_cast<std::uint16_t>(word), CpuTarget::kArm11, cb);
        assert(reserved.decode_status == ArmDecodeStatus::kUnsupportedEncoding);
        assert(cb.registers == reservedSnapshot.registers && cb.cpsr == reservedSnapshot.cpsr);
    }
    const auto unknown = executeArmThumbConditionalBranch(0xD000U, CpuTarget::kUnknown, cb);
    assert(unknown.decode_status == ArmDecodeStatus::kUnsupportedTarget);
    assert(cb.registers == reservedSnapshot.registers && cb.cpsr == reservedSnapshot.cpsr);


    // Thumb BX and BLX register: switch state and preserve the old LR target.
    ArmCpuState exchange{};
    writeArmInstructionSetState(exchange, ArmInstructionSetState::kThumb);
    exchange.registers[15] = 0x1000U;
    exchange.registers[3] = 0x2000U;
    auto bxThumb = executeArmThumbExchange(0x4718U, CpuTarget::kArm9, exchange);
    assert(bxThumb.execution_status == ArmExecutionStatus::kExecuted);
    assert(exchange.registers[15] == 0x2000U && exchange.registers[14] == 0U);
    assert(readArmInstructionSetState(exchange) == ArmInstructionSetState::kA32);
    writeArmInstructionSetState(exchange, ArmInstructionSetState::kThumb);
    exchange.registers[15] = 0x1000U;
    exchange.registers[14] = 0x3001U;
    auto blxThumb = executeArmThumbExchange(0x47F0U, CpuTarget::kArm11, exchange);
    assert(blxThumb.execution_status == ArmExecutionStatus::kExecuted);
    assert(exchange.registers[15] == 0x3000U && exchange.registers[14] == 0x1003U);
    assert(readArmInstructionSetState(exchange) == ArmInstructionSetState::kThumb);
    exchange.registers[3] = 0x4002U;
    const ArmCpuState exchangeSnapshot = exchange;
    auto badExchange = executeArmThumbExchange(0x4718U, CpuTarget::kArm11, exchange);
    assert(badExchange.execution_status == ArmExecutionStatus::kUnsupportedInstruction);
    assert(exchange.registers == exchangeSnapshot.registers && exchange.cpsr == exchangeSnapshot.cpsr);
    auto reservedExchange = executeArmThumbExchange(0x4719U, CpuTarget::kArm11, exchange);
    assert(reservedExchange.decode_status == ArmDecodeStatus::kUnsupportedEncoding);
    assert(exchange.registers == exchangeSnapshot.registers && exchange.cpsr == exchangeSnapshot.cpsr);


    // Thumb immediate MOVS, ADDS, CMP, SUBS and flag preservation.
    ArmCpuState ti{};
    writeArmInstructionSetState(ti, ArmInstructionSetState::kThumb);
    writeArmStatusFlag(ti, ArmStatusFlag::Carry, true);
    writeArmStatusFlag(ti, ArmStatusFlag::Overflow, true);
    ti.registers[15] = 0x1000U;
    auto movi = executeArmThumbImmediate(0x20FFU, CpuTarget::kArm11, ti);
    assert(movi.execution_status == ArmExecutionStatus::kExecuted && ti.registers[0] == 255U);
    assert(readArmStatusFlag(ti, ArmStatusFlag::Carry) && readArmStatusFlag(ti, ArmStatusFlag::Overflow));
    auto addi = executeArmThumbImmediate(0x3001U, CpuTarget::kArm11, ti);
    assert(addi.execution_status == ArmExecutionStatus::kExecuted && ti.registers[0] == 256U);
    assert(!readArmStatusFlag(ti, ArmStatusFlag::Carry));
    auto cmpi = executeArmThumbImmediate(0x2801U, CpuTarget::kArm9, ti);
    assert(cmpi.value == 255U && ti.registers[0] == 256U);
    auto subi = executeArmThumbImmediate(0x3801U, CpuTarget::kArm9, ti);
    assert(subi.value == 255U && ti.registers[0] == 255U);
    assert(ti.registers[15] == 0x1000U);
    const ArmCpuState tiSnapshot = ti;
    auto invalidTi = executeArmThumbImmediate(0x4000U, CpuTarget::kArm11, ti);
    assert(invalidTi.decode_status == ArmDecodeStatus::kUnsupportedEncoding);
    assert(ti.registers == tiSnapshot.registers && ti.cpsr == tiSnapshot.cpsr);

    // Thumb register ALU: arithmetic, comparison, logical operations and shifts.
    ArmCpuState ta{};
    writeArmInstructionSetState(ta, ArmInstructionSetState::kThumb);
    ta.registers[0] = 0xFFFFFFFFU;
    ta.registers[1] = 1U;
    auto sum = executeArmThumbAlu(0x4148U, CpuTarget::kArm11, ta); // ADC r0,r1
    assert(sum.execution_status == ArmExecutionStatus::kExecuted && ta.registers[0] == 0U);
    assert(readArmStatusFlag(ta, ArmStatusFlag::Carry) && readArmStatusFlag(ta, ArmStatusFlag::Zero));
    ta.registers[0] = 7U;
    auto cmp = executeArmThumbAlu(0x4288U, CpuTarget::kArm9, ta);
    assert(cmp.value == 6U && ta.registers[0] == 7U);
    auto bit = executeArmThumbAlu(0x4008U, CpuTarget::kArm11, ta);
    assert(bit.value == 1U && ta.registers[0] == 1U);
    ta.registers[1] = 32U;
    auto shift = executeArmThumbAlu(0x4088U, CpuTarget::kArm11, ta);
    assert(shift.value == 0U && readArmStatusFlag(ta, ArmStatusFlag::Carry));
    const ArmCpuState taSnapshot = ta;
    auto badAlu = executeArmThumbAlu(0x2000U, CpuTarget::kArm11, ta);
    assert(badAlu.decode_status == ArmDecodeStatus::kUnsupportedEncoding);
    assert(ta.registers == taSnapshot.registers && ta.cpsr == taSnapshot.cpsr);

    // Thumb immediate shifts: zero encoding, sign extension and carry.
    ArmCpuState si{};
    writeArmInstructionSetState(si, ArmInstructionSetState::kThumb);
    writeArmStatusFlag(si, ArmStatusFlag::Carry, true);
    writeArmStatusFlag(si, ArmStatusFlag::Overflow, true);
    si.registers[1] = 0x80000001U;
    auto lsl0 = executeArmThumbShiftImmediate(0x0008U, CpuTarget::kArm11, si);
    assert(lsl0.value == 0x80000001U && readArmStatusFlag(si, ArmStatusFlag::Carry));
    auto lsr32 = executeArmThumbShiftImmediate(0x0808U, CpuTarget::kArm9, si);
    assert(lsr32.value == 0U && readArmStatusFlag(si, ArmStatusFlag::Carry));
    assert(readArmStatusFlag(si, ArmStatusFlag::Zero));
    auto asr32 = executeArmThumbShiftImmediate(0x1008U, CpuTarget::kArm11, si);
    assert(asr32.value == 0xFFFFFFFFU && readArmStatusFlag(si, ArmStatusFlag::Negative));
    assert(readArmStatusFlag(si, ArmStatusFlag::Overflow));
    auto lsl1 = executeArmThumbShiftImmediate(0x0048U, CpuTarget::kArm11, si);
    assert(lsl1.value == 2U && readArmStatusFlag(si, ArmStatusFlag::Carry));
    const ArmCpuState siSnapshot = si;
    auto invalidShift = executeArmThumbShiftImmediate(0x1800U, CpuTarget::kArm11, si);
    assert(invalidShift.decode_status == ArmDecodeStatus::kUnsupportedEncoding);
    assert(si.registers == siSnapshot.registers && si.cpsr == siSnapshot.cpsr);

    // Thumb three-operand ADD/SUB: register and immediate forms.
    ArmCpuState thumbThree{};
    writeArmInstructionSetState(thumbThree, ArmInstructionSetState::kThumb);
    thumbThree.registers[1] = 0x7FFFFFFFU;
    thumbThree.registers[2] = 1U;
    auto tadd = executeArmThumbAddSubtract(0x1888U, CpuTarget::kArm11, thumbThree);
    assert(tadd.value == 0x80000000U && thumbThree.registers[0] == tadd.value);
    assert(readArmStatusFlag(thumbThree, ArmStatusFlag::Overflow));
    assert(!readArmStatusFlag(thumbThree, ArmStatusFlag::Carry));
    auto tsub = executeArmThumbAddSubtract(0x1A88U, CpuTarget::kArm9, thumbThree);
    assert(tsub.value == 0x7FFFFFFEU && readArmStatusFlag(thumbThree, ArmStatusFlag::Carry));
    auto tiadd = executeArmThumbAddSubtract(0x1C48U, CpuTarget::kArm11, thumbThree);
    assert(tiadd.value == 0x80000000U && readArmStatusFlag(thumbThree, ArmStatusFlag::Overflow));
    auto tisub = executeArmThumbAddSubtract(0x1E48U, CpuTarget::kArm11, thumbThree);
    assert(tisub.value == 0x7FFFFFFEU);
    const ArmCpuState tsSnapshot = thumbThree;
    auto bad = executeArmThumbAddSubtract(0x2000U, CpuTarget::kArm11, thumbThree);
    assert(bad.decode_status == ArmDecodeStatus::kUnsupportedEncoding);
    assert(thumbThree.registers == tsSnapshot.registers && thumbThree.cpsr == tsSnapshot.cpsr);

    // High-register MOV, ADD and CMP.
    ArmCpuState hi{};
    writeArmInstructionSetState(hi, ArmInstructionSetState::kThumb);
    hi.registers[8] = 9U;
    hi.registers[1] = 4U;
    auto hm = executeArmThumbHighRegister(0x4640U, CpuTarget::kArm11, hi);
    assert(hm.value == 9U && hi.registers[0] == 9U);
    auto ha = executeArmThumbHighRegister(0x4480U, CpuTarget::kArm11, hi);
    assert(ha.value == 18U && hi.registers[8] == 18U);
    auto hc = executeArmThumbHighRegister(0x4588U, CpuTarget::kArm9, hi);
    assert(hc.value == 14U && hi.registers[8] == 18U);
    hi.registers[15] = 0x1000U;
    hi.registers[0] = 0x2001U;
    auto hp = executeArmThumbHighRegister(0x4687U, CpuTarget::kArm11, hi);
    assert(hp.value == 0x2000U && hi.registers[15] == 0x2000U);

    // Thumb PC-relative literal load, aligned PC and failed bus read.
    ArmCpuState lit{};
    writeArmInstructionSetState(lit, ArmInstructionSetState::kThumb);
    lit.registers[15] = 0x1002U;
    auto reader = [](void*, std::uint32_t address, std::uint32_t& value) noexcept {
        if (address != 0x1010U) return false;
        value = 0x12345678U;
        return true;
    };
    auto loaded = executeArmThumbLiteralLoad(0x4903U, CpuTarget::kArm11, lit, reader, nullptr);
    assert(loaded.execution_status == ArmExecutionStatus::kExecuted);
    assert(lit.registers[1] == 0x12345678U && lit.registers[15] == 0x1002U);
    const ArmCpuState litSnapshot = lit;
    auto failed = executeArmThumbLiteralLoad(0x4904U, CpuTarget::kArm11, lit, reader, nullptr);
    assert(failed.execution_status == ArmExecutionStatus::kUnsupportedInstruction);
    assert(lit.registers == litSnapshot.registers && lit.cpsr == litSnapshot.cpsr);

    // Thumb immediate word store/load and rejected wordUnaligned access.
    struct WordBus { std::uint32_t value; } bus{0U};
    auto wr = [](void* ctx, std::uint32_t addr, std::uint32_t value) noexcept {
        if (addr != 0x1004U) return false;
        static_cast<WordBus*>(ctx)->value = value;
        return true;
    };
    auto rd = [](void* ctx, std::uint32_t addr, std::uint32_t& value) noexcept {
        if (addr != 0x1004U) return false;
        value = static_cast<WordBus*>(ctx)->value;
        return true;
    };
    ArmCpuState mem{};
    writeArmInstructionSetState(mem, ArmInstructionSetState::kThumb);
    mem.registers[1] = 0x1000U;
    mem.registers[0] = 0xABCDEF01U;
    auto stored = executeArmThumbWordTransfer(0x6048U, CpuTarget::kArm11, mem, rd, wr, &bus);
    assert(stored.execution_status == ArmExecutionStatus::kExecuted && bus.value == 0xABCDEF01U);
    auto fetched = executeArmThumbWordTransfer(0x684AU, CpuTarget::kArm9, mem, rd, wr, &bus);
    assert(fetched.execution_status == ArmExecutionStatus::kExecuted && mem.registers[2] == bus.value);
    mem.registers[1] = 0x1001U;
    const ArmCpuState memSnapshot = mem;
    auto thumbWordUnaligned = executeArmThumbWordTransfer(0x684AU, CpuTarget::kArm11, mem, rd, wr, &bus);
    assert(thumbWordUnaligned.execution_status == ArmExecutionStatus::kUnsupportedInstruction);
    assert(mem.registers == memSnapshot.registers && mem.cpsr == memSnapshot.cpsr);

    // Thumb byte store/load: thumbWordUnaligned byte address, truncation and zero extension.
    struct ByteBus { std::uint8_t value; } byteBus{0U};
    auto bw = [](void* ctx, std::uint32_t addr, std::uint8_t value) noexcept {
        if (addr != 0x1003U) return false;
        static_cast<ByteBus*>(ctx)->value = value;
        return true;
    };
    auto br = [](void* ctx, std::uint32_t addr, std::uint8_t& value) noexcept {
        if (addr != 0x1003U) return false;
        value = static_cast<ByteBus*>(ctx)->value;
        return true;
    };
    ArmCpuState bytes{};
    writeArmInstructionSetState(bytes, ArmInstructionSetState::kThumb);
    bytes.registers[1] = 0x1000U;
    bytes.registers[0] = 0x123456ABU;
    auto bs = executeArmThumbByteTransfer(0x70C8U, CpuTarget::kArm11, bytes, br, bw, &byteBus);
    assert(bs.execution_status == ArmExecutionStatus::kExecuted && byteBus.value == 0xABU);
    auto thumbByteLoaded = executeArmThumbByteTransfer(0x78CAU, CpuTarget::kArm9, bytes, br, bw, &byteBus);
    assert(thumbByteLoaded.execution_status == ArmExecutionStatus::kExecuted && bytes.registers[2] == 0xABU);
    const ArmCpuState byteSnapshot = bytes;
    auto bf = executeArmThumbByteTransfer(0x7902U, CpuTarget::kArm11, bytes, br, bw, &byteBus);
    assert(bf.execution_status == ArmExecutionStatus::kUnsupportedInstruction);
    assert(bytes.registers == byteSnapshot.registers && bytes.cpsr == byteSnapshot.cpsr);

    // Thumb halfword transfers: truncation, zero extension, alignment and bus failure.
    struct HalfBus { std::uint16_t value; } halfBus{0U};
    auto hw = [](void* ctx, std::uint32_t addr, std::uint16_t value) noexcept {
        if (addr != 0x1006U) return false;
        static_cast<HalfBus*>(ctx)->value = value;
        return true;
    };
    auto hr = [](void* ctx, std::uint32_t addr, std::uint16_t& value) noexcept {
        if (addr != 0x1006U) return false;
        value = static_cast<HalfBus*>(ctx)->value;
        return true;
    };
    ArmCpuState half{};
    writeArmInstructionSetState(half, ArmInstructionSetState::kThumb);
    half.registers[1] = 0x1000U;
    half.registers[0] = 0x1234ABCDU;
    auto hs = executeArmThumbHalfwordTransfer(0x80C8U, CpuTarget::kArm11, half, hr, hw, &halfBus);
    assert(hs.execution_status == ArmExecutionStatus::kExecuted && halfBus.value == 0xABCDU);
    auto hl = executeArmThumbHalfwordTransfer(0x88CAU, CpuTarget::kArm9, half, hr, hw, &halfBus);
    assert(hl.execution_status == ArmExecutionStatus::kExecuted && half.registers[2] == 0xABCDU);
    const ArmCpuState halfSnapshot = half;
    auto hf = executeArmThumbHalfwordTransfer(0x8902U, CpuTarget::kArm11, half, hr, hw, &halfBus);
    assert(hf.execution_status == ArmExecutionStatus::kUnsupportedInstruction);
    assert(half.registers == halfSnapshot.registers && half.cpsr == halfSnapshot.cpsr);
    half.registers[1] = 0x1001U;
    const ArmCpuState oddSnapshot = half;
    auto ho = executeArmThumbHalfwordTransfer(0x88CAU, CpuTarget::kArm11, half, hr, hw, &halfBus);
    assert(ho.execution_status == ArmExecutionStatus::kUnsupportedInstruction);
    assert(half.registers == oddSnapshot.registers && half.cpsr == oddSnapshot.cpsr);
    // Thumb signed loads: negative, positive, alignment and failed reads.
    ArmCpuState signedState{};
    writeArmInstructionSetState(signedState, ArmInstructionSetState::kThumb);
    signedState.registers[1] = 0x1000U;
    signedState.registers[2] = 3U;
    byteBus.value = 0x80U;
    auto sb = executeArmThumbSignedLoad(0x5688U, CpuTarget::kArm11, signedState, br, hr, &byteBus);
    assert(sb.execution_status == ArmExecutionStatus::kExecuted && signedState.registers[0] == 0xFFFFFF80U);
    byteBus.value = 0x7FU;
    sb = executeArmThumbSignedLoad(0x5688U, CpuTarget::kArm9, signedState, br, hr, &byteBus);
    assert(sb.execution_status == ArmExecutionStatus::kExecuted && signedState.registers[0] == 0x7FU);
    signedState.registers[2] = 6U;
    halfBus.value = 0x8001U;
    auto sh = executeArmThumbSignedLoad(0x5E8AU, CpuTarget::kArm11, signedState, br, hr, &halfBus);
    assert(sh.execution_status == ArmExecutionStatus::kExecuted && signedState.registers[2] == 0xFFFF8001U);
    signedState.registers[2] = 1U;
    const ArmCpuState signedSnapshot = signedState;
    sh = executeArmThumbSignedLoad(0x5E8AU, CpuTarget::kArm11, signedState, br, hr, &halfBus);
    assert(sh.execution_status == ArmExecutionStatus::kUnsupportedInstruction);
    assert(signedState.registers == signedSnapshot.registers && signedState.cpsr == signedSnapshot.cpsr);
    sb = executeArmThumbSignedLoad(0x5688U, CpuTarget::kArm11, signedState, br, hr, &byteBus);
    assert(sb.execution_status == ArmExecutionStatus::kUnsupportedInstruction);
    assert(signedState.registers == signedSnapshot.registers && signedState.cpsr == signedSnapshot.cpsr);
    // Register-offset transfers: byte, halfword and word.
    ArmCpuState reg{};
    writeArmInstructionSetState(reg, ArmInstructionSetState::kThumb);
    reg.registers[1] = 0x1000U;
    reg.registers[2] = 4U;
    reg.registers[0] = 0x11223344U;
    auto rs = executeArmThumbRegisterTransfer(0x5088U, CpuTarget::kArm11, reg,
                                               rd, wr, br, bw, hr, hw, &bus);
    assert(rs.execution_status == ArmExecutionStatus::kExecuted && bus.value == 0x11223344U);
    auto rl = executeArmThumbRegisterTransfer(0x588BU, CpuTarget::kArm11, reg,
                                               rd, wr, br, bw, hr, hw, &bus);
    assert(rl.execution_status == ArmExecutionStatus::kExecuted && reg.registers[3] == bus.value);
    reg.registers[2] = 3U;
    rs = executeArmThumbRegisterTransfer(0x5488U, CpuTarget::kArm9, reg,
                                         rd, wr, br, bw, hr, hw, &byteBus);
    assert(rs.execution_status == ArmExecutionStatus::kExecuted && byteBus.value == 0x44U);
    rl = executeArmThumbRegisterTransfer(0x5C8BU, CpuTarget::kArm9, reg,
                                         rd, wr, br, bw, hr, hw, &byteBus);
    assert(rl.execution_status == ArmExecutionStatus::kExecuted && reg.registers[3] == 0x44U);
    reg.registers[2] = 6U;
    rs = executeArmThumbRegisterTransfer(0x5288U, CpuTarget::kArm11, reg,
                                         rd, wr, br, bw, hr, hw, &halfBus);
    assert(rs.execution_status == ArmExecutionStatus::kExecuted && halfBus.value == 0x3344U);
    rl = executeArmThumbRegisterTransfer(0x5A8BU, CpuTarget::kArm11, reg,
                                         rd, wr, br, bw, hr, hw, &halfBus);
    assert(rl.execution_status == ArmExecutionStatus::kExecuted && reg.registers[3] == 0x3344U);
    reg.registers[2] = 1U;
    const ArmCpuState regSnapshot = reg;
    rl = executeArmThumbRegisterTransfer(0x588BU, CpuTarget::kArm11, reg,
                                         rd, wr, br, bw, hr, hw, &bus);
    assert(rl.execution_status == ArmExecutionStatus::kUnsupportedInstruction);
    assert(reg.registers == regSnapshot.registers && reg.cpsr == regSnapshot.cpsr);
    ArmCpuState sp{};
    writeArmInstructionSetState(sp, ArmInstructionSetState::kThumb);
    sp.registers[13] = 0x1000U;
    sp.registers[0] = 0x12345678U;
    const auto flags = sp.cpsr;
    auto ss = executeArmThumbSpTransfer(0x9001U, CpuTarget::kArm11, sp, rd, wr, &bus);
    assert(ss.execution_status == ArmExecutionStatus::kExecuted && bus.value == 0x12345678U);
    auto sl = executeArmThumbSpTransfer(0x9A01U, CpuTarget::kArm9, sp, rd, wr, &bus);
    assert(sl.execution_status == ArmExecutionStatus::kExecuted && sp.registers[2] == 0x12345678U);
    assert(sp.cpsr == flags && sp.registers[13] == 0x1000U);
    sp.registers[13] = 0x1001U;
    const ArmCpuState spSnapshot = sp;
    sl = executeArmThumbSpTransfer(0x9A01U, CpuTarget::kArm11, sp, rd, wr, &bus);
    assert(sl.execution_status == ArmExecutionStatus::kUnsupportedInstruction);
    assert(sp.registers == spSnapshot.registers && sp.cpsr == spSnapshot.cpsr);
    ArmCpuState ag{};
    writeArmInstructionSetState(ag, ArmInstructionSetState::kThumb);
    ag.registers[15] = 0x1002U;
    ag.registers[13] = 0x2000U;
    const auto agFlags = ag.cpsr;
    auto ar = executeArmThumbAddressGenerate(0xA101U, CpuTarget::kArm11, ag);
    assert(ar.execution_status == ArmExecutionStatus::kExecuted && ag.registers[1] == 0x1008U);
    ar = executeArmThumbAddressGenerate(0xAA02U, CpuTarget::kArm9, ag);
    assert(ar.execution_status == ArmExecutionStatus::kExecuted && ag.registers[2] == 0x2008U);
    ar = executeArmThumbAddressGenerate(0xB003U, CpuTarget::kArm11, ag);
    assert(ar.execution_status == ArmExecutionStatus::kExecuted && ag.registers[13] == 0x200CU);
    ar = executeArmThumbAddressGenerate(0xB083U, CpuTarget::kArm11, ag);
    assert(ar.execution_status == ArmExecutionStatus::kExecuted && ag.registers[13] == 0x2000U);
    assert(ag.cpsr == agFlags && ag.registers[15] == 0x1002U);
    // Thumb address generation: maximum offsets, wraparound and rejected state.
    ag.registers[13] = 0xFFFFFFFCU;
    ar = executeArmThumbAddressGenerate(0xA9FFU, CpuTarget::kArm11, ag);
    assert(ar.execution_status == ArmExecutionStatus::kExecuted && ag.registers[1] == 0x000003F8U);
    ar = executeArmThumbAddressGenerate(0xB07FU, CpuTarget::kArm11, ag);
    assert(ar.execution_status == ArmExecutionStatus::kExecuted && ag.registers[13] == 0x000001F8U);
    ar = executeArmThumbAddressGenerate(0xB0FFU, CpuTarget::kArm11, ag);
    assert(ar.execution_status == ArmExecutionStatus::kExecuted && ag.registers[13] == 0xFFFFFFFCU);
    const ArmCpuState agSnapshot = ag;
    ar = executeArmThumbAddressGenerate(0xB100U, CpuTarget::kArm11, ag);
    assert(ar.decode_status == ArmDecodeStatus::kUnsupportedEncoding);
    assert(ag.registers == agSnapshot.registers && ag.cpsr == agSnapshot.cpsr);
    writeArmInstructionSetState(ag, ArmInstructionSetState::kA32);
    const ArmCpuState armSnapshot = ag;
    ar = executeArmThumbAddressGenerate(0xA101U, CpuTarget::kArm11, ag);
    assert(ar.execution_status == ArmExecutionStatus::kUnsupportedInstruction);
    assert(ag.registers == armSnapshot.registers && ag.cpsr == armSnapshot.cpsr);
    // Signed long-multiply boundaries and 64-bit accumulator wraparound.
    ArmCpuState signedEdges{};
    signedEdges.registers[2] = 0x80000000U; // INT32_MIN
    signedEdges.registers[3] = 0xFFFFFFFFU; // -1
    auto signedBoundary = executeArmA32Instruction(
            0xE0D10392U, CpuTarget::kArm11, signedEdges); // SMULLS r1,r0,r2,r3
    assert(signedBoundary.execution_status == ArmExecutionStatus::kExecuted);
    assert(signedEdges.registers[0] == 0x80000000U && signedEdges.registers[1] == 0U);
    assert(!readArmStatusFlag(signedEdges, ArmStatusFlag::Negative));
    assert(!readArmStatusFlag(signedEdges, ArmStatusFlag::Zero));

    signedEdges.registers[2] = 1U;
    signedEdges.registers[3] = 1U;
    signedEdges.registers[1] = 0xFFFFFFFFU;
    signedEdges.registers[0] = 0xFFFFFFFFU;
    auto wrapSmlals = executeArmA32Instruction(
            0xE0F10392U, CpuTarget::kArm9, signedEdges); // SMLALS r1,r0,r2,r3
    assert(wrapSmlals.execution_status == ArmExecutionStatus::kExecuted);
    assert(signedEdges.registers[0] == 0U && signedEdges.registers[1] == 0U);
    assert(readArmStatusFlag(signedEdges, ArmStatusFlag::Zero));
    assert(!readArmStatusFlag(signedEdges, ArmStatusFlag::Negative));

    // CP15 MRC/MCR are deliberately not emulated yet. They must never be
    // mistaken for ordinary data-processing instructions or mutate CPU state.
    for (const CpuTarget cp15Target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        ArmCpuState cp15State{};
        cp15State.registers[0] = 0x13579BDFU;
        cp15State.cpsr = 0x600000D3U;
        const ArmCpuState cp15Before = cp15State;
        const auto mrc = executeArmA32Instruction(
                0xEE100F10U, cp15Target, cp15State); // MRC p15,0,r0,c0,c0,0
        assert(mrc.execution_status != ArmExecutionStatus::kExecuted);
        assert(cp15State.registers == cp15Before.registers &&
               cp15State.cpsr == cp15Before.cpsr);
        const auto mcr = executeArmA32Instruction(
                0xEE000F10U, cp15Target, cp15State); // MCR p15,0,r0,c0,c0,0
        assert(mcr.execution_status != ArmExecutionStatus::kExecuted);
        assert(cp15State.registers == cp15Before.registers &&
               cp15State.cpsr == cp15Before.cpsr);
    }

    std::cout << "ARM A32 single-step pipeline tests passed\n";
    return 0;
}
