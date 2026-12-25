#pragma once
#include "dual_cpu_state.h"

namespace cyber3ds {
// A scheduling boundary, not a hardware cycle-accurate 3DS clock.
// The caller supplies the execution function and owns memory and interrupts.
struct DualCpuRunResult {
    std::uint32_t slicesCompleted;
    bool stopped;
    CpuId lastCpu;
};

// The execution core supplies these values at a genuine instruction boundary.
// In particular, it owns architecture-specific exception return-address rules.
struct DualCpuBoundaryExecutionResult {
    bool executed{false};
    std::uint32_t vectorBase{0U};
    std::uint32_t interruptReturnAddress{0U};
};
struct DualCpuInterruptRunResult {
    DualCpuRunResult run{};
    DualInterruptDispatch lastInterrupt{DualInterruptDispatch::kNoPending};
};
class DualCpuRunner {
public:
    explicit DualCpuRunner(std::uint32_t quantum) noexcept : scheduler_(quantum) {}
    template<class Execute>
    DualCpuRunResult run(DualCpuState& state, std::uint32_t maxSlices,
                         Execute&& execute) {
        DualCpuRunResult result{0U, false, CpuId::Arm9};
        for (std::uint32_t i = 0; i < maxSlices; ++i) {
            const auto slice = scheduler_.next();
            result.lastCpu = slice.cpu;
            if (!execute(slice, state.cpu(slice.cpu), state.exceptions(slice.cpu))) {
                // A declined slice was not executed: keep it at the head of
                // the queue so a later run resumes without skipping this CPU.
                scheduler_.retry(slice.cpu);
                result.stopped = true;
                break;
            }
            ++result.slicesCompleted;
        }
        return result;
    }
    template<class Execute>
    DualCpuInterruptRunResult runWithInterrupts(
            DualCpuState& state, std::uint32_t maxSlices, Execute&& execute) {
        DualCpuInterruptRunResult result{{0U, false, CpuId::Arm9},
                                         DualInterruptDispatch::kNoPending};
        for (std::uint32_t i = 0; i < maxSlices; ++i) {
            const auto slice = scheduler_.next();
            result.run.lastCpu = slice.cpu;
            const auto execution = execute(
                slice, state.cpu(slice.cpu), state.exceptions(slice.cpu));
            if (!execution.executed) {
                scheduler_.retry(slice.cpu);
                result.run.stopped = true;
                break;
            }
            ++result.run.slicesCompleted;
            result.lastInterrupt = dispatchPendingArmInterrupt(
                state, slice.cpu, execution.vectorBase,
                execution.interruptReturnAddress);
        }
        return result;
    }
    void reset() noexcept { scheduler_.reset(); }
private:
    DualCpuScheduler scheduler_;
};
} // namespace cyber3ds
