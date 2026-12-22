#include "dual_cpu_runner.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    DualCpuState state{};
    DualCpuRunner runner(0);
    unsigned calls = 0;
    auto execute = [&](CpuSlice slice, ArmCpuState&, ArmExceptionContext&) {
        assert(slice.ticks == 1U);
        assert(slice.cpu == (calls == 0 ? CpuId::Arm9 : CpuId::Arm11));
        ++calls;
        return true;
    };
    auto empty = runner.run(state, 0, execute);
    assert(empty.slicesCompleted == 0 && !empty.stopped && calls == 0);
    auto first = runner.run(state, 1, execute);
    assert(first.slicesCompleted == 1 && calls == 1);
    auto emptyAgain = runner.run(state, 0, execute);
    assert(emptyAgain.slicesCompleted == 0 && calls == 1);
    auto second = runner.run(state, 1, execute);
    assert(second.slicesCompleted == 1 && calls == 2);
}
