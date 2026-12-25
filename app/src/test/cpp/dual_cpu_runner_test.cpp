#include "dual_cpu_runner.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    DualCpuState state{};
    DualCpuRunner runner(3U);
    auto execute = [](CpuSlice slice, ArmCpuState& cpu, ArmExceptionContext&) {
        assert(slice.ticks == 3U);
        cpu.registers[0] += slice.ticks;
        return true;
    };
    auto empty = runner.run(state, 0U, execute);
    assert(empty.slicesCompleted == 0U && !empty.stopped);
    auto result = runner.run(state, 3U, execute);
    assert(result.slicesCompleted == 3U && !result.stopped);
    assert(result.lastCpu == CpuId::Arm9);
    assert(state.arm9.registers[0] == 6U && state.arm11.registers[0] == 3U);
    auto stopped = runner.run(state, 4U, [](CpuSlice slice, ArmCpuState&, ArmExceptionContext&) {
        assert(slice.cpu == CpuId::Arm11);
        return false;
    });
    assert(stopped.stopped && stopped.slicesCompleted == 0U);
    // A declined ARM11 slice must remain next when execution resumes.
    auto resumed = runner.run(state, 1U, execute);
    assert(resumed.lastCpu == CpuId::Arm11 && resumed.slicesCompleted == 1U);
    assert(state.arm11.registers[0] == 6U);
    runner.reset();
    auto again = runner.run(state, 1U, execute);
    assert(again.lastCpu == CpuId::Arm9 && again.slicesCompleted == 1U);
    assert(state.arm9.registers[0] == 9U);
}
