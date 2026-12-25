#include "dual_program_run.h"
#include <cassert>
using namespace cyber3ds;
// Bounded stage 8 regression: multi-instruction slices and resume after a fault.
int main() {
    std::uint8_t a[32]{}, b[32]{};
    ArmMemoryBus m9(a, sizeof a), m11(b, sizeof b);
    assert(m9.write32(0, 0xE3A00001U));
    assert(m9.write32(4, 0xE3A01003U));
    assert(m9.write32(8, 0xE3A02005U));
    assert(m9.write32(12, 0xE3A03007U));
    assert(m11.write32(0, 0xE3A00002U));
    assert(m11.write32(4, 0xFFFFFFFFU));
    DualCpuState state{};
    DualCpuRunner runner(2);
    auto first = runDualPrograms(runner, state, m9, m11, 2);
    assert(first.scheduler.stopped && first.scheduler.slicesCompleted == 1);
    assert(first.scheduler.lastCpu == CpuId::Arm11);
    assert(first.lastProgram.status == ArmMixedProgramRunStatus::kStoppedOnError);
    assert(state.arm9.registers[15] == 8 && state.arm9.registers[1] == 3);
    assert(state.arm11.registers[0] == 2 && state.arm11.registers[15] == 4);
    assert(m11.write32(4, 0xE3A01004U));
    assert(m11.write32(8, 0xE3A02006U));
    // The declined ARM11 slice is retried before ARM9 is scheduled again.
    auto resumed = runDualPrograms(runner, state, m9, m11, 1);
    assert(!resumed.scheduler.stopped && resumed.scheduler.lastCpu == CpuId::Arm11);
    assert(state.arm11.registers[15] == 12 && state.arm11.registers[1] == 4);
    assert(state.arm11.registers[2] == 6);
    assert(state.arm9.registers[15] == 8);
    auto other = runDualPrograms(runner, state, m9, m11, 1);
    assert(!other.scheduler.stopped && other.scheduler.lastCpu == CpuId::Arm9);
    assert(state.arm9.registers[15] == 16 && state.arm9.registers[3] == 7);
    assert(state.arm9.registers[2] == 5 && state.arm11.registers[15] == 12);
}
