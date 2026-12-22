#include "dual_cpu_runner.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    DualCpuState state{};
    DualCpuRunner runner(4);
    unsigned calls = 0;
    auto execute = [&](CpuSlice slice, ArmCpuState& cpu, ArmExceptionContext& ctx) {
        assert(slice.ticks == 4U);
        assert(slice.cpu == (calls % 2 == 0 ? CpuId::Arm9 : CpuId::Arm11));
        assert(&cpu == &state.cpu(slice.cpu));
        assert(&ctx == &state.exceptions(slice.cpu));
        ++cpu.registers[0];
        ++calls;
        return calls != 3;
    };
    auto first = runner.run(state, 5, execute);
    assert(first.stopped && first.slicesCompleted == 2 && first.lastCpu == CpuId::Arm9);
    assert(state.arm9.registers[0] == 2 && state.arm11.registers[0] == 1);
    auto second = runner.run(state, 2, execute);
    assert(!second.stopped && second.slicesCompleted == 2 && second.lastCpu == CpuId::Arm9);
    assert(state.arm9.registers[0] == 3 && state.arm11.registers[0] == 2);
    runner.reset();
    auto third = runner.run(state, 1, [&](CpuSlice slice, ArmCpuState&, ArmExceptionContext&) {
        assert(slice.cpu == CpuId::Arm9);
        return true;
    });
    assert(!third.stopped && third.slicesCompleted == 1);
}
