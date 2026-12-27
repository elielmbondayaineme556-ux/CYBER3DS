#include "arm_memory_transfer.h"
#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>
int main() {
    using namespace cyber3ds;
    std::array<std::uint8_t, 64U> bytes{};
    ArmMemoryBus memory(bytes.data(), bytes.size());
    ArmCpuState state{};
    assert(writeArmRegister(state, 1U, 16U));
    assert(writeArmRegister(state, 2U, 0x12345678U));
    const auto store = executeArmA32MemoryTransfer(0xE5812004U, CpuTarget::kArm11, state, memory);
    assert(store.status == ArmMemoryTransferStatus::kExecuted);
    assert(store.address == 20U && store.value == 0x12345678U && !store.load);
    const auto load = executeArmA32MemoryTransfer(0xE5913004U, CpuTarget::kArm11, state, memory);
    std::uint32_t value = 0U;
    assert(load.status == ArmMemoryTransferStatus::kExecuted);
    assert(load.address == 20U && load.value == 0x12345678U && load.load);
    assert(readArmRegister(state, 3U, value) && value == 0x12345678U);
    assert(writeArmRegister(state, 3U, 0xCAFEBABEU));
    const auto skipped = executeArmA32MemoryTransfer(0x05913004U, CpuTarget::kArm11, state, memory);
    assert(skipped.status == ArmMemoryTransferStatus::kConditionFailed);
    assert(readArmRegister(state, 3U, value) && value == 0xCAFEBABEU);
    // A condition-failed STR must leave the destination memory unchanged.
    assert(writeArmRegister(state, 1U, 16U));
    assert(writeArmRegister(state, 2U, 0xDEADBEEFU));
    const auto skippedStore = executeArmA32MemoryTransfer(
            0x05812004U, CpuTarget::kArm11, state, memory);
    assert(skippedStore.status == ArmMemoryTransferStatus::kConditionFailed);
    assert(memory.read32(20U, value) && value == 0x12345678U);
    const auto unaligned = executeArmA32MemoryTransfer(0xE5913001U, CpuTarget::kArm11, state, memory);
    assert(unaligned.status == ArmMemoryTransferStatus::kUnalignedAddress);
    assert(writeArmRegister(state, 1U, 60U));
    const auto outOfRange = executeArmA32MemoryTransfer(0xE5913004U, CpuTarget::kArm11, state, memory);
    assert(outOfRange.status == ArmMemoryTransferStatus::kMemoryOutOfRange);
    assert(writeArmRegister(state, 1U, 0xFFFFFFFCU));
    const auto overflow = executeArmA32MemoryTransfer(0xE5913008U, CpuTarget::kArm11, state, memory);
    assert(overflow.status == ArmMemoryTransferStatus::kAddressOverflow);
    assert(writeArmRegister(state, 1U, 0U));
    const auto underflow = executeArmA32MemoryTransfer(0xE5113004U, CpuTarget::kArm11, state, memory);
    assert(underflow.status == ArmMemoryTransferStatus::kAddressOverflow);
    const auto badTarget = executeArmA32MemoryTransfer(0xE5913004U, CpuTarget::kUnknown, state, memory);
    assert(badTarget.status == ArmMemoryTransferStatus::kUnsupportedTarget);
    const auto unsupported = executeArmA32MemoryTransfer(0xE7D13034U, CpuTarget::kArm11, state, memory);
    assert(unsupported.status == ArmMemoryTransferStatus::kUnsupportedEncoding);
    const auto pcAccess = executeArmA32MemoryTransfer(0xE591F004U, CpuTarget::kArm11, state, memory);
    assert(pcAccess.status == ArmMemoryTransferStatus::kInvalidRegister);
    // Unshifted register-offset STR/LDR: [R1, R3].
    assert(writeArmRegister(state, 1U, 16U));
    assert(writeArmRegister(state, 2U, 0xA1B2C3D4U));
    assert(writeArmRegister(state, 3U, 4U));
    const auto registerStore = executeArmA32MemoryTransfer(
            0xE7812003U, CpuTarget::kArm11, state, memory);
    assert(registerStore.status == ArmMemoryTransferStatus::kExecuted);
    assert(registerStore.address == 20U && !registerStore.load);
    const auto registerLoad = executeArmA32MemoryTransfer(
            0xE7914003U, CpuTarget::kArm11, state, memory);
    assert(registerLoad.status == ArmMemoryTransferStatus::kExecuted);
    assert(registerLoad.address == 20U && registerLoad.load);
    assert(readArmRegister(state, 4U, value) && value == 0xA1B2C3D4U);
    const auto subtractStore = executeArmA32MemoryTransfer(
            0xE7012003U, CpuTarget::kArm11, state, memory);
    assert(subtractStore.status == ArmMemoryTransferStatus::kExecuted);
    assert(subtractStore.address == 12U);
    // LSL #2 register offset: R3=4, so the effective offset is 16.
    assert(writeArmRegister(state, 1U, 16U));
    assert(writeArmRegister(state, 3U, 4U));
    assert(writeArmRegister(state, 2U, 0x0BADF00DU));
    const auto shiftedStore = executeArmA32MemoryTransfer(
            0xE7812103U, CpuTarget::kArm11, state, memory);
    assert(shiftedStore.status == ArmMemoryTransferStatus::kExecuted);
    assert(shiftedStore.address == 32U && !shiftedStore.load);
    const auto shiftedLoad = executeArmA32MemoryTransfer(
            0xE7915103U, CpuTarget::kArm11, state, memory);
    assert(shiftedLoad.status == ArmMemoryTransferStatus::kExecuted);
    assert(shiftedLoad.address == 32U && shiftedLoad.load);
    assert(readArmRegister(state, 5U, value) && value == 0x0BADF00DU);
    // LSR #0 encodes LSR #32, so the offset is zero.
    const auto lsr32 = executeArmA32MemoryTransfer(
            0xE7812023U, CpuTarget::kArm11, state, memory);
    assert(lsr32.status == ArmMemoryTransferStatus::kExecuted);
    assert(lsr32.address == 16U);
    // LSR #1 gives 2, and byte transfers permit this unaligned address.
    const auto lsr = executeArmA32MemoryTransfer(
            0xE7C120A3U, CpuTarget::kArm11, state, memory);
    assert(lsr.status == ArmMemoryTransferStatus::kExecuted);
    assert(lsr.address == 18U);
    // Register-specified shifts remain invalid for this encoding.
    const auto registerShift = executeArmA32MemoryTransfer(
            0xE7812113U, CpuTarget::kArm11, state, memory);
    assert(registerShift.status == ArmMemoryTransferStatus::kUnsupportedEncoding);
    const auto pcOffset = executeArmA32MemoryTransfer(
            0xE781200FU, CpuTarget::kArm11, state, memory);
    assert(pcOffset.status == ArmMemoryTransferStatus::kInvalidRegister);
    // ASR #3 and ROR #3 address calculations, with no CPSR flag changes.
    assert(writeArmRegister(state, 1U, 16U));
    assert(writeArmRegister(state, 3U, 32U));
    const auto asrOffset = executeArmA32MemoryTransfer(
            0xE7D121C3U, CpuTarget::kArm11, state, memory);
    assert(asrOffset.status == ArmMemoryTransferStatus::kExecuted);
    assert(asrOffset.address == 20U);
    const auto rorOffset = executeArmA32MemoryTransfer(
            0xE7D121E3U, CpuTarget::kArm11, state, memory);
    assert(rorOffset.status == ArmMemoryTransferStatus::kExecuted);
    assert(rorOffset.address == 20U);
    // ASR #0 encodes ASR #32; a negative offset becomes all ones.
    assert(writeArmRegister(state, 3U, 0x80000000U));
    const auto asr32 = executeArmA32MemoryTransfer(
            0xE7D12043U, CpuTarget::kArm11, state, memory);
    assert(asr32.status == ArmMemoryTransferStatus::kAddressOverflow);
    // RRX uses CPSR.C as bit 31 and must not change the flags.
    assert(writeArmRegister(state, 3U, 8U));
    writeArmStatusFlag(state, ArmStatusFlag::Carry, false);
    const auto rrx = executeArmA32MemoryTransfer(
            0xE7D12063U, CpuTarget::kArm11, state, memory);
    assert(rrx.status == ArmMemoryTransferStatus::kExecuted);
    assert(rrx.address == 20U);
    assert(!readArmStatusFlag(state, ArmStatusFlag::Carry));
    writeArmStatusFlag(state, ArmStatusFlag::Carry, true);
    const auto rrxCarry = executeArmA32MemoryTransfer(
            0xE7D12063U, CpuTarget::kArm11, state, memory);
    assert(rrxCarry.status == ArmMemoryTransferStatus::kMemoryOutOfRange);
    assert(rrxCarry.address == 0x80000014U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    writeArmStatusFlag(state, ArmStatusFlag::Carry, false);
    // Byte transfers support unaligned addresses and zero-extend loads.
    assert(writeArmRegister(state, 1U, 16U));
    assert(writeArmRegister(state, 2U, 0x1234ABCDU));
    const auto byteStore = executeArmA32MemoryTransfer(
            0xE5C12006U, CpuTarget::kArm11, state, memory);
    assert(byteStore.status == ArmMemoryTransferStatus::kExecuted);
    assert(byteStore.address == 22U && byteStore.value == 0x1234ABCDU);
    std::uint8_t byteValue = 0U;
    assert(memory.read8(22U, byteValue) && byteValue == 0xCDU);
    assert(writeArmRegister(state, 3U, 0xFFFFFFFFU));
    const auto byteLoad = executeArmA32MemoryTransfer(
            0xE5D13006U, CpuTarget::kArm11, state, memory);
    assert(byteLoad.status == ArmMemoryTransferStatus::kExecuted);
    assert(byteLoad.address == 22U && byteLoad.load && byteLoad.value == 0xCDU);
    assert(readArmRegister(state, 3U, value) && value == 0xCDU);
    // Post-indexed transfers access the original base, then update Rn.
    assert(writeArmRegister(state, 1U, 24U));
    assert(writeArmRegister(state, 2U, 0x55667788U));
    const auto postStore = executeArmA32MemoryTransfer(
            0xE4812004U, CpuTarget::kArm11, state, memory);
    assert(postStore.status == ArmMemoryTransferStatus::kExecuted);
    assert(postStore.address == 24U && postStore.value == 0x55667788U);
    assert(readArmRegister(state, 1U, value) && value == 28U);
    // Post-indexed load uses the original base before updating it.
    const auto postLoad = executeArmA32MemoryTransfer(
            0xE4913004U, CpuTarget::kArm11, state, memory);
    assert(postLoad.status == ArmMemoryTransferStatus::kExecuted);
    assert(postLoad.address == 28U && postLoad.value == 0U);
    assert(readArmRegister(state, 1U, value) && value == 32U);
    // Pre-indexed writeback stores at the adjusted address and then updates Rn.
    assert(writeArmRegister(state, 1U, 16U));
    assert(writeArmRegister(state, 2U, 0x11223344U));
    const auto preWriteback = executeArmA32MemoryTransfer(
            0xE5A12004U, CpuTarget::kArm11, state, memory);
    assert(preWriteback.status == ArmMemoryTransferStatus::kExecuted);
    assert(preWriteback.address == 20U);
    assert(readArmRegister(state, 1U, value) && value == 20U);
    // A failed post-indexed memory access must not update the base register.
    assert(writeArmRegister(state, 1U, 64U));
    const auto failedPost = executeArmA32MemoryTransfer(
            0xE4913004U, CpuTarget::kArm11, state, memory);
    assert(failedPost.status == ArmMemoryTransferStatus::kMemoryOutOfRange);
    assert(readArmRegister(state, 1U, value) && value == 64U);
    // The unprivileged P=0,W=1 encoding and base/destination overlap are rejected.
    const auto unprivileged = executeArmA32MemoryTransfer(
            0xE4B13004U, CpuTarget::kArm11, state, memory);
    assert(unprivileged.status == ArmMemoryTransferStatus::kUnsupportedEncoding);
    const auto overlap = executeArmA32MemoryTransfer(
            0xE4911004U, CpuTarget::kArm11, state, memory);
    assert(overlap.status == ArmMemoryTransferStatus::kUnsupportedEncoding);
    // ARM9 and ARM11 share this bounded transfer subset.
    assert(writeArmRegister(state, 1U, 16U));
    assert(writeArmRegister(state, 2U, 0x89ABCDEFU));
    const auto arm9Store = executeArmA32MemoryTransfer(
            0xE5812004U, CpuTarget::kArm9, state, memory);
    assert(arm9Store.status == ArmMemoryTransferStatus::kExecuted);
    assert(arm9Store.address == 20U && !arm9Store.load);
    const auto arm9Load = executeArmA32MemoryTransfer(
            0xE5914004U, CpuTarget::kArm9, state, memory);
    assert(arm9Load.status == ArmMemoryTransferStatus::kExecuted);
    assert(readArmRegister(state, 4U, value) && value == 0x89ABCDEFU);
    // A failed condition must not perform post-index writeback.
    const auto skippedPost = executeArmA32MemoryTransfer(
            0x04914004U, CpuTarget::kArm9, state, memory);
    assert(skippedPost.status == ArmMemoryTransferStatus::kConditionFailed);
    assert(readArmRegister(state, 1U, value) && value == 16U);
    assert(readArmRegister(state, 4U, value) && value == 0x89ABCDEFU);
    // Failed stores must not change memory or the base register.
    assert(writeArmRegister(state, 1U, 60U));
    assert(writeArmRegister(state, 2U, 0xFFFFFFFFU));
    assert(memory.write32(60U, 0x12345678U));
    const auto failedStore = executeArmA32MemoryTransfer(
            0xE5A12004U, CpuTarget::kArm11, state, memory);
    assert(failedStore.status == ArmMemoryTransferStatus::kMemoryOutOfRange);
    assert(readArmRegister(state, 1U, value) && value == 60U);
    assert(memory.read32(60U, value) && value == 0x12345678U);
    // A failed condition must not access an out-of-range address.
    const auto skippedInvalid = executeArmA32MemoryTransfer(
            0x05A12004U, CpuTarget::kArm11, state, memory);
    assert(skippedInvalid.status == ArmMemoryTransferStatus::kConditionFailed);
    assert(readArmRegister(state, 1U, value) && value == 60U);
    assert(memory.read32(60U, value) && value == 0x12345678U);
    // Byte post-indexed decrement uses the original address and updates Rn.
    assert(writeArmRegister(state, 1U, 25U));
    assert(writeArmRegister(state, 2U, 0x123456ABU));
    const auto bytePostStore = executeArmA32MemoryTransfer(
            0xE4412003U, CpuTarget::kArm11, state, memory);
    assert(bytePostStore.status == ArmMemoryTransferStatus::kExecuted);
    assert(bytePostStore.address == 25U && !bytePostStore.load);
    assert(memory.read8(25U, byteValue) && byteValue == 0xABU);
    assert(readArmRegister(state, 1U, value) && value == 22U);
    // A pre-indexed byte load with decrement and writeback.
    assert(memory.write8(19U, 0x5CU));
    const auto bytePreLoad = executeArmA32MemoryTransfer(
            0xE5713003U, CpuTarget::kArm11, state, memory);
    assert(bytePreLoad.status == ArmMemoryTransferStatus::kExecuted);
    assert(bytePreLoad.address == 19U && bytePreLoad.load);
    assert(readArmRegister(state, 1U, value) && value == 19U);
    assert(readArmRegister(state, 3U, value) && value == 0x5CU);
    // A failed byte store must not change the base or the last valid byte.
    assert(writeArmRegister(state, 1U, 64U));
    assert(memory.write8(63U, 0x5AU));
    const auto byteFailed = executeArmA32MemoryTransfer(
            0xE4C12001U, CpuTarget::kArm11, state, memory);
    assert(byteFailed.status == ArmMemoryTransferStatus::kMemoryOutOfRange);
    assert(readArmRegister(state, 1U, value) && value == 64U);
    assert(memory.read8(63U, byteValue) && byteValue == 0x5AU);
    // Subtracting a register offset with post-indexing updates only after access.
    assert(writeArmRegister(state, 1U, 32U));
    assert(writeArmRegister(state, 2U, 0x11223344U));
    assert(writeArmRegister(state, 3U, 8U));
    const auto subtractPost = executeArmA32MemoryTransfer(
            0xE6012003U, CpuTarget::kArm11, state, memory);
    assert(subtractPost.status == ArmMemoryTransferStatus::kExecuted);
    assert(subtractPost.address == 32U);
    assert(readArmRegister(state, 1U, value) && value == 24U);
    assert(memory.read32(32U, value) && value == 0x11223344U);
    // Reject overlapping writeback without changing memory or registers.
    const auto overlapStore = executeArmA32MemoryTransfer(
            0xE5A11004U, CpuTarget::kArm11, state, memory);
    assert(overlapStore.status == ArmMemoryTransferStatus::kUnsupportedEncoding);
    assert(readArmRegister(state, 1U, value) && value == 24U);
    assert(memory.read32(32U, value) && value == 0x11223344U);
    // A failed unaligned word store must preserve both base and memory.
    assert(writeArmRegister(state, 1U, 31U));
    const auto unalignedStore = executeArmA32MemoryTransfer(
            0xE4A12004U, CpuTarget::kArm11, state, memory);
    assert(unalignedStore.status == ArmMemoryTransferStatus::kUnsupportedEncoding);
    const auto unalignedWrite = executeArmA32MemoryTransfer(
            0xE4812004U, CpuTarget::kArm11, state, memory);
    assert(unalignedWrite.status == ArmMemoryTransferStatus::kUnalignedAddress);
    assert(readArmRegister(state, 1U, value) && value == 31U);
    assert(memory.read32(32U, value) && value == 0x11223344U);
    // LDMIA R1!, {R2,R3}: stage all reads before changing registers.
    assert(writeArmRegister(state, 1U, 16U));
    assert(memory.write32(16U, 0x11111111U));
    assert(memory.write32(20U, 0x22222222U));
    const auto ldm = executeArmA32MemoryTransfer(0xE8B1000CU, CpuTarget::kArm11, state, memory);
    assert(ldm.status == ArmMemoryTransferStatus::kExecuted);
    assert(readArmRegister(state, 1U, value) && value == 24U);
    assert(readArmRegister(state, 2U, value) && value == 0x11111111U);
    assert(readArmRegister(state, 3U, value) && value == 0x22222222U);
    // LDMDB R1!, {R2,R3} reads the same addresses in ascending order.
    const auto ldmdb = executeArmA32MemoryTransfer(0xE931000CU, CpuTarget::kArm11, state, memory);
    assert(ldmdb.status == ArmMemoryTransferStatus::kExecuted && ldmdb.address == 16U);
    assert(readArmRegister(state, 1U, value) && value == 16U);
    // Crossing the end of memory must not partially update registers.
    assert(writeArmRegister(state, 1U, 60U));
    assert(writeArmRegister(state, 2U, 0xABCDEF01U));
    const auto failedLdm = executeArmA32MemoryTransfer(0xE8B1000CU, CpuTarget::kArm11, state, memory);
    assert(failedLdm.status == ArmMemoryTransferStatus::kMemoryOutOfRange);
    assert(readArmRegister(state, 1U, value) && value == 60U);
    assert(readArmRegister(state, 2U, value) && value == 0xABCDEF01U);
    const auto overlapLdm = executeArmA32MemoryTransfer(0xE8B10002U, CpuTarget::kArm11, state, memory);
    assert(overlapLdm.status == ArmMemoryTransferStatus::kUnsupportedEncoding);
    // STMIA R1!, {R2,R3} stores in ascending register order.
    assert(writeArmRegister(state, 1U, 16U));
    assert(writeArmRegister(state, 2U, 0x12345678U));
    assert(writeArmRegister(state, 3U, 0xABCDEF01U));
    const auto stm = executeArmA32MemoryTransfer(0xE8A1000CU, CpuTarget::kArm11, state, memory);
    assert(stm.status == ArmMemoryTransferStatus::kExecuted && !stm.load);
    assert(memory.read32(16U, value) && value == 0x12345678U);
    assert(memory.read32(20U, value) && value == 0xABCDEF01U);
    assert(readArmRegister(state, 1U, value) && value == 24U);
    // A later out-of-range word must not partially store earlier words.
    assert(writeArmRegister(state, 1U, 60U));
    assert(memory.write32(60U, 0x55555555U));
    const auto failedStm = executeArmA32MemoryTransfer(0xE8A1000CU, CpuTarget::kArm11, state, memory);
    assert(failedStm.status == ArmMemoryTransferStatus::kMemoryOutOfRange);
    assert(memory.read32(60U, value) && value == 0x55555555U);
    assert(readArmRegister(state, 1U, value) && value == 60U);
    // A32 LDM/STM must use secondary guest-memory banks, not sizeBytes().
    std::array<std::uint8_t, 8U> secondaryBank{};
    assert(memory.mapBank(secondaryBank.data(), secondaryBank.size(), 0x1000U, true));
    assert(memory.write32(0x1000U, 0x13572468U));
    assert(memory.write32(0x1004U, 0x24681357U));
    assert(writeArmRegister(state, 1U, 0x1000U));
    const auto bankLdm = executeArmA32MemoryTransfer(
            0xE8B1000CU, CpuTarget::kArm11, state, memory);
    assert(bankLdm.status == ArmMemoryTransferStatus::kExecuted);
    assert(readArmRegister(state, 1U, value) && value == 0x1008U);
    assert(readArmRegister(state, 2U, value) && value == 0x13572468U);
    assert(readArmRegister(state, 3U, value) && value == 0x24681357U);
    assert(writeArmRegister(state, 1U, 0x1000U));
    assert(writeArmRegister(state, 2U, 0xAAAAAAAAU));
    assert(writeArmRegister(state, 3U, 0xBBBBBBBBU));
    const auto bankStm = executeArmA32MemoryTransfer(
            0xE8A1000CU, CpuTarget::kArm9, state, memory);
    assert(bankStm.status == ArmMemoryTransferStatus::kExecuted);
    assert(memory.read32(0x1000U, value) && value == 0xAAAAAAAAU);
    assert(memory.read32(0x1004U, value) && value == 0xBBBBBBBBU);
    assert(readArmRegister(state, 1U, value) && value == 0x1008U);
    // A failed second word must leave the first word and CPU state untouched.
    std::array<std::uint8_t, 4U> shortBank{};
    ArmMemoryBus shortMemory(bytes.data(), bytes.size());
    assert(shortMemory.mapBank(shortBank.data(), shortBank.size(), 0x2000U, true));
    assert(shortMemory.write32(0x2000U, 0x55667788U));
    assert(writeArmRegister(state, 1U, 0x2000U));
    assert(writeArmRegister(state, 2U, 0xDEADBEEFU));
    assert(writeArmRegister(state, 3U, 0xCAFEBABEU));
    const auto shortStm = executeArmA32MemoryTransfer(
            0xE8A1000CU, CpuTarget::kArm11, state, shortMemory);
    assert(shortStm.status == ArmMemoryTransferStatus::kMemoryOutOfRange);
    assert(shortMemory.read32(0x2000U, value) && value == 0x55667788U);
    assert(readArmRegister(state, 1U, value) && value == 0x2000U);
    // A failed second LDM read must not commit the first destination register.
    assert(writeArmRegister(state, 2U, 0x11112222U));
    assert(writeArmRegister(state, 3U, 0x33334444U));
    const auto shortLdm = executeArmA32MemoryTransfer(
            0xE8B1000CU, CpuTarget::kArm11, state, shortMemory);
    assert(shortLdm.status == ArmMemoryTransferStatus::kMemoryOutOfRange);
    assert(readArmRegister(state, 1U, value) && value == 0x2000U);
    assert(readArmRegister(state, 2U, value) && value == 0x11112222U);
    assert(readArmRegister(state, 3U, value) && value == 0x33334444U);
    // LDMIB R1!, {R2,R3}: increment-before addressing.
    assert(writeArmRegister(state, 1U, 12U));
    assert(memory.write32(16U, 0x10203040U));
    assert(memory.write32(20U, 0x50607080U));
    const auto ldmib = executeArmA32MemoryTransfer(
            0xE9B1000CU, CpuTarget::kArm11, state, memory);
    assert(ldmib.status == ArmMemoryTransferStatus::kExecuted);
    assert(ldmib.address == 16U);
    assert(readArmRegister(state, 1U, value) && value == 20U);
    assert(readArmRegister(state, 2U, value) && value == 0x10203040U);
    assert(readArmRegister(state, 3U, value) && value == 0x50607080U);

    // STMDB R1!, {R2,R3}: decrement-before stores in ascending register order.
    assert(writeArmRegister(state, 1U, 24U));
    assert(writeArmRegister(state, 2U, 0x0A0B0C0DU));
    assert(writeArmRegister(state, 3U, 0x1A1B1C1DU));
    const auto stmdb = executeArmA32MemoryTransfer(
            0xE921000CU, CpuTarget::kArm9, state, memory);
    assert(stmdb.status == ArmMemoryTransferStatus::kExecuted && !stmdb.load);
    assert(stmdb.address == 16U);
    assert(memory.read32(16U, value) && value == 0x0A0B0C0DU);
    assert(memory.read32(20U, value) && value == 0x1A1B1C1DU);
    assert(readArmRegister(state, 1U, value) && value == 16U);
    // Increment-before LDM must not partially commit registers when the
    // second word is outside a short secondary bank.
    std::array<std::uint8_t, 4U> ibShortBank{};
    ArmMemoryBus ibShortMemory(bytes.data(), bytes.size());
    assert(ibShortMemory.mapBank(ibShortBank.data(), ibShortBank.size(), 0x3000U, true));
    assert(ibShortMemory.write32(0x3000U, 0xAABBCCDDU));
    assert(writeArmRegister(state, 1U, 0x2FFCU));
    assert(writeArmRegister(state, 2U, 0x11111111U));
    assert(writeArmRegister(state, 3U, 0x22222222U));
    const auto failedLdmib = executeArmA32MemoryTransfer(
            0xE9B1000CU, CpuTarget::kArm11, state, ibShortMemory);
    assert(failedLdmib.status == ArmMemoryTransferStatus::kMemoryOutOfRange);
    assert(readArmRegister(state, 1U, value) && value == 0x2FFCU);
    assert(readArmRegister(state, 2U, value) && value == 0x11111111U);
    assert(readArmRegister(state, 3U, value) && value == 0x22222222U);

    // Decrement-before STM must validate every destination before writing.
    std::array<std::uint8_t, 4U> dbShortBank{};
    ArmMemoryBus dbShortMemory(bytes.data(), bytes.size());
    assert(dbShortMemory.mapBank(dbShortBank.data(), dbShortBank.size(), 0x4000U, true));
    assert(dbShortMemory.write32(0x4000U, 0x55667788U));
    assert(writeArmRegister(state, 1U, 0x4008U));
    assert(writeArmRegister(state, 2U, 0x0A0B0C0DU));
    assert(writeArmRegister(state, 3U, 0x1A1B1C1DU));
    const auto failedStmdb = executeArmA32MemoryTransfer(
            0xE921000CU, CpuTarget::kArm9, state, dbShortMemory);
    assert(failedStmdb.status == ArmMemoryTransferStatus::kMemoryOutOfRange);
    assert(dbShortMemory.read32(0x4000U, value) && value == 0x55667788U);
    assert(readArmRegister(state, 1U, value) && value == 0x4008U);
    // Address-space edge: a no-writeback IA transfer may legally access
    // the final two words without requiring the post-transfer base to fit.
    std::array<std::uint8_t, 8U> topBank{};
    ArmMemoryBus topMemory(bytes.data(), bytes.size());
    assert(topMemory.mapBank(topBank.data(), topBank.size(), 0xFFFFFFF8U, true));
    assert(topMemory.write32(0xFFFFFFF8U, 0x1122AABBU));
    assert(topMemory.write32(0xFFFFFFFCU, 0x3344CCDDU));
    assert(writeArmRegister(state, 1U, 0xFFFFFFF8U));
    const auto topLdm = executeArmA32MemoryTransfer(
            0xE891000CU, CpuTarget::kArm11, state, topMemory);
    assert(topLdm.status == ArmMemoryTransferStatus::kExecuted);
    assert(topLdm.address == 0xFFFFFFF8U);
    assert(readArmRegister(state, 2U, value) && value == 0x1122AABBU);
    assert(readArmRegister(state, 3U, value) && value == 0x3344CCDDU);
    assert(readArmRegister(state, 1U, value) && value == 0xFFFFFFF8U);
    // The corresponding writeback would wrap the 32-bit base and is rejected.
    assert(writeArmRegister(state, 1U, 0xFFFFFFF8U));
    assert(writeArmRegister(state, 2U, 0x55667788U));
    assert(writeArmRegister(state, 3U, 0x99AABBCCU));
    const auto topLdmWriteback = executeArmA32MemoryTransfer(
            0xE8B1000CU, CpuTarget::kArm11, state, topMemory);
    assert(topLdmWriteback.status == ArmMemoryTransferStatus::kAddressOverflow);
    assert(readArmRegister(state, 1U, value) && value == 0xFFFFFFF8U);
    assert(readArmRegister(state, 2U, value) && value == 0x55667788U);
    assert(readArmRegister(state, 3U, value) && value == 0x99AABBCCU);
    // STM without writeback can also fill the final two words.
    const auto topStm = executeArmA32MemoryTransfer(
            0xE881000CU, CpuTarget::kArm9, state, topMemory);
    assert(topStm.status == ArmMemoryTransferStatus::kExecuted);
    assert(topMemory.read32(0xFFFFFFF8U, value) && value == 0x55667788U);
    assert(topMemory.read32(0xFFFFFFFCU, value) && value == 0x99AABBCCU);
    // A decrement-before load can access address zero without writeback.
    std::array<std::uint8_t, 8U> bottomBank{};
    ArmMemoryBus bottomMemory(bytes.data(), bytes.size(), nullptr, 0U, 0x1000U);
    assert(bottomMemory.mapBank(bottomBank.data(), bottomBank.size(), 0U, true));
    assert(bottomMemory.write32(0U, 0x01020304U));
    assert(bottomMemory.write32(4U, 0x05060708U));
    assert(writeArmRegister(state, 1U, 8U));
    const auto bottomLdm = executeArmA32MemoryTransfer(
            0xE911000CU, CpuTarget::kArm11, state, bottomMemory);
    assert(bottomLdm.status == ArmMemoryTransferStatus::kExecuted);
    assert(bottomLdm.address == 0U);
    assert(readArmRegister(state, 2U, value) && value == 0x01020304U);
    assert(readArmRegister(state, 3U, value) && value == 0x05060708U);
    // Decrement-before writeback from a base smaller than the transfer size
    // must fail without committing memory or register changes.
    assert(writeArmRegister(state, 1U, 4U));
    assert(writeArmRegister(state, 2U, 0xA0A0A0A0U));
    assert(writeArmRegister(state, 3U, 0xB0B0B0B0U));
    const auto bottomLdmWriteback = executeArmA32MemoryTransfer(
            0xE931000CU, CpuTarget::kArm11, state, bottomMemory);
    assert(bottomLdmWriteback.status == ArmMemoryTransferStatus::kAddressOverflow);
    assert(readArmRegister(state, 1U, value) && value == 4U);
    assert(readArmRegister(state, 2U, value) && value == 0xA0A0A0A0U);
    assert(readArmRegister(state, 3U, value) && value == 0xB0B0B0B0U);
    // A32 extra transfers: unsigned halfword store/load and signed byte/halfword loads.
    assert(writeArmRegister(state, 1U, 24U));
    assert(writeArmRegister(state, 2U, 0x1234ABCDU));
    const auto strh = executeArmA32MemoryTransfer(0xE1C120B0U, CpuTarget::kArm11, state, memory);
    assert(strh.status == ArmMemoryTransferStatus::kExecuted && strh.address == 24U && !strh.load);
    std::uint16_t halfValue = 0U;
    assert(memory.read16(24U, halfValue) && halfValue == 0xABCDU);
    const auto ldrh = executeArmA32MemoryTransfer(0xE1D130B0U, CpuTarget::kArm11, state, memory);
    assert(ldrh.status == ArmMemoryTransferStatus::kExecuted && ldrh.load && ldrh.value == 0xABCDU);
    assert(readArmRegister(state, 3U, value) && value == 0xABCDU);
    assert(memory.write8(25U, 0x80U));
    const auto ldrsb = executeArmA32MemoryTransfer(0xE1D140D1U, CpuTarget::kArm11, state, memory);
    assert(ldrsb.status == ArmMemoryTransferStatus::kExecuted && ldrsb.value == 0xFFFFFF80U);
    assert(readArmRegister(state, 4U, value) && value == 0xFFFFFF80U);
    assert(memory.write16(26U, 0x8001U));
    const auto ldrsh = executeArmA32MemoryTransfer(0xE1D150F2U, CpuTarget::kArm11, state, memory);
    assert(ldrsh.status == ArmMemoryTransferStatus::kExecuted && ldrsh.value == 0xFFFF8001U);
    assert(readArmRegister(state, 5U, value) && value == 0xFFFF8001U);
    assert(writeArmRegister(state, 1U, 24U));
    const auto postLdrh = executeArmA32MemoryTransfer(0xE0D130B2U, CpuTarget::kArm11, state, memory);
    assert(postLdrh.status == ArmMemoryTransferStatus::kExecuted && postLdrh.address == 24U);
    assert(readArmRegister(state, 1U, value) && value == 26U);
    assert(writeArmRegister(state, 1U, 63U));
    const auto badLdrh = executeArmA32MemoryTransfer(0xE1D130B0U, CpuTarget::kArm11, state, memory);
    assert(badLdrh.status == ArmMemoryTransferStatus::kUnalignedAddress);
    assert(readArmRegister(state, 1U, value) && value == 63U);
    // CXI process permissions gate actual A32 data reads and writes.
    CxiProcessImagePlan cxiPlan{};
    cxiPlan.segments[0] = {0x1000U, 1U, 0x800U, 0x1000U};
    cxiPlan.segments[1] = {0x3000U, 1U, 0x400U, 0x1000U};
    cxiPlan.segments[2] = {0x5000U, 2U, 0x1000U, 0x2000U};
    cxiPlan.stackSizeBytes = 0x1000U;
    CxiProcessAccessPolicy cxiPolicy{};
    assert(cxiPolicy.initialize(cxiPlan, 0x8000U));
    std::array<std::uint8_t, 0x8000U> cxiBytes{};
    ArmMemoryBus cxiMemory(cxiBytes.data(), cxiBytes.size(), nullptr, 0U, 0x1000U);
    assert(cxiMemory.write32(0x5000U, 0x11223344U));
    assert(cxiMemory.write32(0x3000U, 0x55667788U));
    assert(writeArmRegister(state, 1U, 0x5000U));
    assert(writeArmRegister(state, 2U, 0xAABBCCDDU));
    const auto cxiDataStore = executeArmA32MemoryTransfer(
            0xE5812000U, CpuTarget::kArm11, state, cxiMemory, cxiPolicy);
    assert(cxiDataStore.status == ArmMemoryTransferStatus::kExecuted);
    assert(cxiMemory.read32(0x5000U, value) && value == 0xAABBCCDDU);
    assert(writeArmRegister(state, 1U, 0x1000U));
    const auto cxiTextStore = executeArmA32MemoryTransfer(
            0xE5812000U, CpuTarget::kArm11, state, cxiMemory, cxiPolicy);
    assert(cxiTextStore.status == ArmMemoryTransferStatus::kAccessDenied);
    assert(cxiMemory.read32(0x1000U, value) && value == 0U);
    assert(writeArmRegister(state, 1U, 0x3000U));
    const auto cxiRodataLoad = executeArmA32MemoryTransfer(
            0xE5913000U, CpuTarget::kArm11, state, cxiMemory, cxiPolicy);
    assert(cxiRodataLoad.status == ArmMemoryTransferStatus::kExecuted);
    assert(readArmRegister(state, 3U, value) && value == 0x55667788U);
    assert(writeArmRegister(state, 2U, 0xDEADBEEFU));
    const auto cxiRodataStore = executeArmA32MemoryTransfer(
            0xE5812000U, CpuTarget::kArm11, state, cxiMemory, cxiPolicy);
    assert(cxiRodataStore.status == ArmMemoryTransferStatus::kAccessDenied);
    assert(cxiMemory.read32(0x3000U, value) && value == 0x55667788U);
    assert(writeArmRegister(state, 1U, 0x7000U));
    assert(writeArmRegister(state, 3U, 0xCAFEBABEU));
    const auto cxiOutsideLoad = executeArmA32MemoryTransfer(
            0xE5913000U, CpuTarget::kArm11, state, cxiMemory, cxiPolicy);
    assert(cxiOutsideLoad.status == ArmMemoryTransferStatus::kAccessDenied);
    assert(readArmRegister(state, 3U, value) && value == 0xCAFEBABEU);

    // STM must validate every word before committing any store. The first
    // word is inside the writable data region; the second is outside it.
    assert(cxiMemory.write32(0x6FFCU, 0x11111111U));
    assert(cxiMemory.write32(0x7000U, 0x22222222U));
    assert(writeArmRegister(state, 1U, 0x6FFCU));
    assert(writeArmRegister(state, 2U, 0xAAAAAAAAU));
    assert(writeArmRegister(state, 3U, 0xBBBBBBBBU));
    const auto cxiPartialStm = executeArmA32MemoryTransfer(
            0xE8A1000CU, CpuTarget::kArm11, state, cxiMemory, cxiPolicy);
    assert(cxiPartialStm.status == ArmMemoryTransferStatus::kAccessDenied);
    assert(cxiMemory.read32(0x6FFCU, value) && value == 0x11111111U);
    assert(cxiMemory.read32(0x7000U, value) && value == 0x22222222U);
    assert(readArmRegister(state, 1U, value) && value == 0x6FFCU);

    // LDM may read a complete register list only when every word is permitted.
    assert(writeArmRegister(state, 1U, 0x6FFCU));
    assert(writeArmRegister(state, 4U, 0x44444444U));
    assert(writeArmRegister(state, 5U, 0x55555555U));
    const auto cxiPartialLdm = executeArmA32MemoryTransfer(
            0xE8910030U, CpuTarget::kArm11, state, cxiMemory, cxiPolicy);
    assert(cxiPartialLdm.status == ArmMemoryTransferStatus::kAccessDenied);
    assert(readArmRegister(state, 4U, value) && value == 0x44444444U);
    assert(readArmRegister(state, 5U, value) && value == 0x55555555U);
    std::cout << "ARM bounded memory transfer tests passed\n";
    return 0;
}
