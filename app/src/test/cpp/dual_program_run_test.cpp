#include "dual_program_run.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    std::uint8_t a[16]{}, b[16]{};
    ArmMemoryBus mem9(a, sizeof a), mem11(b, sizeof b);
    assert(mem9.write32(0U, 0xE3A00001U)); // MOV r0,#1
    assert(mem11.write32(0U, 0xE3A00002U)); // MOV r0,#2
    DualCpuState state{};
    DualCpuRunner runner(1U);
    auto result = runDualPrograms(runner, state, mem9, mem11, 2U);
    assert(!result.scheduler.stopped && result.scheduler.slicesCompleted == 2U);
    assert(result.hasProgramResult);
    assert(state.arm9.registers[0] == 1U && state.arm11.registers[0] == 2U);
    assert(state.arm9.registers[15] == 4U && state.arm11.registers[15] == 4U);
    auto empty = runDualPrograms(runner, state, mem9, mem11, 0U);
    assert(!empty.hasProgramResult && empty.scheduler.slicesCompleted == 0U);
}
