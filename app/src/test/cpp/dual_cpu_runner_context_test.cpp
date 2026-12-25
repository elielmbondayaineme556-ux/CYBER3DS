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

    // Pending IRQ dispatch is connected to successful execution boundaries.
    DualCpuState interruptState{};
    interruptState.cpu(CpuId::Arm9).cpsr = 0x10U;
    interruptState.cpu(CpuId::Arm9).registers[15] = 0x6000U;
    interruptState.pending(CpuId::Arm9).irq = true;
    DualCpuRunner interruptRunner(2U);
    auto executeWithBoundary = [](CpuSlice slice, auto&, auto&) {
        assert(slice.cpu == CpuId::Arm9);
        return DualCpuBoundaryExecutionResult{true, 0U, 0x6004U};
    };
    const auto interruptRun = interruptRunner.runWithInterrupts(
        interruptState, 1U, executeWithBoundary);
    assert(interruptRun.run.slicesCompleted == 1U);
    assert(!interruptRun.run.stopped);
    assert(interruptRun.lastInterrupt == DualInterruptDispatch::kDelivered);
    assert(!interruptState.pending(CpuId::Arm9).irq);
    assert(interruptState.cpu(CpuId::Arm9).registers[15] == 0x18U);

    // A declined slice is retried and must not consume its pending IRQ.
    DualCpuState declinedState{};
    declinedState.cpu(CpuId::Arm9).cpsr = 0x10U;
    declinedState.pending(CpuId::Arm9).irq = true;
    DualCpuRunner declinedRunner(2U);
    auto decline = [](CpuSlice, auto&, auto&) {
        return DualCpuBoundaryExecutionResult{false, 0U, 0x7004U};
    };
    const auto declined = declinedRunner.runWithInterrupts(
        declinedState, 1U, decline);
    assert(declined.run.stopped && declined.run.slicesCompleted == 0U);
    assert(declinedState.pending(CpuId::Arm9).irq);
}
