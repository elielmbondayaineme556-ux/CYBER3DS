#include "dual_cpu_runner.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    DualCpuState state{};
    DualCpuRunner runner(0);
    unsigned calls = 0;
    auto execute = [&](CpuSlice slice, ArmCpuState&, ArmExceptionContext&) {
        assert(slice.ticks == 1U);
        // A declined slice is retried before the other CPU is scheduled.
        assert(slice.cpu == CpuId::Arm9);
        ++calls;
        return false;
    };
    auto empty = runner.run(state, 0, execute);
    assert(empty.slicesCompleted == 0 && !empty.stopped && calls == 0);
    auto stopped = runner.run(state, 2, execute);
    assert(stopped.stopped && stopped.slicesCompleted == 0 && calls == 1);
    assert(stopped.lastCpu == CpuId::Arm9);
    auto resumed = runner.run(state, 2, execute);
    assert(resumed.stopped && resumed.lastCpu == CpuId::Arm9 && calls == 2);
    runner.reset();
    calls = 0;
    auto reset = runner.run(state, 1, execute);
    assert(reset.lastCpu == CpuId::Arm9 && calls == 1);
}
