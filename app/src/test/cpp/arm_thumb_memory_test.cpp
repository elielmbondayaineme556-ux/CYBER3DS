#include "arm_thumb_step.h"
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
    assert(a.executeStatus==ArmThumbExecuteStatus::kUnsupported && s.registers[15]==4);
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
    assert(a.executeStatus==ArmThumbExecuteStatus::kUnsupported && s.registers[2]==0xAB && s.registers[15]==4);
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
    assert(a.executeStatus==ArmThumbExecuteStatus::kUnsupported);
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
    assert(a.executeStatus==ArmThumbExecuteStatus::kUnsupported && s.registers[4]==value);
    return 0;
}
