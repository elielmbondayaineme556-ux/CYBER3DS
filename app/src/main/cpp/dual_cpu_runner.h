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
    void reset() noexcept { scheduler_.reset(); }
private:
    DualCpuScheduler scheduler_;
};
} // namespace cyber3ds
