#include "three_dsx_session.h"
#include <array>
#include <cassert>

int main() {
    using namespace cyber3ds;
    // Synthetic A32 program: MOV r0,#42; ADD r1,r0,#1.
    std::array<std::uint8_t, 8> code{{0x2A,0x00,0xA0,0xE3,0x01,0x10,0x80,0xE2}};
    std::array<std::uint8_t, 4> data{};
    std::array<std::uint8_t, 4096> stackBytes{};
    ThreeDsxInfo info{};
    info.codeSize = 8; info.dataSize = 4;
    ThreeDsxSegmentBuffers buffers{code.data(), code.size(), nullptr, 0, data.data(), data.size()};
    ThreeDsxSegmentBases bases{0x100000, 0x101000, 0x102000};
    ThreeDsxStack stack{stackBytes.data(), stackBytes.size(), 0x200000};
    ArmCpuState cpu{};
    ArmExceptionContext exceptions{};
    std::array<ArmInterruptLines, 2> samples{};
    auto first = runThreeDsxSession(info,buffers,bases,0,ArmInstructionSetState::kA32,
            cpu,exceptions,samples.data(),samples.size(),1,0,&stack);
    assert(first.status == ThreeDsxSessionStatus::kBudgetReached);
    assert(first.execution.executedInstructions == 1);
    assert(cpu.registers[0] == 42 && cpu.registers[kArmProgramCounter] == bases.code + 4);
    assert(cpu.registers[kArmStackPointer] == stack.base + stack.size);
    auto second = resumeThreeDsxSession(info,buffers,bases,cpu,exceptions,
            samples.data(),samples.size(),1,0,&stack);
    assert(second.status == ThreeDsxSessionStatus::kBudgetReached);
    assert(cpu.registers[1] == 43 && cpu.registers[kArmProgramCounter] == bases.code + 8);
    // Resume after a guest store into writable data, preserving CPU state.
    code[4]=0x00; code[5]=0x00; code[6]=0x81; code[7]=0xE5; // STR r0,[r1]
    cpu.registers[kArmProgramCounter]=bases.code+4;
    cpu.registers[1]=bases.data;
    auto store=resumeThreeDsxSession(info,buffers,bases,cpu,exceptions,
            samples.data(),samples.size(),1,0,&stack);
    assert(store.status == ThreeDsxSessionStatus::kBudgetReached);
    assert(store.execution.executedInstructions == 1);
    assert(data[0]==42 && data[1]==0 && data[2]==0 && data[3]==0);
    const auto saved = cpu;
    auto invalid = runThreeDsxSession(info,buffers,bases,0,ArmInstructionSetState::kA32,
            cpu,exceptions,nullptr,0,1,0,&stack);
    assert(invalid.execution.status == ArmInterruptRunStatus::kInvalidArguments);
    assert(cpu.registers == saved.registers && cpu.cpsr == saved.cpsr);
    // An invalid resume must not advance or reset the existing CPU state.
    auto invalidResume = resumeThreeDsxSession(info,buffers,bases,cpu,exceptions,
            nullptr,0,1,0,&stack);
    assert(invalidResume.execution.status == ArmInterruptRunStatus::kInvalidArguments);
    assert(cpu.registers == saved.registers && cpu.cpsr == saved.cpsr);
    // Invalid memory mappings must also leave the session untouched.
    auto overlapping = bases;
    overlapping.data = overlapping.code;
    auto invalidMemory = resumeThreeDsxSession(info,buffers,overlapping,cpu,exceptions,
            samples.data(),samples.size(),1,0,&stack);
    assert(invalidMemory.status == ThreeDsxSessionStatus::kInvalidMemory);
    assert(cpu.registers == saved.registers && cpu.cpsr == saved.cpsr);
    auto badEntry = runThreeDsxSession(info,buffers,bases,1,ArmInstructionSetState::kA32,
            cpu,exceptions,samples.data(),samples.size(),1,0,&stack);
    assert(badEntry.status == ThreeDsxSessionStatus::kInvalidEntry);
    assert(cpu.registers == saved.registers && cpu.cpsr == saved.cpsr);
}
