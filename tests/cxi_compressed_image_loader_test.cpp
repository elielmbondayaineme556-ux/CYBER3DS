#include "../app/src/main/cpp/cxi_compressed_image_loader.h"
#include "../app/src/main/cpp/cxi_segment_population.h"
#include "../app/src/main/cpp/cxi_session.h"
#include <array>
#include <cassert>
using namespace cyber3ds;
int main() {
    std::array<std::uint8_t,14> src{{0,0xF0,'A','A','A',0x10,14,0,0,8,7,0,0,0}};
    MemoryByteSource source(src.data(),src.size());
    BoundedReader reader(source,0,src.size());
    CxiProcessImagePlan plan{};
    plan.compressedCode=true;
    plan.segments[0]={0x100000,1,21,4096};
    plan.stackSizeBytes=4096;
    plan.totalReservedBytes=8192;
    std::array<std::uint8_t,32> packed{}, decoded{}, scratch{}, dest{};
    CxiLoadedProcessImage out{};
    assert(loadCompressedCxiImage(plan,reader,packed.data(),packed.size(),
        decoded.data(),decoded.size(),scratch.data(),scratch.size(),
        dest.data(),dest.size(),out)==CxiImageLoadStatus::kLoaded);
    assert(out.codeBytes==21);
    for(unsigned i=0;i<21;++i) assert(dest[i]=='A');
    std::array<std::uint8_t,4096> page{};
    page.fill(0x55);
    std::array<CxiSegmentBacking,3> backing{{{page.data(),page.size()},{},{}}};
    assert(populateCxiSegmentBacking(plan,out,dest.data(),dest.size(),backing));
    for(unsigned i=0;i<21;++i) assert(page[i]=='A');
    for(unsigned i=21;i<page.size();++i) assert(page[i]==0);
    ArmMemoryBus bus(nullptr,0U);
    ArmCpuState cpu{};
    ArmExceptionContext exceptions{};
    std::array<std::uint8_t,4096> stack{};
    assert(prepareCxiSession(plan,backing,{stack.data(),stack.size()},
        0x200000,0x100000,ArmInstructionSetState::kA32,bus,cpu,exceptions)
        == CxiSessionStatus::kReady);
    assert(cpu.registers[kArmProgramCounter]==0x100000);
    // Synthetic A32 instruction: MOV r0, #42 (little endian).
    page[0]=0x2a; page[1]=0x00; page[2]=0xa0; page[3]=0xe3;
    ArmInterruptLines quiet[1]{};
    auto run=runArmWithInterrupts(CpuTarget::kArm11,cpu,bus,exceptions,quiet,1,1,0);
    assert(run.status==ArmInterruptRunStatus::kCycleLimitReached);
    assert(run.executedInstructions==1 && cpu.registers[0]==42);
    assert(cpu.registers[kArmProgramCounter]==0x100004);
    // Execute a second synthetic A32 instruction: MOV r1, #7.
    page[4]=0x07; page[5]=0x10; page[6]=0xa0; page[7]=0xe3;
    auto second=runArmWithInterrupts(CpuTarget::kArm11,cpu,bus,exceptions,quiet,1,1,0);
    assert(second.status==ArmInterruptRunStatus::kCycleLimitReached);
    assert(second.executedInstructions==1 && cpu.registers[0]==42 && cpu.registers[1]==7);
    assert(cpu.registers[kArmProgramCounter]==0x100008);
    // Reject an entry outside the code segment without changing CPU state.
    const auto savedPc=cpu.registers[kArmProgramCounter];
    assert(prepareCxiSession(plan,backing,{stack.data(),stack.size()},
        0x200000,0x101000,ArmInstructionSetState::kA32,bus,cpu,exceptions)
        == CxiSessionStatus::kInvalidEntry);
    assert(cpu.registers[kArmProgramCounter]==savedPc);
    // A stack overlapping the code must not replace the active session.
    assert(prepareCxiSession(plan,backing,{stack.data(),stack.size()},
        0x100000,0x100000,ArmInstructionSetState::kA32,bus,cpu,exceptions)
        == CxiSessionStatus::kInvalidMapping);
    assert(cpu.registers[kArmProgramCounter]==savedPc);
    dest.fill(0x55);
    plan.segments[0].byteSize=20;
    assert(loadCompressedCxiImage(plan,reader,packed.data(),packed.size(),
        decoded.data(),decoded.size(),scratch.data(),scratch.size(),
        dest.data(),dest.size(),out)!=CxiImageLoadStatus::kLoaded);
    for(auto c:dest) assert(c==0x55);
    plan.segments[0].byteSize=21;
    assert(loadCompressedCxiImage(plan,reader,packed.data(),packed.size(),
        decoded.data(),decoded.size(),scratch.data(),scratch.size(),
        scratch.data(),scratch.size(),out)==CxiImageLoadStatus::kInvalidInput);
}
