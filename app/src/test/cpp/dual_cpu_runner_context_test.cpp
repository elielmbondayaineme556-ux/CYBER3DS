#include "dual_cpu_runner.h"
#include <cassert>
using namespace cyber3ds;
// Verify that each slice receives the matching CPU and exception context,
// including retry of a declined slice after the runner stops.
int main() {
    DualCpuState state{};
    DualCpuRunner runner(4);
    unsigned calls = 0;
    auto execute = [&](CpuSlice slice, auto& cpu, auto& exceptions) {
        assert(slice.ticks == 4U);
        const CpuId expected[] = {
            CpuId::Arm9, CpuId::Arm11, CpuId::Arm9, CpuId::Arm9
        };
        assert(calls < 4U);
        assert(slice.cpu == expected[calls]);
        assert(&cpu == &state.cpu(slice.cpu));
        assert(&exceptions == &state.exceptions(slice.cpu));
        ++calls;
        return calls != 3U;
    };
    auto first = runner.run(state, 2, execute);
    assert(first.slicesCompleted == 2U && !first.stopped);
    auto stop = runner.run(state, 4, execute);
    assert(stop.stopped && stop.slicesCompleted == 0U);
    assert(stop.lastCpu == CpuId::Arm9 && calls == 3U);
    auto resume = runner.run(state, 1, execute);
    assert(!resume.stopped && resume.lastCpu == CpuId::Arm9 && calls == 4U);
    runner.reset();
    calls = 0;
    auto reset = runner.run(state, 1, execute);
    assert(!reset.stopped && reset.lastCpu == CpuId::Arm9);
}
