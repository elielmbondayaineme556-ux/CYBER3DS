#include "arm_thumb_step.h"

#include <array>
#include <cassert>
#include <cstdint>

using namespace cyber3ds;

int main() {
    std::array<std::uint8_t, 16U> bytes{};
    ArmMemoryBus memory(bytes.data(), bytes.size());
    ArmCpuState state{};
    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);

    // MOVS r0, #42: fetch, execute, and advance PC by one halfword.
    assert(memory.write16(0U, 0x202AU));
    state.registers[kArmProgramCounter] = 0U;
    auto result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.fetchStatus == ArmThumbFetchStatus::kReady);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(result.instructionHalfword == 0x202AU);
    assert(state.registers[0] == 42U);
    assert(state.registers[kArmProgramCounter] == 2U);

    // Unsupported encoding must not advance PC.
    assert(memory.write16(2U, 0xDE00U));
    result = executeArmThumbFetchedStep(2U, state, memory);
    assert(result.fetchStatus == ArmThumbFetchStatus::kReady);
    assert(result.executeStatus == ArmThumbExecuteStatus::kUnsupported);
    assert(state.registers[kArmProgramCounter] == 2U);

    // Out-of-range fetch must not mutate registers or PC.
    const std::uint32_t before = state.registers[0];
    result = executeArmThumbFetchedStep(16U, state, memory);
    assert(result.fetchStatus == ArmThumbFetchStatus::kMemoryOutOfRange);
    assert(state.registers[0] == before);
    assert(state.registers[kArmProgramCounter] == 2U);

    // Wrong instruction-set state is rejected without mutation.
    writeArmInstructionSetState(state, ArmInstructionSetState::kA32);
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.fetchStatus == ArmThumbFetchStatus::kWrongInstructionSetState);
    assert(state.registers[kArmProgramCounter] == 2U);
    // Conditional branch EQ is taken when Z is set: B.EQ +2 -> PC + 6.
    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);
    writeArmStatusFlag(state, ArmStatusFlag::Zero, true);
    assert(memory.write16(0U, 0xD001U));
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[kArmProgramCounter] == 6U);

    // B.NE is not taken when Z is set and advances by one halfword.
    writeArmStatusFlag(state, ArmStatusFlag::Zero, true);
    assert(memory.write16(2U, 0xD101U));
    result = executeArmThumbFetchedStep(2U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[kArmProgramCounter] == 4U);

    // A negative conditional displacement branches backwards. B.EQ -8 at 6 -> 2.
    assert(memory.write16(6U, 0xD0FCU));
    result = executeArmThumbFetchedStep(6U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[kArmProgramCounter] == 2U);

    // Reserved condition 0xE is rejected without changing PC.
    assert(memory.write16(8U, 0xDE00U));
    result = executeArmThumbFetchedStep(8U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kUnsupported);
    assert(state.registers[kArmProgramCounter] == 2U);

    // Unconditional forward branch: B +2 halfwords at address 0 -> address 6.
    assert(memory.write16(0U, 0xE001U));
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[kArmProgramCounter] == 6U);

    // Unconditional backward branch: B -8 bytes at address 6 -> address 2.
    assert(memory.write16(6U, 0xE7FCU));
    result = executeArmThumbFetchedStep(6U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[kArmProgramCounter] == 2U);

    // BX r3 keeps Thumb state and clears the target's low state bit.
    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);
    state.registers[3] = 0x00000009U;
    assert(memory.write16(0U, 0x4718U)); // BX r3
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[kArmProgramCounter] == 8U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kThumb);

    // BX preserves condition flags and the source register; bit 0 selects Thumb.
    writeArmStatusFlag(state, ArmStatusFlag::Negative, true);
    writeArmStatusFlag(state, ArmStatusFlag::Zero, true);
    writeArmStatusFlag(state, ArmStatusFlag::Carry, true);
    writeArmStatusFlag(state, ArmStatusFlag::Overflow, true);
    state.registers[3] = 0x0000000BU;
    assert(memory.write16(0U, 0x4718U)); // BX r3
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[kArmProgramCounter] == 10U);
    assert(state.registers[3] == 0x0000000BU);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kThumb);
    assert(readArmStatusFlag(state, ArmStatusFlag::Negative));
    assert(readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    assert(readArmStatusFlag(state, ArmStatusFlag::Overflow));

    // BX r8 selects ARM state when target bit 0 is clear and word-aligns PC.
    state.registers[8] = 0x0000000EU;
    assert(memory.write16(2U, 0x4740U)); // BX r8
    result = executeArmThumbFetchedStep(2U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[kArmProgramCounter] == 12U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kA32);

    // BX pc uses the Thumb architectural PC value (instruction address + 4).
    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);
    assert(memory.write16(4U, 0x4778U)); // BX pc
    result = executeArmThumbFetchedStep(4U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[kArmProgramCounter] == 8U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kA32);

    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);
    state.registers[kArmProgramCounter] = 2U;
    // A negative target is rejected and leaves PC unchanged.
    assert(memory.write16(0U, 0xE400U));
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kUnsupported);
    assert(state.registers[kArmProgramCounter] == 2U);
    // Thumb BL: first half builds LR; second branches and saves return address.
    const auto flagsBeforeBl = state.cpsr;
    assert(memory.write16(0U, 0xF000U));
    assert(memory.write16(2U, 0xF802U));
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[14] == 4U && state.registers[15] == 2U);
    result = executeArmThumbFetchedStep(2U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[14] == 5U && state.registers[15] == 8U);
    assert(state.cpsr == flagsBeforeBl);
    // Negative high displacement sign extension.
    assert(memory.write16(4U, 0xF7FFU));
    result = executeArmThumbFetchedStep(4U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[14] == 0xFFFFF008U);
    // BLX immediate: Thumb prefix and suffix enter ARM state.
    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);
    assert(memory.write16(0U, 0xF000U));
    assert(memory.write16(2U, 0xE802U));
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    result = executeArmThumbFetchedStep(2U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[14] == 5U && state.registers[15] == 8U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kA32);
    // Odd BLX suffix is reserved; do not change the CPU state.
    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);
    const auto beforeInvalidBlx = state;
    assert(memory.write16(2U, 0xE801U));
    result = executeArmThumbFetchedStep(2U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kUnsupported);
    assert(state.registers[14] == beforeInvalidBlx.registers[14]);
    assert(state.registers[15] == beforeInvalidBlx.registers[15]);
    assert(state.cpsr == beforeInvalidBlx.cpsr);
    // POP {pc}: an even target interworks to ARM, word aligned.
    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);
    state.registers[13] = 12U;
    assert(memory.write16(0U, 0xBD00U));
    assert(memory.write32(12U, 0x00000102U));
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[13] == 16U && state.registers[15] == 0x100U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kA32);
    // An odd target stays in Thumb state.
    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);
    state.registers[13] = 12U;
    assert(memory.write32(12U, 0x00000103U));
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[13] == 16U && state.registers[15] == 0x102U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kThumb);
    // MOV r0, pc reads the architectural Thumb PC.
    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);
    assert(memory.write16(2U, 0x4678U));
    result = executeArmThumbFetchedStep(2U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[0] == 6U && state.registers[15] == 4U);
    // MOV pc, r3 branches in Thumb state, ignoring bit 0.
    state.registers[3] = 0x101U;
    assert(memory.write16(0U, 0x469FU));
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[15] == 0x100U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kThumb);
    // ADD pc, r0 uses PC+4 as its base.
    state.registers[0] = 4U;
    assert(memory.write16(0U, 0x4487U));
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[15] == 8U);
    // BLX lr must use the old LR as target before saving the return address.
    state.registers[14] = 0x103U;
    assert(memory.write16(0U, 0x47F0U)); // BLX lr
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[14] == 3U && state.registers[15] == 0x102U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kThumb);
    state.registers[3] = 0x106U;
    assert(memory.write16(0U, 0x4798U)); // BLX r3
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[14] == 3U && state.registers[15] == 0x104U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kA32);
    // CMP r8, r0: signed overflow, no register write.
    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);
    state.registers[8] = 0x80000000U;
    state.registers[0] = 1U;
    assert(memory.write16(0U, 0x4580U));
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[8] == 0x80000000U && state.registers[0] == 1U);
    assert(state.registers[15] == 2U);
    assert(!readArmStatusFlag(state, ArmStatusFlag::Negative));
    assert(!readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    assert(readArmStatusFlag(state, ArmStatusFlag::Overflow));
    // CMP r8, r0: equal values set Z and C and clear V.
    state.registers[8] = 1U;
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    assert(!readArmStatusFlag(state, ArmStatusFlag::Overflow));
    // ADR uses aligned (instruction address + 4), not the stored PC.
    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);
    state.registers[15] = 0xDEADBEEFU;
    assert(memory.write16(2U, 0xA203U)); // ADR r2, #12
    result = executeArmThumbFetchedStep(2U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[2] == 16U && state.registers[15] == 4U);
    // ADD r3, SP, #12 uses the unaligned SP value directly.
    state.registers[13] = 0x101U;
    assert(memory.write16(2U, 0xAB03U));
    result = executeArmThumbFetchedStep(2U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[3] == 0x10DU && state.registers[13] == 0x101U);
    assert(state.registers[15] == 4U);
    // SVC is not implemented by this bounded executor; preserve CPU state.
    const auto beforeSvc = state;
    assert(memory.write16(0U, 0xDF42U));
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kUnsupported);
    assert(state.cpsr == beforeSvc.cpsr);
    for (unsigned i = 0; i < 16U; ++i) {
        assert(state.registers[i] == beforeSvc.registers[i]);
    }
    // A faulting SP-relative load must not advance PC or alter registers.
    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);
    state.registers[13] = 16U;
    const auto beforeFault = state;
    assert(memory.write16(0U, 0x9800U)); // LDR r0, [sp, #0]
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kDataAbort);
    assert(state.cpsr == beforeFault.cpsr);
    for (unsigned i = 0; i < 16U; ++i) {
        assert(state.registers[i] == beforeFault.registers[i]);
    }
    // A faulting SP-relative store must not modify the CPU or backing bytes.
    const auto beforeStore = state;
    assert(memory.write16(0U, 0x9000U)); // STR r0, [sp, #0]
    const auto bytesAfterOpcode = bytes;
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kDataAbort);
    assert(bytes == bytesAfterOpcode);
    assert(state.cpsr == beforeStore.cpsr);
    for (unsigned i = 0; i < 16U; ++i) {
        assert(state.registers[i] == beforeStore.registers[i]);
    }
    // Exhaust all Thumb conditional branches against the NZCV truth table.
    for (unsigned bits = 0; bits < 16U; ++bits) {
        const bool n = (bits & 8U) != 0U, z = (bits & 4U) != 0U;
        const bool c = (bits & 2U) != 0U, v = (bits & 1U) != 0U;
        const bool taken[14] = {z, !z, c, !c, n, !n, v, !v,
                                c && !z, !c || z, n == v, n != v,
                                !z && n == v, z || n != v};
        for (unsigned cond = 0; cond < 14U; ++cond) {
            writeArmStatusFlag(state, ArmStatusFlag::Negative, n);
            writeArmStatusFlag(state, ArmStatusFlag::Zero, z);
            writeArmStatusFlag(state, ArmStatusFlag::Carry, c);
            writeArmStatusFlag(state, ArmStatusFlag::Overflow, v);
            const auto beforeBranch = state;
            assert(memory.write16(2U, static_cast<std::uint16_t>(0xD0FEU | (cond << 8U))));
            result = executeArmThumbFetchedStep(2U, state, memory);
            assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
            assert(state.registers[15] == (taken[cond] ? 2U : 4U));
            assert(state.cpsr == beforeBranch.cpsr);
            for (unsigned i = 0; i < 15U; ++i)
                assert(state.registers[i] == beforeBranch.registers[i]);
        }
    }
    // Signed register-offset loads: sign extension at both boundaries.
    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);
    state.registers[1] = 8U;
    state.registers[2] = 0U;
    assert(memory.write16(0U, 0x5688U)); // LDRSB r0, [r1, r2]
    assert(memory.write8(8U, 0x80U));
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[0] == 0xFFFFFF80U && state.registers[15] == 2U);
    assert(memory.write8(8U, 0x7FU));
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[0] == 0x7FU);
    assert(memory.write16(0U, 0x5E88U)); // LDRSH r0, [r1, r2]
    assert(memory.write16(8U, 0x8000U));
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[0] == 0xFFFF8000U);
    assert(memory.write16(8U, 0x7FFFU));
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[0] == 0x7FFFU);
    // STMIA crossing the memory boundary must not partially write.
    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);
    state.registers[2] = 12U;
    state.registers[0] = 0x11223344U;
    state.registers[1] = 0x55667788U;
    assert(memory.write16(0U, 0xC203U)); // STMIA r2!, {r0,r1}
    const auto beforeStm = state;
    const auto beforeBytes = bytes;
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kDataAbort);
    assert(bytes == beforeBytes && state.cpsr == beforeStm.cpsr);
    for (unsigned i = 0; i < 16U; ++i)
        assert(state.registers[i] == beforeStm.registers[i]);
    // LDMIA crossing the boundary must not partially update registers.
    assert(memory.write16(0U, 0xCA03U)); // LDMIA r2!, {r0,r1}
    const auto beforeLdm = state;
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kDataAbort);
    assert(state.cpsr == beforeLdm.cpsr);
    for (unsigned i = 0; i < 16U; ++i)
        assert(state.registers[i] == beforeLdm.registers[i]);
    // PUSH crossing the end of memory must leave the entire frame unchanged.
    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);
    state.registers[13] = 20U;
    state.registers[14] = 0x12345679U;
    assert(memory.write16(0U, 0xB503U)); // PUSH {r0,r1,lr}
    const auto beforePush = state;
    const auto beforePushBytes = bytes;
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kDataAbort);
    assert(bytes == beforePushBytes && state.cpsr == beforePush.cpsr);
    for (unsigned i = 0; i < 16U; ++i)
        assert(state.registers[i] == beforePush.registers[i]);
    // POP crossing the end of memory must not partially restore registers.
    state.registers[13] = 8U;
    assert(memory.write16(0U, 0xBD03U)); // POP {r0,r1,pc}
    const auto beforePop = state;
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kDataAbort);
    assert(state.cpsr == beforePop.cpsr);
    for (unsigned i = 0; i < 16U; ++i)
        assert(state.registers[i] == beforePop.registers[i]);
    // Successful PUSH/POP round trip, including LR and Thumb PC.
    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);
    state.registers[13] = 16U;
    state.registers[0] = 0x11223344U;
    state.registers[1] = 0x55667788U;
    state.registers[14] = 0x00000005U;
    assert(memory.write16(0U, 0xB503U)); // PUSH {r0,r1,lr}
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[13] == 4U);
    std::uint32_t word = 0U;
    assert(memory.read32(4U, word) && word == 0x11223344U);
    assert(memory.read32(8U, word) && word == 0x55667788U);
    assert(memory.read32(12U, word) && word == 5U);
    state.registers[0] = 0U;
    state.registers[1] = 0U;
    assert(memory.write16(0U, 0xBD03U)); // POP {r0,r1,pc}
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[0] == 0x11223344U);
    assert(state.registers[1] == 0x55667788U);
    assert(state.registers[13] == 16U && state.registers[15] == 4U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kThumb);
    // POP {pc} can switch to ARM state and align the target.
    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);
    state.registers[13] = 12U;
    assert(memory.write32(12U, 0x0000000AU));
    assert(memory.write16(0U, 0xBD00U)); // POP {pc}
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[13] == 16U && state.registers[15] == 8U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kA32);
    // Empty PUSH and POP lists are rejected without changing state.
    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);
    for (const std::uint16_t opcode : {std::uint16_t(0xB400U), std::uint16_t(0xBC00U)}) {
        assert(memory.write16(0U, opcode));
        const auto beforeEmpty = state;
        const auto beforeEmptyBytes = bytes;
        result = executeArmThumbFetchedStep(0U, state, memory);
        assert(result.executeStatus == ArmThumbExecuteStatus::kUnsupported);
        assert(bytes == beforeEmptyBytes && state.cpsr == beforeEmpty.cpsr);
        for (unsigned i = 0; i < 16U; ++i)
            assert(state.registers[i] == beforeEmpty.registers[i]);
    }
    // Literal LDR at a halfword address uses aligned (PC + 4).
    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);
    assert(memory.write16(2U, 0x4801U)); // LDR r0, [pc, #4]
    assert(memory.write32(8U, 0xCAFEBABEU));
    result = executeArmThumbFetchedStep(2U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[0] == 0xCAFEBABEU && state.registers[15] == 4U);
    // A literal outside the bus must leave the CPU unchanged.
    assert(memory.write16(2U, 0x4803U)); // address 16
    const auto beforeLiteralFault = state;
    result = executeArmThumbFetchedStep(2U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kDataAbort);
    assert(state.cpsr == beforeLiteralFault.cpsr);
    for (unsigned i = 0; i < 16U; ++i)
        assert(state.registers[i] == beforeLiteralFault.registers[i]);
    // SP-relative word transfer at the last valid word.
    state.registers[13] = 12U;
    state.registers[0] = 0x89ABCDEFU;
    assert(memory.write16(0U, 0x9000U)); // STR r0, [sp, #0]
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    std::uint32_t stored = 0U;
    assert(memory.read32(12U, stored) && stored == 0x89ABCDEFU);
    state.registers[0] = 0U;
    assert(memory.write16(0U, 0x9800U)); // LDR r0, [sp, #0]
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[0] == 0x89ABCDEFU && state.registers[13] == 12U);
    // Misaligned SP-relative accesses are unsupported without mutation.
    state.registers[13] = 13U;
    for (const std::uint16_t opcode : {std::uint16_t(0x9000U), std::uint16_t(0x9800U)}) {
        assert(memory.write16(0U, opcode));
        const auto beforeMisaligned = state;
        const auto beforeMisalignedBytes = bytes;
        result = executeArmThumbFetchedStep(0U, state, memory);
        assert(result.executeStatus == ArmThumbExecuteStatus::kUnsupported);
        assert(bytes == beforeMisalignedBytes && state.cpsr == beforeMisaligned.cpsr);
        for (unsigned i = 0; i < 16U; ++i)
            assert(state.registers[i] == beforeMisaligned.registers[i]);
    }
    // SP-relative address wrap must not access low memory or modify state.
    state.registers[13] = 0xFFFFFFFCU;
    for (const std::uint16_t opcode : {std::uint16_t(0x9001U), std::uint16_t(0x9801U)}) {
        assert(memory.write16(0U, opcode));
        const auto beforeWrap = state;
        const auto beforeWrapBytes = bytes;
        result = executeArmThumbFetchedStep(0U, state, memory);
        assert(result.executeStatus == ArmThumbExecuteStatus::kUnsupported);
        assert(bytes == beforeWrapBytes && state.cpsr == beforeWrap.cpsr);
        for (unsigned i = 0; i < 16U; ++i)
            assert(state.registers[i] == beforeWrap.registers[i]);
    }
    // Immediate byte and halfword transfers preserve adjacent bytes.
    state.registers[1] = 8U;
    state.registers[0] = 0xABCD80EFU;
    assert(memory.write16(0U, 0x7048U)); // STRB r0, [r1, #1]
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    std::uint8_t byte = 0U;
    assert(memory.read8(9U, byte) && byte == 0xEFU);
    assert(memory.write16(0U, 0x784AU)); // LDRB r2, [r1, #1]
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[2] == 0xEFU);
    assert(memory.write16(0U, 0x8048U)); // STRH r0, [r1, #2]
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    std::uint16_t half = 0U;
    assert(memory.read16(10U, half) && half == 0x80EFU);
    assert(memory.write16(0U, 0x884AU)); // LDRH r2, [r1, #2]
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[2] == 0x80EFU);
    // Misaligned halfword accesses must not modify state or memory.
    state.registers[1] = 9U;
    for (const std::uint16_t opcode : {std::uint16_t(0x8008U), std::uint16_t(0x8808U)}) {
        assert(memory.write16(0U, opcode));
        const auto beforeHalf = state;
        const auto beforeHalfBytes = bytes;
        result = executeArmThumbFetchedStep(0U, state, memory);
        assert(result.executeStatus == ArmThumbExecuteStatus::kUnsupported);
        assert(bytes == beforeHalfBytes && state.cpsr == beforeHalf.cpsr);
        for (unsigned i = 0; i < 16U; ++i)
            assert(state.registers[i] == beforeHalf.registers[i]);
    }
    // Register-offset signed loads sign-extend, unlike unsigned loads.
    state.registers[1] = 8U;
    state.registers[3] = 2U;
    assert(memory.write16(10U, 0x80EFU));
    assert(memory.write16(0U, 0x56CAU)); // LDRSB r2, [r1, r3]
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[2] == 0xFFFFFFEFU);
    assert(memory.write16(0U, 0x5ECAU)); // LDRSH r2, [r1, r3]
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[2] == 0xFFFF80EFU);
    assert(memory.write16(0U, 0x5ACAU)); // LDRH r2, [r1, r3]
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[2] == 0x80EFU);
    assert(memory.write16(10U, 0x7F01U));
    assert(memory.write16(0U, 0x5ECAU)); // positive signed halfword
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[2] == 0x7F01U);
    // Register-offset stores and loads use the original base and offset.
    state.registers[1] = 8U;
    state.registers[3] = 4U;
    state.registers[0] = 0x12345678U;
    assert(memory.write16(0U, 0x50C8U)); // STR r0, [r1, r3]
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    std::uint32_t regWord = 0U;
    assert(memory.read32(12U, regWord) && regWord == 0x12345678U);
    assert(memory.write16(0U, 0x58CAU)); // LDR r2, [r1, r3]
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[2] == 0x12345678U);
    assert(memory.write16(0U, 0x54C8U)); // STRB r0, [r1, r3]
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(memory.read32(12U, regWord) && regWord == 0x12345678U);
    state.registers[0] = 0xABCDEF01U;
    assert(memory.write16(0U, 0x52C8U)); // STRH r0, [r1, r3]
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(memory.read32(12U, regWord) && regWord == 0x1234EF01U);
    // Register-offset faults must not change registers or memory.
    for (const std::uint16_t opcode : {std::uint16_t(0x50C8U), std::uint16_t(0x52C8U),
             std::uint16_t(0x54C8U), std::uint16_t(0x58CAU), std::uint16_t(0x5ACAU),
             std::uint16_t(0x5CCAU), std::uint16_t(0x56CAU), std::uint16_t(0x5ECAU)}) {
        state.registers[1] = 16U;
        state.registers[3] = 0U;
        assert(memory.write16(0U, opcode));
        const auto beforeFault = state;
        const auto beforeFaultBytes = bytes;
        result = executeArmThumbFetchedStep(0U, state, memory);
        assert(result.executeStatus == ArmThumbExecuteStatus::kDataAbort);
        assert(bytes == beforeFaultBytes && state.cpsr == beforeFault.cpsr);
        for (unsigned i = 0; i < 16U; ++i)
            assert(state.registers[i] == beforeFault.registers[i]);
    }
    // Register-offset address overflow is rejected before touching memory.
    for (const std::uint16_t opcode : {std::uint16_t(0x50C8U), std::uint16_t(0x58CAU),
             std::uint16_t(0x54C8U), std::uint16_t(0x56CAU)}) {
        state.registers[1] = 0xFFFFFFFCU;
        state.registers[3] = 4U;
        assert(memory.write16(0U, opcode));
        const auto beforeOverflow = state;
        const auto beforeOverflowBytes = bytes;
        result = executeArmThumbFetchedStep(0U, state, memory);
        assert(result.executeStatus == ArmThumbExecuteStatus::kUnsupported);
        assert(bytes == beforeOverflowBytes && state.cpsr == beforeOverflow.cpsr);
        for (unsigned i = 0; i < 16U; ++i)
            assert(state.registers[i] == beforeOverflow.registers[i]);
    }
    // A load may overwrite its own base or offset after address calculation.
    state.registers[1] = 8U;
    state.registers[3] = 4U;
    assert(memory.write32(12U, 0x10203040U));
    assert(memory.write16(0U, 0x58C9U)); // LDR r1, [r1, r3]
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[1] == 0x10203040U && state.registers[3] == 4U);
    state.registers[1] = 8U;
    assert(memory.write16(0U, 0x58CBU)); // LDR r3, [r1, r3]
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[3] == 0x10203040U && state.registers[1] == 8U);
    // A store with Rd equal to Rb writes the original base value.
    state.registers[3] = 4U;
    assert(memory.write16(0U, 0x50C9U)); // STR r1, [r1, r3]
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(memory.read32(12U, regWord) && regWord == 8U);
    // BLX pc is not supported: reject without changing LR, PC or flags.
    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);
    assert(memory.write16(0U, 0x47F8U)); // BLX pc
    const auto beforeBlxPc = state;
    const auto beforeBlxPcBytes = bytes;
    result = executeArmThumbFetchedStep(0U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kUnsupported);
    assert(state.cpsr == beforeBlxPc.cpsr && bytes == beforeBlxPcBytes);
    for (unsigned i = 0; i < 16U; ++i)
        assert(state.registers[i] == beforeBlxPc.registers[i]);
    // BX pc uses the instruction address plus four, not the stored PC.
    state.registers[15] = 0x12345678U;
    assert(memory.write16(2U, 0x4778U)); // BX pc
    result = executeArmThumbFetchedStep(2U, state, memory);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[15] == 4U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kA32);
    // Fetch and data accesses use separate TCM backing, not the bus.
    Arm946TcmRegion ir{}, dr{};
    assert(configureArm946TcmRegion(5U << 1U, 4096U,
            Arm946TcmKind::kInstruction, ir) == Arm946TcmRegionStatus::kConfigured);
    assert(configureArm946TcmRegion(0x10000000U | (5U << 1U), 4096U,
            Arm946TcmKind::kData, dr) == Arm946TcmRegionStatus::kConfigured);
    std::array<std::uint8_t, 4096U> ib{}, db{};
    Arm946TcmMemory itcm(ib.data(), ib.size(), ir), dtcm(db.data(), db.size(), dr);
    ArmTcmBusReadView reads(memory, &itcm, &dtcm, true, true);
    ArmTcmBusWriteView writes(memory, &dtcm, true);
    const std::uint8_t str[] = {0x08U, 0x60U}; // STR r0, [r1]
    const std::uint8_t ldr[] = {0x0AU, 0x68U}; // LDR r2, [r1]
    assert(itcm.write(0U, str, 2U));
    assert(itcm.write(2U, ldr, 2U));
    writeArmInstructionSetState(state, ArmInstructionSetState::kThumb);
    state.registers[0] = 0x12345678U;
    state.registers[1] = 0x10000020U;
    const auto busBefore = bytes;
    result = executeArmThumbTcmFetchedStep(0U, state, reads, writes);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[15] == 2U && bytes == busBefore);
    result = executeArmThumbTcmFetchedStep(2U, state, reads, writes);
    assert(result.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(state.registers[2] == 0x12345678U && state.registers[15] == 4U);
    assert(bytes == busBefore);
    const auto beforeTcmFetchFault = state;
    result = executeArmThumbTcmFetchedStep(1U, state, reads, writes);
    assert(result.fetchStatus == ArmThumbFetchStatus::kUnalignedAddress);
    assert(state.registers[15] == beforeTcmFetchFault.registers[15]);
    return 0;
}
