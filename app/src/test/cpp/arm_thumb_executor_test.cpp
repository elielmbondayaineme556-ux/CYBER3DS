#include "arm_thumb_executor.h"

#include <cassert>
#include <cstdint>

using namespace cyber3ds;

int main() {
    ArmCpuState state{};
    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);

    // MOVS r3, #0xA5 updates N/Z and preserves C/V.
    writeArmStatusFlag(state, ArmStatusFlag::Carry, true);
    writeArmStatusFlag(state, ArmStatusFlag::Overflow, true);
    assert(executeArmThumbInstruction(state, 0x23A5U) ==
           ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[3] == 0xA5U);
    assert(!readArmStatusFlag(state, ArmStatusFlag::Negative));
    assert(!readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    assert(readArmStatusFlag(state, ArmStatusFlag::Overflow));

    // ADDS r1, #0x12.
    state.registers[1] = 0xFFFFFFF0U;
    assert(executeArmThumbInstruction(state, 0x3112U) ==
           ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[1] == 2U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    assert(!readArmStatusFlag(state, ArmStatusFlag::Zero));

    // SUBS r4, #0x34.
    state.registers[4] = 0x20U;
    assert(executeArmThumbInstruction(state, 0x3C34U) ==
           ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[4] == 0xFFFFFFECU);
    assert(readArmStatusFlag(state, ArmStatusFlag::Negative));
    assert(!readArmStatusFlag(state, ArmStatusFlag::Carry));

    // CMP r2, #0x7F changes flags but preserves r2.
    state.registers[2] = 0x7FU;
    assert(executeArmThumbInstruction(state, 0x2A7FU) ==
           ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[2] == 0x7FU);
    assert(readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));

    // LSL r0, r0, #1.
    state.registers[0] = 0x80000001U;
    assert(executeArmThumbInstruction(state, 0x0040U) ==
           ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[0] == 2U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));

    // LSRS r2, r1, #3; carry is the last bit shifted out.
    state.registers[1] = 0x80000004U;
    assert(executeArmThumbInstruction(state, 0x08CAU) ==
           ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[2] == 0x10000000U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    assert(!readArmStatusFlag(state, ArmStatusFlag::Negative));

    // LSRS r0, r1, #0 means shift by 32, not no shift.
    state.registers[1] = 0x80000001U;
    assert(executeArmThumbInstruction(state, 0x0808U) ==
           ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[0] == 0U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    assert(readArmStatusFlag(state, ArmStatusFlag::Zero));

    // ASRS r0, r1, #0 means shift by 32 with sign extension.
    assert(executeArmThumbInstruction(state, 0x1008U) ==
           ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[0] == 0xFFFFFFFFU);
    assert(readArmStatusFlag(state, ArmStatusFlag::Negative));
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));

    // ASRS r2, r1, #4 performs a portable arithmetic right shift.
    state.registers[1] = 0x80000008U;
    assert(executeArmThumbInstruction(state, 0x110AU) ==
           ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[2] == 0xF8000000U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));


    // Register ALU: AND, EOR, ORR, BIC and MVN update N/Z
    // while preserving the existing C/V flags.
    writeArmStatusFlag(state, ArmStatusFlag::Carry, true);
    writeArmStatusFlag(state, ArmStatusFlag::Overflow, true);

    state.registers[1] = 0xF0000000U;
    state.registers[0] = 0xCC000000U;
    assert(executeArmThumbInstruction(state, 0x4008U) ==
           ArmThumbExecuteStatus::kExecuted); // AND r0, r1
    assert(state.registers[0] == 0xC0000000U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Negative));
    assert(!readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    assert(readArmStatusFlag(state, ArmStatusFlag::Overflow));

    state.registers[3] = 0x0FU;
    state.registers[2] = 0xF0U;
    assert(executeArmThumbInstruction(state, 0x405AU) ==
           ArmThumbExecuteStatus::kExecuted); // EOR r2, r3
    assert(state.registers[2] == 0xFFU);

    state.registers[5] = 0x30U;
    state.registers[4] = 0x0FU;
    assert(executeArmThumbInstruction(state, 0x432CU) ==
           ArmThumbExecuteStatus::kExecuted); // ORR r4, r5
    assert(state.registers[4] == 0x3FU);

    state.registers[7] = 0x0FU;
    state.registers[6] = 0xFFU;
    assert(executeArmThumbInstruction(state, 0x43BEU) ==
           ArmThumbExecuteStatus::kExecuted); // BIC r6, r7
    assert(state.registers[6] == 0xF0U);

    state.registers[1] = 0U;
    assert(executeArmThumbInstruction(state, 0x43C8U) ==
           ArmThumbExecuteStatus::kExecuted); // MVN r0, r1
    assert(state.registers[0] == 0xFFFFFFFFU);
    assert(readArmStatusFlag(state, ArmStatusFlag::Negative));
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    assert(readArmStatusFlag(state, ArmStatusFlag::Overflow));


    // Extended register ALU operations: ADC/SBC, TST, NEG, CMP, CMN and MUL.
    state.registers[0] = 0xFFFFFFFFU;
    state.registers[1] = 0U;
    writeArmStatusFlag(state, ArmStatusFlag::Carry, true);
    assert(executeArmThumbInstruction(state, 0x4148U) ==
           ArmThumbExecuteStatus::kExecuted); // ADC r0, r1
    assert(state.registers[0] == 0U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    assert(readArmStatusFlag(state, ArmStatusFlag::Zero));

    state.registers[0] = 5U;
    state.registers[1] = 2U;
    writeArmStatusFlag(state, ArmStatusFlag::Carry, false);
    assert(executeArmThumbInstruction(state, 0x4188U) ==
           ArmThumbExecuteStatus::kExecuted); // SBC r0, r1
    assert(state.registers[0] == 2U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));

    state.registers[0] = 0xF0U;
    state.registers[1] = 0x0FU;
    assert(executeArmThumbInstruction(state, 0x4208U) ==
           ArmThumbExecuteStatus::kExecuted); // TST r0, r1
    assert(readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(state.registers[0] == 0xF0U);

    state.registers[1] = 7U;
    assert(executeArmThumbInstruction(state, 0x4248U) ==
           ArmThumbExecuteStatus::kExecuted); // NEG r0, r1
    assert(state.registers[0] == 0xFFFFFFF9U);

    state.registers[0] = 9U;
    state.registers[1] = 9U;
    assert(executeArmThumbInstruction(state, 0x4288U) ==
           ArmThumbExecuteStatus::kExecuted); // CMP r0, r1
    assert(readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(state.registers[0] == 9U);

    state.registers[0] = 0x7FFFFFFFU;
    state.registers[1] = 1U;
    assert(executeArmThumbInstruction(state, 0x42C8U) ==
           ArmThumbExecuteStatus::kExecuted); // CMN r0, r1
    assert(readArmStatusFlag(state, ArmStatusFlag::Overflow));
    assert(!readArmStatusFlag(state, ArmStatusFlag::Carry));

    state.registers[0] = 7U;
    state.registers[1] = 6U;
    assert(executeArmThumbInstruction(state, 0x4348U) ==
           ArmThumbExecuteStatus::kExecuted); // MUL r0, r1
    assert(state.registers[0] == 42U);

    // Register shifts and rotate use the low byte of Rs as shift amount.
    state.registers[1] = 1U;
    state.registers[2] = 0x80000001U;
    assert(executeArmThumbInstruction(state, 0x408AU) ==
           ArmThumbExecuteStatus::kExecuted); // LSLS r2, r1
    assert(state.registers[2] == 2U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));

    state.registers[1] = 32U;
    state.registers[2] = 0x80000001U;
    assert(executeArmThumbInstruction(state, 0x40CAU) ==
           ArmThumbExecuteStatus::kExecuted); // LSRS r2, r1, #32
    assert(state.registers[2] == 0U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));

    state.registers[1] = 4U;
    state.registers[2] = 0x80000000U;
    assert(executeArmThumbInstruction(state, 0x410AU) ==
           ArmThumbExecuteStatus::kExecuted); // ASRS r2, r1, #4
    assert(state.registers[2] == 0xF8000000U);

    state.registers[1] = 1U;
    state.registers[2] = 0x80000001U;
    assert(executeArmThumbInstruction(state, 0x41CAU) ==
           ArmThumbExecuteStatus::kExecuted); // RORS r2, r1, #1
    assert(state.registers[2] == 0xC0000000U);


    // Edge cases: a zero register shift preserves Carry and the source.
    state.registers[1] = 0U;
    state.registers[2] = 0xA5A5A5A5U;
    writeArmStatusFlag(state, ArmStatusFlag::Carry, true);
    assert(executeArmThumbInstruction(state, 0x408AU) ==
           ArmThumbExecuteStatus::kExecuted); // LSLS r2, r1 (zero amount)
    assert(state.registers[2] == 0xA5A5A5A5U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));

    // LSL by more than 32 produces zero and clears Carry.
    state.registers[1] = 33U;
    state.registers[2] = 0xFFFFFFFFU;
    assert(executeArmThumbInstruction(state, 0x408AU) ==
           ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[2] == 0U);
    assert(!readArmStatusFlag(state, ArmStatusFlag::Carry));

    // ROR by a nonzero multiple of 32 keeps the value and sets Carry to bit 31.
    state.registers[1] = 32U;
    state.registers[2] = 0x80000001U;
    assert(executeArmThumbInstruction(state, 0x41CAU) ==
           ArmThumbExecuteStatus::kExecuted); // RORS r2, r1
    assert(state.registers[2] == 0x80000001U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));

    // LSR by more than 32 yields zero and clears Carry.
    state.registers[1] = 33U;
    state.registers[2] = 0xFFFFFFFFU;
    assert(executeArmThumbInstruction(state, 0x40CAU) ==
           ArmThumbExecuteStatus::kExecuted); // LSRS r2, r1
    assert(state.registers[2] == 0U);
    assert(!readArmStatusFlag(state, ArmStatusFlag::Carry));

    // ASR by more than 32 sign-fills and copies the sign into Carry.
    state.registers[1] = 40U;
    state.registers[2] = 0x80000001U;
    assert(executeArmThumbInstruction(state, 0x410AU) ==
           ArmThumbExecuteStatus::kExecuted); // ASRS r2, r1
    assert(state.registers[2] == 0xFFFFFFFFU);
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));

    // ROR by 64 is a nonzero multiple of 32: preserve value, update Carry.
    state.registers[1] = 64U;
    state.registers[2] = 0x80000001U;
    assert(executeArmThumbInstruction(state, 0x41CAU) ==
           ArmThumbExecuteStatus::kExecuted); // RORS r2, r1
    assert(state.registers[2] == 0x80000001U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));

    // ROR by 33 is equivalent to rotating by one.
    state.registers[1] = 33U;
    state.registers[2] = 0x80000001U;
    assert(executeArmThumbInstruction(state, 0x41CAU) ==
           ArmThumbExecuteStatus::kExecuted); // RORS r2, r1
    assert(state.registers[2] == 0xC0000000U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));

    // No execution outside Thumb state; unsupported formats remain rejected.
    writeArmInstructionSetState(state, ArmInstructionSetState::kA32);
    assert(executeArmThumbInstruction(state, 0x2001U) ==
           ArmThumbExecuteStatus::kInvalidState);
    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);
    assert(executeArmThumbInstruction(state, 0xE000U) ==
           ArmThumbExecuteStatus::kUnsupported);
    // Thumb high-register operations: ADD, CMP and MOV across r8-r14.
    state.registers[0] = 5U;
    state.registers[8] = 10U;
    assert(executeArmThumbInstruction(state, 0x4480U) ==
           ArmThumbExecuteStatus::kExecuted); // ADD r8, r0
    assert(state.registers[8] == 15U);

    state.registers[9] = 15U;
    writeArmStatusFlag(state, ArmStatusFlag::Carry, false);
    assert(executeArmThumbInstruction(state, 0x45C8U) ==
           ArmThumbExecuteStatus::kExecuted); // CMP r8, r9
    assert(readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    assert(state.registers[8] == 15U);

    state.registers[8] = 0xABCDEF01U;
    assert(executeArmThumbInstruction(state, 0x46C2U) ==
           ArmThumbExecuteStatus::kExecuted); // MOV r10, r8
    assert(state.registers[10] == 0xABCDEF01U);

    // High-register operations reject PC operands until PC semantics are implemented.
    state.registers[15] = 0x100U;
    assert(executeArmThumbInstruction(state, 0x4478U) ==
           ArmThumbExecuteStatus::kUnsupported); // ADD r0, pc
    // Thumb ADD/SUB SP: scaled immediate, wraparound, and unchanged flags.
    const auto savedCpsr = state.cpsr;
    state.registers[13] = 0x1000U;
    assert(executeArmThumbInstruction(state, 0xB07FU) == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[13] == 0x11FCU);
    assert(state.cpsr == savedCpsr);
    assert(executeArmThumbInstruction(state, 0xB0FFU) == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[13] == 0x1000U);
    assert(state.cpsr == savedCpsr);
    state.registers[13] = 0U;
    assert(executeArmThumbInstruction(state, 0xB081U) == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[13] == 0xFFFFFFFCU);
    assert(executeArmThumbInstruction(state, 0xB001U) == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[13] == 0U);
    assert(state.cpsr == savedCpsr);
    // Exhaust all Thumb SP immediate encodings, including unsigned wraparound.
    const std::uint32_t spValues[] = {0U, 1U, 0x1000U, 0x7FFFFFFFU, 0xFFFFFFFFU};
    for (const auto sp : spValues) {
        for (unsigned imm = 0; imm < 128U; ++imm) {
            for (unsigned sub = 0; sub < 2U; ++sub) {
                state.registers[13] = sp;
                const auto flagsBefore = state.cpsr;
                const auto opcode = static_cast<std::uint16_t>(0xB000U | (sub << 7U) | imm);
                assert(executeArmThumbInstruction(state, opcode) == ArmThumbExecuteStatus::kExecuted);
                const std::uint32_t offset = imm * 4U;
                assert(state.registers[13] == (sub ? sp - offset : sp + offset));
                assert(state.cpsr == flagsBefore);
            }
        }
    }
    return 0;
}
