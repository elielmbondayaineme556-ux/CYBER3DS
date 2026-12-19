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
    return 0;
}
