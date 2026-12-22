#include "dual_cpu_runner.h"
#include <cassert>
using namespace cyber3ds;
// Stage 8: verify bounded scheduling across stop, resume and reset.
int main() {
    DualCpuState state{};
    DualCpuRunner runner(0);
    unsigned calls = 0;
    auto execute = [&](CpuSlice slice, auto&, auto&) {
        assert(slice.ticks == 1U);
        assert(slice.cpu == (calls % 2U == 0U ? CpuId::Arm9 : CpuId::Arm11));
        ++calls;
        return calls != 2U;
    };
    auto empty = runner.run(state, 0, execute);
    assert(empty.slicesCompleted == 0U && !empty.stopped && calls == 0U);
    auto stopped = runner.run(state, 5, execute);
    assert(stopped.stopped && stopped.slicesCompleted == 1U);
    assert(stopped.lastCpu == CpuId::Arm11 && calls == 2U);
    auto resumed = runner.run(state, 2, execute);
    assert(!resumed.stopped && resumed.slicesCompleted == 2U && calls == 4U);
    runner.reset();
    auto reset = runner.run(state, 1, execute);
    assert(!reset.stopped && reset.lastCpu == CpuId::Arm9 && calls == 5U);
}
