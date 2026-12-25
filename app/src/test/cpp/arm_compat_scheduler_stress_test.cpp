#include "dual_cpu_scheduler.h"

#include <cassert>
#include <cstdint>

using namespace cyber3ds;

// Step 8: deterministic long-run compatibility checks for the two CPU lanes.
// This is a scheduler regression/stress test, not a hardware-cycle benchmark.
int main() {
    constexpr std::uint32_t kSlices = 100000U;
    constexpr std::uint32_t kQuantum = 32U;
    DualCpuScheduler scheduler(kQuantum);

    std::uint32_t arm9Slices = 0U;
    std::uint32_t arm11Slices = 0U;
    for (std::uint32_t i = 0U; i < kSlices; ++i) {
        const CpuSlice slice = scheduler.next();
        assert(slice.ticks == kQuantum);
        if ((i & 1U) == 0U) {
            assert(slice.cpu == CpuId::Arm9);
            ++arm9Slices;
        } else {
            assert(slice.cpu == CpuId::Arm11);
            ++arm11Slices;
        }
    }
    assert(arm9Slices == kSlices / 2U);
    assert(arm11Slices == kSlices / 2U);

    // A declined slice can be retried without advancing the other CPU.
    scheduler.reset();
    const CpuSlice declined = scheduler.next();
    assert(declined.cpu == CpuId::Arm9);
    scheduler.retry(declined.cpu);
    assert(scheduler.next().cpu == CpuId::Arm9);
    assert(scheduler.next().cpu == CpuId::Arm11);

    // Resetting one scheduler must not alter another scheduler's state.
    DualCpuScheduler independent(kQuantum * 2U);
    assert(independent.next().cpu == CpuId::Arm9);
    assert(scheduler.next().cpu == CpuId::Arm9);
    assert(independent.next().cpu == CpuId::Arm11);
    assert(independent.next().ticks == kQuantum * 2U);

    // Zero quantum is normalized, avoiding a non-progressing CPU slice.
    DualCpuScheduler minimum(0U);
    for (std::uint32_t i = 0U; i < 8U; ++i)
        assert(minimum.next().ticks == 1U);

    return 0;
}
