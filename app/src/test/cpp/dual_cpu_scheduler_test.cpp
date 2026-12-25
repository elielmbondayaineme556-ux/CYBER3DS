#include "dual_cpu_scheduler.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    DualCpuScheduler scheduler(64U);
    auto a = scheduler.next();
    auto b = scheduler.next();
    assert(a.cpu == CpuId::Arm9 && a.ticks == 64U);
    assert(b.cpu == CpuId::Arm11 && b.ticks == 64U);
    assert(scheduler.next().cpu == CpuId::Arm9);
    // A declined ARM11 slice must be retried before the round-robin advances.
    scheduler.reset();
    assert(scheduler.next().cpu == CpuId::Arm9);
    assert(scheduler.next().cpu == CpuId::Arm11);
    scheduler.retry(CpuId::Arm11);
    assert(scheduler.next().cpu == CpuId::Arm11);
    assert(scheduler.next().cpu == CpuId::Arm9);
    scheduler.reset();
    assert(scheduler.next().cpu == CpuId::Arm9);
    DualCpuScheduler zero(0U);
    assert(zero.next().ticks == 1U);
}
