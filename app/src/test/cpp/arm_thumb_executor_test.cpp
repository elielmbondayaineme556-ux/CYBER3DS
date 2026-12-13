#include "arm_thumb_executor.h"
#include <cassert>
#include <cstdint>
using namespace cyber3ds;
int main() {
    ArmCpuState s{}; writeArmInstructionSetState(s, ArmInstructionSetState::kThumb);
    writeArmStatusFlag(s, ArmStatusFlag::Carry, true); writeArmStatusFlag(s, ArmStatusFlag::Overflow, true);
    assert(executeArmThumbInstruction(s, 0x23A5U) == ArmThumbExecuteStatus::kExecuted);
    assert(s.registers[3] == 0xA5U && !readArmStatusFlag(s, ArmStatusFlag::Negative) && !readArmStatusFlag(s, ArmStatusFlag::Zero));
    assert(readArmStatusFlag(s, ArmStatusFlag::Carry) && readArmStatusFlag(s, ArmStatusFlag::Overflow));
    s.registers[1] = 0xFFFFFFF0U;
    assert(executeArmThumbInstruction(s, 0x3112U) == ArmThumbExecuteStatus::kExecuted && s.registers[1] == 2U);
    assert(readArmStatusFlag(s, ArmStatusFlag::Carry));
    s.registers[4] = 0x20U;
    assert(executeArmThumbInstruction(s, 0x3C34U) == ArmThumbExecuteStatus::kExecuted && s.registers[4] == 0xFFFFFFECU);
    s.registers[2] = 0x7FU;
    assert(executeArmThumbInstruction(s, 0x2A7FU) == ArmThumbExecuteStatus::kExecuted && s.registers[2] == 0x7FU);
    assert(readArmStatusFlag(s, ArmStatusFlag::Zero) && readArmStatusFlag(s, ArmStatusFlag::Carry));
    s.registers[0] = 0x80000001U;
    assert(executeArmThumbInstruction(s, 0x0040U) == ArmThumbExecuteStatus::kExecuted && s.registers[0] == 2U);
    s.registers[1] = 0x80000004U;
    assert(executeArmThumbInstruction(s, 0x08CAU) == ArmThumbExecuteStatus::kExecuted && s.registers[2] == 0x10000000U);
    s.registers[1] = 0x80000001U;
    assert(executeArmThumbInstruction(s, 0x0808U) == ArmThumbExecuteStatus::kExecuted && s.registers[0] == 0U);
    assert(executeArmThumbInstruction(s, 0x1008U) == ArmThumbExecuteStatus::kExecuted && s.registers[0] == 0xFFFFFFFFU);
    s.registers[1] = 0x80000008U;
    assert(executeArmThumbInstruction(s, 0x110AU) == ArmThumbExecuteStatus::kExecuted && s.registers[2] == 0xF8000000U);
    // ANDS r0,r1: logical flags N/Z change, C/V are preserved.
    s.registers[0] = 0xF0F0U; s.registers[1] = 0x0FF0U;
    writeArmStatusFlag(s, ArmStatusFlag::Carry, true); writeArmStatusFlag(s, ArmStatusFlag::Overflow, true);
    assert(executeArmThumbInstruction(s, 0x4008U) == ArmThumbExecuteStatus::kExecuted && s.registers[0] == 0xF0U);
    assert(readArmStatusFlag(s, ArmStatusFlag::Carry) && readArmStatusFlag(s, ArmStatusFlag::Overflow));
    // EORS r2,r3.
    s.registers[2] = 0xAAAAU; s.registers[3] = 0x0FF0U;
    assert(executeArmThumbInstruction(s, 0x405AU) == ArmThumbExecuteStatus::kExecuted && s.registers[2] == 0xA55AU);
    // ADDS r0,r1 and SUBS r0,r1.
    s.registers[0] = 0xFFFFFFFFU; s.registers[1] = 1U;
    assert(executeArmThumbInstruction(s, 0x4308U) == ArmThumbExecuteStatus::kExecuted && s.registers[0] == 0U);
    assert(readArmStatusFlag(s, ArmStatusFlag::Carry) && readArmStatusFlag(s, ArmStatusFlag::Zero));
    s.registers[0] = 5U; s.registers[1] = 8U;
    assert(executeArmThumbInstruction(s, 0x4348U) == ArmThumbExecuteStatus::kExecuted && s.registers[0] == 0xFFFFFFFDU);
    assert(readArmStatusFlag(s, ArmStatusFlag::Negative) && !readArmStatusFlag(s, ArmStatusFlag::Carry));
    writeArmInstructionSetState(s, ArmInstructionSetState::kA32);
    assert(executeArmThumbInstruction(s, 0x2001U) == ArmThumbExecuteStatus::kInvalidState);
    writeArmInstructionSetState(s, ArmInstructionSetState::kThumb);
    assert(executeArmThumbInstruction(s, 0xE000U) == ArmThumbExecuteStatus::kUnsupported);
    return 0;
}
