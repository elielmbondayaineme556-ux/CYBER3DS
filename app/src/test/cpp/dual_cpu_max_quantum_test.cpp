#include "dual_cpu_runner.h"
#include <cassert>
#include <limits>
using namespace cyber3ds;
int main() {
    DualCpuState state{};
    DualCpuRunner runner(std::numeric_limits<std::uint32_t>::max());
    unsigned calls = 0;
    auto execute = [&](CpuSlice slice, ArmCpuState& cpu, ArmExceptionContext& ctx) {
        assert(slice.ticks == std::numeric_limits<std::uint32_t>::max());
        assert(slice.cpu == (calls == 0 ? CpuId::Arm9 : CpuId::Arm11));
        assert(&cpu == &state.cpu(slice.cpu));
        assert(&ctx == &state.exceptions(slice.cpu));
        ++calls;
        return true;
    };
    auto first = runner.run(state, 1U, execute);
    assert(!first.stopped && first.slicesCompleted == 1U && calls == 1U);
    auto empty = runner.run(state, 0U, execute);
    assert(!empty.stopped && empty.slicesCompleted == 0U && calls == 1U);
    auto second = runner.run(state, 1U, execute);
    assert(!second.stopped && second.slicesCompleted == 1U && calls == 2U);
}
