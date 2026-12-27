#include "arm_thumb_step.h"
#include "arm_thumb_memory.h"
#include <array>
#include <cassert>
using namespace cyber3ds;
int main() {
    std::array<std::uint8_t,32> bytes{};
    ArmMemoryBus mem(bytes.data(),bytes.size());
    ArmCpuState s{};
    writeArmInstructionSetState(s,ArmInstructionSetState::kThumb);
    s.registers[1]=16;
    s.registers[0]=0x12345678U;
    // STR r0,[r1,#4]; LDR r2,[r1,#4]
    assert(mem.write16(0,0x6048));
    assert(mem.write16(2,0x684A));
    auto a=executeArmThumbFetchedStep(0,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kExecuted && s.registers[15]==2);
    std::uint32_t value=0;
    assert(mem.read32(20,value) && value==0x12345678U);
    a=executeArmThumbFetchedStep(2,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kExecuted && s.registers[2]==value && s.registers[15]==4);
    s.registers[1]=31;
    a=executeArmThumbFetchedStep(2,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kUnsupported && s.registers[15]==4 && s.registers[2]==value);
    s.registers[1]=32;
    a=executeArmThumbFetchedStep(0,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kDataAbort && s.registers[15]==4);
    // STRB r0,[r1,#3]; LDRB r2,[r1,#3], including zero extension.
    s.registers[1]=16;
    s.registers[0]=0x123456ABU;
    assert(mem.write16(0,0x70C8));
    assert(mem.write16(2,0x78CA));
    a=executeArmThumbFetchedStep(0,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kExecuted);
    std::uint8_t byte=0;
    assert(mem.read8(19,byte) && byte==0xAB);
    a=executeArmThumbFetchedStep(2,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kExecuted && s.registers[2]==0xAB && s.registers[15]==4);
    s.registers[1]=30;
    a=executeArmThumbFetchedStep(2,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kDataAbort && s.registers[2]==0xAB && s.registers[15]==4);
    s.registers[1]=0xFFFFFFFFU;
    a=executeArmThumbFetchedStep(0,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kUnsupported && s.registers[15]==4);
    // STRH r0,[r1,#4]; LDRH r2,[r1,#4].
    s.registers[1]=16;
    s.registers[0]=0x1234ABCDU;
    assert(mem.write16(0,0x8088));
    assert(mem.write16(2,0x888A));
    a=executeArmThumbFetchedStep(0,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kExecuted);
    std::uint16_t half=0;
    assert(mem.read16(20,half) && half==0xABCD);
    a=executeArmThumbFetchedStep(2,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kExecuted && s.registers[2]==0xABCD && s.registers[15]==4);
    s.registers[1]=17;
    a=executeArmThumbFetchedStep(2,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kUnsupported && s.registers[15]==4);
    s.registers[1]=30;
    a=executeArmThumbFetchedStep(0,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kDataAbort);
    // STR r3,[SP,#4]; LDR r4,[SP,#4].
    s.registers[13]=16;
    s.registers[3]=0xCAFEBABEU;
    assert(mem.write16(0,0x9301));
    assert(mem.write16(2,0x9C01));
    a=executeArmThumbFetchedStep(0,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kExecuted);
    assert(mem.read32(20,value) && value==0xCAFEBABEU);
    a=executeArmThumbFetchedStep(2,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kExecuted && s.registers[4]==value);
    s.registers[13]=17;
    a=executeArmThumbFetchedStep(2,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kUnsupported && s.registers[4]==value);
    s.registers[13]=0xFFFFFFFCU;
    a=executeArmThumbFetchedStep(0,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kUnsupported);
    s.registers[13]=28;
    a=executeArmThumbFetchedStep(2,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kDataAbort && s.registers[4]==value);
    // Register-offset STR/LDR, STRH/LDRH, STRB/LDRB and signed loads.
    s.registers[1]=16; s.registers[2]=4; s.registers[0]=0x89ABCDEFU;
    for (unsigned op=0; op<8; ++op) {
        assert(mem.write16(0,static_cast<std::uint16_t>(0x5088U | (op<<9U))));
        assert(mem.write32(20,0x89ABCDEFU));
        s.registers[0]=0x89ABCDEFU;
        a=executeArmThumbFetchedStep(0,s,mem);
        assert(a.executeStatus==ArmThumbExecuteStatus::kExecuted);
        const std::uint32_t expected[]={0x89ABCDEFU,0x89ABCDEFU,0x89ABCDEFU,0xFFFFFFEFU,0x89ABCDEFU,0xCDEFU,0xEFU,0xFFFFCDEFU};
        assert(s.registers[0]==expected[op]);
    }
    // Unaligned and out-of-range accesses must not modify destination or PC.
    assert(mem.write16(0,0x5888));
    s.registers[2]=1; s.registers[0]=123; s.registers[15]=4;
    a=executeArmThumbFetchedStep(0,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kUnsupported && s.registers[0]==123 && s.registers[15]==4);
    s.registers[2]=16;
    a=executeArmThumbFetchedStep(0,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kDataAbort && s.registers[0]==123);
    s.registers[1]=0xFFFFFFFFU; s.registers[2]=1;
    a=executeArmThumbFetchedStep(0,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kUnsupported);
    // PC-relative literal: PC is aligned after adding 4.
    assert(mem.write16(2,0x4902)); // LDR r1,[PC,#8], literal at 12
    assert(mem.write32(12,0x1234ABCDU));
    s.registers[15]=2; s.registers[1]=0;
    a=executeArmThumbFetchedStep(2,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kExecuted && s.registers[1]==0x1234ABCDU && s.registers[15]==4);
    assert(mem.write16(2,0x49FF)); // literal outside memory
    s.registers[15]=2;
    a=executeArmThumbFetchedStep(2,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kDataAbort && s.registers[1]==0x1234ABCDU && s.registers[15]==2);
    // ADR r2, PC-relative: align (instruction address + 4) to a word.
    assert(mem.write16(2, 0xA202));
    s.registers[15]=2;
    a=executeArmThumbFetchedStep(2,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kExecuted);
    assert(s.registers[2]==12 && s.registers[15]==4);
    // ADD r3, SP, #12.
    assert(mem.write16(0, 0xA903));
    s.registers[13]=16;
    a=executeArmThumbFetchedStep(0,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kExecuted);
    assert(s.registers[1]==28 && s.registers[15]==2);
    // Overflow must leave the destination and PC unchanged.
    s.registers[13]=0xFFFFFFFCU;
    s.registers[1]=77;
    s.registers[15]=0;
    a=executeArmThumbFetchedStep(0,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kUnsupported);
    assert(s.registers[1]==77 && s.registers[15]==0);
    // Thumb format 2: ADD/SUB register and immediate, including aliasing.
    for (unsigned op=0; op<4; ++op) {
        s.registers[1]=10; s.registers[2]=3; s.registers[15]=0;
        // Rd=Rs=r1, operand r2 or immediate 2.
        const auto ins=static_cast<std::uint16_t>(0x1889U | (op<<9U));
        assert(mem.write16(0,ins));
        a=executeArmThumbFetchedStep(0,s,mem);
        assert(a.executeStatus==ArmThumbExecuteStatus::kExecuted && s.registers[15]==2);
        const unsigned expected[]={13,7,12,8};
        assert(s.registers[1]==expected[op]);
    }
    // Carry and zero on addition, borrow on subtraction.
    s.registers[1]=0xFFFFFFFFU; s.registers[2]=1;
    assert(mem.write16(0,0x1889));
    a=executeArmThumbFetchedStep(0,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kExecuted && s.registers[1]==0);
    assert(readArmStatusFlag(s,ArmStatusFlag::Carry) && readArmStatusFlag(s,ArmStatusFlag::Zero));
    s.registers[1]=0; s.registers[2]=1;
    assert(mem.write16(0,0x1A89));
    a=executeArmThumbFetchedStep(0,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kExecuted && s.registers[1]==0xFFFFFFFFU);
    assert(!readArmStatusFlag(s,ArmStatusFlag::Carry));
    // Thumb format 4 logical register operations: AND, EOR, ORR, BIC, MVN.
    const std::uint16_t logicalInstructions[] = {
        0x4008U, // AND r0, r1
        0x4048U, // EOR r0, r1
        0x4308U, // ORR r0, r1
        0x4388U, // BIC r0, r1
        0x43C8U  // MVN r0, r1
    };
    const std::uint32_t logicalExpected[] = {
        0x00000000U, 0x000000FFU, 0x000000FFU, 0x000000F0U, 0xFFFFFFF0U
    };
    for (unsigned i = 0; i < 5; ++i) {
        s.registers[0] = 0x000000F0U;
        s.registers[1] = 0x0000000FU;
        s.registers[15] = 0U;
        assert(mem.write16(0, logicalInstructions[i]));
        a = executeArmThumbFetchedStep(0, s, mem);
        assert(a.executeStatus == ArmThumbExecuteStatus::kExecuted);
        assert(s.registers[0] == logicalExpected[i] && s.registers[15] == 2U);
        assert(readArmStatusFlag(s, ArmStatusFlag::Negative)
                == ((logicalExpected[i] & 0x80000000U) != 0U));
        assert(readArmStatusFlag(s, ArmStatusFlag::Zero) == (logicalExpected[i] == 0U));
    }
    // Logical operations update N/Z but preserve C/V.
    writeArmStatusFlag(s, ArmStatusFlag::Carry, true);
    writeArmStatusFlag(s, ArmStatusFlag::Overflow, true);
    s.registers[0] = 0U;
    s.registers[1] = 0U;
    assert(mem.write16(0, 0x4008U)); // AND r0, r1
    a = executeArmThumbFetchedStep(0, s, mem);
    assert(a.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(readArmStatusFlag(s, ArmStatusFlag::Zero));
    assert(readArmStatusFlag(s, ArmStatusFlag::Carry));
    assert(readArmStatusFlag(s, ArmStatusFlag::Overflow));
    // PUSH {r0, r2, lr} stores registers in ascending order and updates SP.
    s.registers[13]=28; s.registers[0]=0x11111111U;
    s.registers[2]=0x22222222U; s.registers[14]=0xEEEEEEEEU;
    assert(mem.write16(0,0xB505)); // PUSH {r0, r2, lr}
    s.registers[15]=0;
    a=executeArmThumbFetchedStep(0,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kExecuted);
    assert(s.registers[13]==16);
    assert(mem.read32(16,value) && value==0x11111111U);
    assert(mem.read32(20,value) && value==0x22222222U);
    assert(mem.read32(24,value) && value==0xEEEEEEEEU);
    // POP {r0, r2, pc} restores the listed registers and advances SP.
    assert(mem.write32(16,0xAAAAAAAAU));
    assert(mem.write32(20,0xBBBBBBBBU));
    assert(mem.write32(24,0x00000101U));
    assert(mem.write16(0,0xBD05)); // POP {r0, r2, pc}
    s.registers[13]=16; s.registers[15]=0;
    a=executeArmThumbFetchedStep(0,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kExecuted);
    assert(s.registers[0]==0xAAAAAAAAU && s.registers[2]==0xBBBBBBBBU);
    assert(s.registers[15]==0x100U && s.registers[13]==28U);
    // Empty lists, unaligned SP and out-of-range stacks are rejected without SP changes.
    assert(mem.write16(0,0xB400));
    s.registers[13]=16; s.registers[15]=0;
    a=executeArmThumbFetchedStep(0,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kUnsupported && s.registers[13]==16U);
    assert(mem.write16(0,0xB501));
    s.registers[13]=17; s.registers[15]=0;
    a=executeArmThumbFetchedStep(0,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kUnsupported && s.registers[13]==17U);
    assert(mem.write16(0,0xBD01));
    s.registers[13]=32; s.registers[15]=0;
    a=executeArmThumbFetchedStep(0,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kDataAbort && s.registers[13]==32U);
    // STMIA r1!, {r0, r2}: ascending register order and base writeback.
    s.registers[1]=8; s.registers[0]=0x11112222U; s.registers[2]=0x33334444U;
    assert(mem.write16(0,0xC105)); // STMIA r1!, {r0, r2}
    s.registers[15]=0;
    a=executeArmThumbFetchedStep(0,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kExecuted && s.registers[1]==16U);
    assert(mem.read32(8,value) && value==0x11112222U);
    assert(mem.read32(12,value) && value==0x33334444U);
    // LDMIA r1!, {r0, r2}: restore both values and write back base.
    assert(mem.write32(8,0xAAAABBBBU)); assert(mem.write32(12,0xCCCCDDDDU));
    assert(mem.write16(0,0xC905)); // LDMIA r1!, {r0, r2}
    s.registers[1]=8; s.registers[0]=0; s.registers[2]=0; s.registers[15]=0;
    a=executeArmThumbFetchedStep(0,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kExecuted);
    assert(s.registers[0]==0xAAAABBBBU && s.registers[2]==0xCCCCDDDDU);
    assert(s.registers[1]==16U && s.registers[15]==2U);
    // Empty list, base-in-list, unaligned base and out-of-range spans are rejected.
    assert(mem.write16(0,0xC100)); s.registers[1]=8; s.registers[15]=0;
    a=executeArmThumbFetchedStep(0,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kUnsupported && s.registers[1]==8U && s.registers[15]==0U);
    assert(mem.write16(0,0xC102)); s.registers[1]=8; s.registers[15]=0;
    a=executeArmThumbFetchedStep(0,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kUnsupported && s.registers[1]==8U);
    assert(mem.write16(0,0xC105)); s.registers[1]=9; s.registers[15]=0;
    a=executeArmThumbFetchedStep(0,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kUnsupported && s.registers[1]==9U);
    s.registers[1]=28; s.registers[0]=0x55556666U; s.registers[2]=0x77778888U;
    a=executeArmThumbFetchedStep(0,s,mem);
    assert(a.executeStatus==ArmThumbExecuteStatus::kDataAbort && s.registers[1]==28U);
    assert(mem.read32(28,value) && value!=0x55556666U);
    // LDMIA/STMIA must honor a separately mapped guest memory bank.
    std::array<std::uint8_t, 12> bank{};
    assert(mem.mapBank(bank.data(), bank.size(), 0x1000U, true));
    assert(mem.write32(0x1000U, 0x12345678U));
    assert(mem.write32(0x1004U, 0xABCDEF01U));
    assert(mem.write16(0, 0xC905)); // LDMIA r1!, {r0, r2}
    s.registers[1] = 0x1000U; s.registers[0] = 0U; s.registers[2] = 0U;
    s.registers[15] = 0U;
    a = executeArmThumbFetchedStep(0, s, mem);
    assert(a.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(s.registers[0] == 0x12345678U && s.registers[2] == 0xABCDEF01U);
    assert(s.registers[1] == 0x1008U && s.registers[15] == 2U);
    assert(mem.write16(0, 0xC105)); // STMIA r1!, {r0, r2}
    s.registers[1] = 0x1000U; s.registers[0] = 0x11112222U;
    s.registers[2] = 0x33334444U; s.registers[15] = 0U;
    a = executeArmThumbFetchedStep(0, s, mem);
    assert(a.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(mem.read32(0x1000U, value) && value == 0x11112222U);
    assert(mem.read32(0x1004U, value) && value == 0x33334444U);
    assert(s.registers[1] == 0x1008U && s.registers[15] == 2U);
    // PUSH/POP use the memory bus mappings, including the secondary bank.
    assert(mem.write16(0, 0xB505)); // PUSH {r0, r2, lr}
    s.registers[13] = 0x100CU; s.registers[0] = 0x10101010U;
    s.registers[2] = 0x20202020U; s.registers[14] = 0xEEEEEEEEU;
    s.registers[15] = 0U;
    a = executeArmThumbFetchedStep(0, s, mem);
    assert(a.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(s.registers[13] == 0x1000U);
    assert(mem.read32(0x1000U, value) && value == 0x10101010U);
    assert(mem.read32(0x1004U, value) && value == 0x20202020U);
    assert(mem.read32(0x1008U, value) && value == 0xEEEEEEEEU);
    assert(mem.write16(0, 0xBD05)); // POP {r0, r2, pc}
    assert(mem.write32(0x1000U, 0xAAAAAAAAU));
    assert(mem.write32(0x1004U, 0xBBBBBBBBU));
    assert(mem.write32(0x1008U, 0x00000101U));
    s.registers[13] = 0x1000U; s.registers[0] = 1U;
    s.registers[2] = 2U; s.registers[15] = 0U;
    a = executeArmThumbFetchedStep(0, s, mem);
    assert(a.executeStatus == ArmThumbExecuteStatus::kExecuted);
    assert(s.registers[0] == 0xAAAAAAAAU && s.registers[2] == 0xBBBBBBBBU);
    assert(s.registers[13] == 0x100CU && s.registers[15] == 0x100U);
    // POP must not partially update registers if a later stack read faults.
    assert(mem.write16(0, 0xBC03)); // POP {r0, r1}
    assert(mem.write32(28U, 0xDEADBEEFU));
    s.registers[13] = 28U; s.registers[0] = 0x11111111U;
    s.registers[1] = 0x22222222U; s.registers[15] = 0U;
    a = executeArmThumbFetchedStep(0, s, mem);
    assert(a.executeStatus == ArmThumbExecuteStatus::kDataAbort);
    assert(s.registers[0] == 0x11111111U && s.registers[1] == 0x22222222U);
    assert(s.registers[13] == 28U && s.registers[15] == 0U);
    // PUSH must validate the full frame before writing its first word.
    assert(mem.write16(0, 0xB403)); // PUSH {r0, r1}
    assert(mem.write32(28U, 0x13579BDFU));
    s.registers[13] = 36U; s.registers[0] = 0xAAAAAAAAU;
    s.registers[1] = 0xBBBBBBBBU; s.registers[15] = 0U;
    a = executeArmThumbFetchedStep(0, s, mem);
    assert(a.executeStatus == ArmThumbExecuteStatus::kDataAbort);
    assert(s.registers[13] == 36U && s.registers[15] == 0U);
    assert(mem.read32(28U, value) && value == 0x13579BDFU);

    // CXI policy-aware Thumb data accesses: data writes allowed, text writes
    // denied without mutation, rodata reads allowed, outside reads denied.
    {
        std::array<std::uint8_t, 0x4000> policyBytes{};
        ArmMemoryBus policyMem(policyBytes.data(), policyBytes.size(), nullptr, 0U, 0x1000U);
        CxiProcessImagePlan plan{};
        plan.segments[0] = {0x1000U, 1U, 0x100U, 0x1000U};
        plan.segments[1] = {0x2000U, 1U, 0x100U, 0x1000U};
        plan.segments[2] = {0x3000U, 1U, 0x100U, 0x1000U};
        plan.stackSizeBytes = 0x1000U;
        CxiProcessAccessPolicy policy;
        assert(policy.initialize(plan, 0x4000U));
        ArmCpuState ps{};
        writeArmInstructionSetState(ps, ArmInstructionSetState::kThumb);
        ps.registers[0] = 0xAABBCCDDU;
        ps.registers[1] = 0x3000U;
        assert(executeArmThumbMemory(ps, 0x6048U, policyMem, policy)
                == ArmThumbExecuteStatus::kExecuted); // STR r0,[r1,#4]
        std::uint32_t word = 0U;
        assert(policyMem.read32(0x3004U, word) && word == 0xAABBCCDDU);
        ps.registers[1] = 0x1000U;
        assert(executeArmThumbMemory(ps, 0x6048U, policyMem, policy)
                == ArmThumbExecuteStatus::kDataAbort);
        assert(policyMem.read32(0x1004U, word) && word == 0U);
        assert(policyMem.write32(0x2004U, 0x12345678U));
        ps.registers[1] = 0x2000U;
        assert(executeArmThumbMemory(ps, 0x684AU, policyMem, policy)
                == ArmThumbExecuteStatus::kExecuted); // LDR r2,[r1,#4]
        assert(ps.registers[2] == 0x12345678U);
        ps.registers[1] = 0x5000U;
        ps.registers[2] = 0xCAFEBABEU;
        assert(executeArmThumbMemory(ps, 0x684AU, policyMem, policy)
                == ArmThumbExecuteStatus::kDataAbort);
        assert(ps.registers[2] == 0xCAFEBABEU);
    }
    return 0;
}
