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
        if (calls == 0U) assert(slice.cpu == CpuId::Arm9);
        else if (calls == 1U) assert(slice.cpu == CpuId::Arm11);
        else if (calls == 2U) assert(slice.cpu == CpuId::Arm11);
        else if (calls == 3U) assert(slice.cpu == CpuId::Arm9);
        else if (calls == 4U) assert(slice.cpu == CpuId::Arm9);
        ++calls;
        // Decline the first ARM11 slice; the runner must retry ARM11.
        return calls != 2U;
    };

    auto empty = runner.run(state, 0, execute);
    assert(empty.slicesCompleted == 0U && !empty.stopped && calls == 0U);

    auto stopped = runner.run(state, 5, execute);
    assert(stopped.stopped && stopped.slicesCompleted == 1U);
    assert(stopped.lastCpu == CpuId::Arm11 && calls == 2U);

    auto resumed = runner.run(state, 2, execute);
    assert(!resumed.stopped && resumed.slicesCompleted == 2U && calls == 4U);
    assert(resumed.lastCpu == CpuId::Arm9);

    runner.reset();
    auto reset = runner.run(state, 1, execute);
    assert(!reset.stopped && reset.lastCpu == CpuId::Arm9 && calls == 5U);
}
